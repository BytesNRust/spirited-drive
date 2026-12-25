/* Deliver > Catalogue (M8 PR6): the card gets the licence and description, the zip is made as Deliver > Zip makes it, the pictures go beside it and the
 * catalogue's issue form opens in the browser, its fields filled in. Nothing is uploaded from here. Not offered to players yet: TNFS_STUDIO_CATALOGUE=1. */
#include "app.h"

#include "launcher/catalogue_get.h"
#include "car_edit.h"
#include "formats/car_check.h"
#include "formats/mod_ini.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int app_catalogue_shown(void)
{
    const char *on = getenv("TNFS_STUDIO_CATALOGUE");   /* until the catalogue's repository takes submissions */
    return on != NULL && strcmp(on, "1") == 0;
}

/* a kit car, a track or a cloned whole track is sent as its package; an original that is open is sent as its tweak */
static int is_package(const App *a)
{
    return a->kind == APP_KIND_TRACK || a->kind == APP_KIND_KIT || (a->kind == APP_KIND_CAR && app_car_is_kit(a) && !app_car_is_original(a));
}

/* the mod.ini of what is open (not a track: its card is made from project.ini at each build) */
static int card_path_of(const App *a, char *out, size_t cap)
{
    if (is_package(a)) return snprintf(out, cap, "%s/mod.ini", a->car.root) < (int)cap;
    return a->tweak_id[0] != '\0' && snprintf(out, cap, "%s/tweaks/%s/mod.ini", a->workspace, a->tweak_id) < (int)cap;
}

static int card_info(const App *a, ModInfo *info)
{
    char path[APP_PATH + 96], text[MOD_INI_MAX_SIZE + 1], why[160];
    FILE *f = card_path_of(a, path, sizeof path) ? fopen(path, "rb") : NULL;
    if (f == NULL) return 0;
    const size_t n = fread(text, 1, sizeof text, f);
    fclose(f);
    return n <= MOD_INI_MAX_SIZE && mod_ini_parse((const uint8_t *)text, n, info, why, sizeof why);
}

int app_catalogue_ask(App *a)
{
    if (app_modified(a)) return snprintf(a->status, sizeof a->status, "catalogue: save your changes first"), 0;
    if (!is_package(a) && !app_tweak_refresh(a)) return snprintf(a->status, sizeof a->status, "catalogue: %s", a->tweak_why), 0;
    ModInfo info;
    memset(&info, 0, sizeof info);
    if (a->kind == APP_KIND_TRACK && is_package(a)) {
        snprintf(info.licence, sizeof info.licence, "%s", a->project.licence);
        snprintf(info.description, sizeof info.description, "%s", a->project.description);
    } else if (a->kind == APP_KIND_KIT) info = a->kit_info;
    else if (!card_info(a, &info)) return snprintf(a->status, sizeof a->status, "catalogue: mod.ini cannot be read"), 0;
    CatalogueUi *c = &a->catalogue;
    c->licence = -1;   /* the author's to choose: none is given for them */
    for (int i = 0; mod_ini_licence(i) != NULL; i++)
        if (strcmp(mod_ini_licence(i), info.licence) == 0) c->licence = i;
    snprintf(c->description, sizeof c->description, "%s", info.description);
    c->note[0] = '\0';
    c->pending = 0;
    c->open = 1;
    return 1;
}

static int failed(App *a, const char *why)
{
    snprintf(a->catalogue.note, sizeof a->catalogue.note, "%s", why);
    snprintf(a->status, sizeof a->status, "catalogue: %s", why);
    return 0;
}

/* where the catalogue is: our API says (no other request: nothing is uploaded). TNFS_STUDIO_CATALOGUE_ADDRESS, when set, is used instead (the tests',
 * and an author's own catalogue); "" for none */
static int ask_address(App *a)
{
    const char *given = getenv("TNFS_STUDIO_CATALOGUE_ADDRESS");
    if (given != NULL) {
        snprintf(a->catalogue.address, sizeof a->catalogue.address, "%s", catalogue_address_ok(given) ? given : "");
        return a->catalogue.address[0] != '\0';
    }
    const CatalogueSource s = { .player = a->user };
    return catalogue_get_address(&s, a->catalogue.address);
}

/* the zip is at `zip`: the pictures beside it, the form's address for main.c to open, the zip shown */
static int finish(App *a, const char *zip, const ModInfo *info, const char *type)
{
    char dir[APP_PATH], why[APP_MSG];
    snprintf(dir, sizeof dir, "%s", zip);
    char *slash = strrchr(dir, '/');
    if (slash == NULL) return failed(a, "the zip has no folder");
    *slash = '\0';
    const char *shot[CATALOGUE_SHOTS];
    for (int i = 0; i < CATALOGUE_SHOTS; i++) shot[i] = a->catalogue.shot[i];
    if (!catalogue_shots(dir, shot, why, sizeof why)) return failed(a, why);
    const CatalogueSubmit s = { info->id, info->name, type, info->version, mod_ini_licence(a->catalogue.licence), a->catalogue.description };
    if (!catalogue_submit_url(&s, a->catalogue.address, a->open_url, sizeof a->open_url)) return a->open_url[0] = '\0', failed(a, "the form's address is too long: shorten the description");
    snprintf(a->reveal, sizeof a->reveal, "%s", zip);
    snprintf(a->status, sizeof a->status, "catalogue: attach %s (and the pictures in catalogue/) to the form that opened", slash + 1);
    a->catalogue.open = 0;
    return 1;
}

static int ask_zip(App *a)
{
    CatalogueUi *c = &a->catalogue;
    if (!app_zip_ask(a)) return snprintf(c->note, sizeof c->note, "%s", a->status), 0;
    c->pending = 1;
    c->errors = 0;
    c->open = 0;
    return 1;
}

int app_catalogue_send(App *a)
{
    CatalogueUi *c = &a->catalogue;
    const char *licence = c->licence >= 0 ? mod_ini_licence(c->licence) : NULL;
    if (licence == NULL) return failed(a, "choose a licence");
    char why[APP_MSG] = "", path[APP_PATH + 96];
    c->note[0] = '\0';
    if (!ask_address(a)) return failed(a, "no address for the catalogue: it is not open yet, or there is no network");
    ModInfo info;
    memset(&info, 0, sizeof info);
    if (a->kind == APP_KIND_TRACK && is_package(a)) {
        if (!catalogue_project_set(a->dir, licence, c->description, why, sizeof why)) return failed(a, why);
        const int modified = app_modified(a);
        snprintf(a->project.licence, sizeof a->project.licence, "%s", licence);
        snprintf(a->project.description, sizeof a->project.description, "%s", c->description);
        /* both are on disk now: saved, and so is the whole track when nothing else was waiting for Save */
        snprintf(a->saved_project.licence, sizeof a->saved_project.licence, "%s", licence);
        snprintf(a->saved_project.description, sizeof a->saved_project.description, "%s", c->description);
        if (!modified) track_undo_saved(&a->track_undo, &a->project, &a->trace);
        if (!app_track_zip(a)) return snprintf(c->note, sizeof c->note, "%s", a->status), 0;
        snprintf(info.id, sizeof info.id, "%s", a->project.id);
        snprintf(info.name, sizeof info.name, "%s", a->project.name);
        snprintf(info.version, sizeof info.version, "0.1");   /* build.c's card */
        return finish(a, a->zip, &info, "track");
    }
    if (a->kind == APP_KIND_KIT) {   /* the clone's card, then Deliver > Zip's own table: app_catalogue_poll goes on */
        if (!app_kit_card_set(a, "licence", licence, why, sizeof why) || !app_kit_card_set(a, "description", c->description, why, sizeof why)) return failed(a, why);
        return ask_zip(a);
    }
    if (!card_path_of(a, path, sizeof path) || !catalogue_card_set(path, licence, c->description, why, sizeof why)) return failed(a, why);
    if (is_package(a)) {   /* a kit car: Deliver > Zip's own table and version, then app_catalogue_poll goes on */
        CarEdit next;   /* the card changed under the editor: read again */
        if (!car_edit_open(&next, path, why, sizeof why)) return failed(a, why);
        car_edit_free(&a->edit);
        a->edit = next;
        app_card_arm(a);
        return ask_zip(a);
    }
    if (!app_tweak_check(a)) return failed(a, a->tweak_report);
    if (!app_tweak_zip(a)) return snprintf(c->note, sizeof c->note, "%s", a->status), 0;
    if (!card_info(a, &info)) return failed(a, "mod.ini cannot be read");
    snprintf(path, sizeof path, "%s/tweaks/%s/build/%s.zip", a->workspace, a->tweak_id, a->tweak_id);
    return finish(a, path, &info, "tweak");
}

void app_catalogue_poll(App *a)
{
    CatalogueUi *c = &a->catalogue;
    if (!c->pending) return;
    if (a->zip_ask != APP_ZIP_NONE) {
        if (a->zip_ask == APP_ZIP_ASKING && a->kind == APP_KIND_CAR) c->errors = (int)car_check_count(&a->car_build.list, CAR_CHECK_ERROR);
        return;
    }
    if (app_car_building(a)) return;   /* Write zip builds the car too: its status comes first, or it would cover the line below */
    c->pending = 0;
    char path[APP_PATH + 160];
    if (a->kind == APP_KIND_KIT) {
        if (a->zip_written[0] == '\0' || !a->zip_built) return;   /* cancelled, or the build was refused: the status says why */
        snprintf(path, sizeof path, "%s/build/%s", a->dir, a->zip_written);
        finish(a, path, &a->kit_info, "track");
        return;
    }
    if (a->zip_written[0] == '\0') return;   /* cancelled, or no zip: the status says why */
    if (!a->car_build.ok) return;   /* the build failed: the status keeps the reason */
    if (c->errors > 0) {
        snprintf(a->status, sizeof a->status, "catalogue: Check found %d errors (see Problems): fix them before sending", c->errors);
        return;
    }
    ModInfo info;
    memset(&info, 0, sizeof info);
    if (!card_info(a, &info)) {
        failed(a, "mod.ini cannot be read");
        return;
    }
    snprintf(path, sizeof path, "%s/build/%s", a->car.root, a->zip_written);
    finish(a, path, &info, "car");
}
