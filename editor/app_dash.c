#include "app_dash.h"

#include "mask_changes.h"
#include "psd_manifest.h"
#include "psd_stale.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { STALE_EVERY = 150, GAUGE_FROM_CAR = 5 };   /* frames between looks at the files' times (about 2.5 s: on a slow disk a look is dear, and the first one is at the first frame) */

static void say(App *a, const char *text)
{
    snprintf(a->status, sizeof a->status, "%s", text);
}

static const ExportCar *drivable(const App *a)
{
    const ExportCar *car = a->kind == APP_KIND_CAR && !a->car.masks_only ? car_race_original_of(&a->car) : NULL;
    return car != NULL && car->kind == EXPORT_DRIVABLE ? car : NULL;
}

/* A kit made by an older Studio (the migration copied the game's masks in with no manifest) has PNGs the manifest has no line for: "unknown", which Convert PSD keeps when they are not what a PSD
 * makes. One that is the game's own picture (the export's copy, nothing edited) is Studio's to replace: its hash is written down, so a PSD painted after it is converted. Done once for each project
 * folder opened (a PNG that differs from the game's is somebody's edit and stays unknown). */
static void adopt_the_games(App *a, const char *masks, const char *dash)
{
    static char done[APP_PATH];
    const ExportCar *oc = car_race_original_of(&a->car);
    if (oc == NULL || a->export_src.data[0] == '\0' || strcmp(done, a->dir) == 0) return;
    char manifest[APP_PATH], game[APP_PATH];
    car_project_manifest(&a->car, manifest, sizeof manifest);
    Manifest *m = calloc(1, sizeof *m);
    MaskChanges *c = calloc(1, sizeof *c);
    if (m == NULL || c == NULL || !manifest_load(manifest, m)) { free(m), free(c); return; }   // not read: tried again at the next look
    snprintf(done, sizeof done, "%s", a->dir);
    int adopted = 0;
    for (int pass = 0; pass < 2; ++pass) {
        snprintf(game, sizeof game, "%s/%s/%s", a->export_src.data, pass == 0 ? "car_masks" : "dash_masks", pass == 0 ? oc->folder : oc->file);   // the dash folders are spelt as the car file's stem (LDIABL, TSUPRA)
        char why[160];
        if (!(pass == 0 ? mask_changes_compare(masks, game, c, why, sizeof why) : mask_changes_compare_dash(dash, game, c, why, sizeof why))) continue;
        for (int i = 0; i < c->count; ++i)
            if (c->item[i].kind == MC_UNCHANGED && manifest_state(m, pass == 0 ? masks : dash, c->item[i].file) == GEN_UNKNOWN)
                adopted += manifest_record(m, pass == 0 ? masks : dash, c->item[i].file);
    }
    if (adopted > 0) manifest_save(manifest, m);
    free(m), free(c);
}

void app_dash_stale_refresh(App *a)
{
    char dir[APP_PATH];
    StaleReport r;
    a->dash_stale[0] = '\0';
    a->dash_stale_ticks = 1;   /* 0 is "never looked" */
    a->stale_ok = 0;
    if (a->kind != APP_KIND_CAR || (!app_car_is_kit(a) && car_race_original_of(&a->car) == NULL) || !app_psd_psd_dir(a, dir, sizeof dir)) return;
    if (app_car_is_kit(a)) {   // a kit: its PSDs in art-source/masks, the PNGs flat in art-generated
        char masks[APP_PATH], dash[APP_PATH], manifest[APP_PATH];
        app_psd_dirs(a, masks, dash, manifest, sizeof masks);
        if (!psd_stale_check_flat(dir, masks, dash, drivable(a) != NULL, &r)) return;
        adopt_the_games(a, masks, dash);
        Manifest *known = calloc(1, sizeof *known);   // which PNGs were touched since Studio made them
        if (known != NULL && manifest_load_cached(manifest, known))
            for (int i = 0; i < r.count; ++i) {
                const GenState state = manifest_state(known, r.item[i].dash ? dash : masks, r.item[i].png);
                r.item[i].edited = state == GEN_EDITED;
                r.item[i].kept = state == GEN_UNKNOWN && r.item[i].state == STALE_NEWER;
            }
        free(known);
    } else if (!psd_stale_check(dir, a->car.piece, a->car.folder, drivable(a) != NULL, &r)) return;
    psd_stale_text(&r, a->dash_stale, sizeof a->dash_stale);
    a->stale = r;
    a->stale_ok = 1;
    app_psd_auto(a, &r);   // a PSD saved since its mask was made: the masks are made again
}

/* what the dash photos are made from changes with the car's masks (mask.generation) and with the dash masks' files: their names, sizes and times in one number */
static unsigned long long masks_sig(const App *a)
{
    char masks[APP_PATH], dash[APP_PATH], manifest[APP_PATH], path[APP_PATH + 256];
    app_psd_dirs(a, masks, dash, manifest, sizeof masks);
    unsigned long long sig = a->mask.generation;
    DIR *d = opendir(dash);
    if (d == NULL) return sig;
    for (const struct dirent *e; (e = readdir(d)) != NULL;) {
        struct stat st;
        if (e->d_name[0] == '.' || snprintf(path, sizeof path, "%s/%s", dash, e->d_name) >= (int)sizeof path || stat(path, &st) != 0) continue;
        unsigned long long one = 1469598103934665603ULL;   /* FNV-1a of the name, then the size and the time */
        for (const char *c = e->d_name; *c != '\0'; c++) one = (one ^ (unsigned char)*c) * 1099511628211ULL;
        one = (one ^ (unsigned long long)st.st_size) * 1099511628211ULL;
        one = (one ^ (unsigned long long)st.st_mtime) * 1099511628211ULL;
        sig += one;   /* the folder's order does not count */
    }
    closedir(d);
    return sig;
}

int app_dash_possible(const App *a, char *why, size_t why_cap)
{
    if (drivable(a) == NULL) return snprintf(why, why_cap, "The dash is of the cars you drive: open one from Edit tweak"), 0;
    if (a->dash.active || app_psd_busy(a) || car_race_busy(&a->race) || a->sheet_active) return snprintf(why, why_cap, "Wait for the run in progress"), 0;
    return 1;
}

void app_dash_free(App *a)
{
    const int serial = a->dash.serial;
    for (int i = 0; i < DASH_PHOTOS; i++) free(a->dash.photo[i].rgba);
    memset(&a->dash, 0, sizeof a->dash);
    a->dash.serial = serial + 1;
    a->dash.cur = -1;
}

int app_dash_start(App *a)
{
    char why[APP_MSG];
    if (!app_dash_possible(a, why, sizeof why)) return say(a, why), 0;
    app_dash_free(a);
    snprintf(a->dash.dir, sizeof a->dash.dir, "%s", a->dir);
    a->dash.sig = masks_sig(a);
    a->dash.active = 1;
    say(a, "taking the dash photos...");
    return 1;
}

void app_dash_stop(App *a)
{
    if (!a->dash.active) return;
    a->dash.stop = 1;
    if (car_race_busy(&a->race)) car_race_stop(&a->race);
}

/* the photo job ended: its picture or its reason into the cell it was for */
static void take(App *a)
{
    DashPhoto *p = &a->dash.photo[a->dash.cur];
    const RaceJob *j = &a->race;
    const size_t bytes = j->ok && j->photo != NULL ? (size_t)j->photo_w * (size_t)j->photo_h * 4 : 0;
    p->rgba = bytes != 0 ? malloc(bytes) : NULL;
    if (p->rgba != NULL) {
        memcpy(p->rgba, j->photo, bytes);
        p->w = j->photo_w, p->h = j->photo_h;
    } else {
        snprintf(p->why, sizeof p->why, "%s", a->dash.stop ? "not taken: stopped" : j->summary[0] != '\0' ? j->summary : "no photo");
    }
    a->dash.serial++;
}

/* the photo of cell `i`: the cockpit with the car's own gauge colours, the Race window's look otherwise */
static int start_cell(App *a, int i, char *why, size_t why_cap)
{
    const ExportCar *car = drivable(a);
    const RaceTrack *track = car_race_track(a->race_track);
    if (car == NULL || track == NULL) return snprintf(why, why_cap, "no car or no track"), 0;
    RaceLook look;
    const char *project = app_race_look(a, car, &look);
    look.cockpit = 1, look.gauge_set = 1, look.gauge_light = GAUGE_FROM_CAR;
    look.format = 1 + i % 2;
    char zip[APP_PATH + 80];
    if (a->photo_zip != NULL && a->photo_zip(a, i == 0, zip, sizeof zip)) return car_race_start_photo_tweak(&a->race, a->game, a->export_src.cd, car, track->stem, i / 2, &look, zip, a->tweak_id, why, why_cap);
    return car_race_start_photo(&a->race, a->game, a->export_src.cd, project, car, track->stem, i / 2, &look, why, why_cap);
}

/* takes the finished photo and starts the next one */
static void run(App *a)
{
    if (!a->dash.active || car_race_busy(&a->race)) return;
    if (a->dash.cur >= 0) take(a);
    int next = a->dash.cur + 1;
    for (; next < DASH_PHOTOS && !a->dash.stop; next++) {
        char why[APP_MSG] = "";
        if (start_cell(a, next, why, sizeof why)) {
            a->dash.cur = next;
            snprintf(a->status, sizeof a->status, "dash photo %d of %d...", next + 1, DASH_PHOTOS);
            return;
        }
        snprintf(a->dash.photo[next].why, sizeof a->dash.photo[next].why, "%s", why);
    }
    int done = 0;
    for (int i = 0; i < DASH_PHOTOS; i++) done += a->dash.photo[i].rgba != NULL;
    for (int i = 0; i < DASH_PHOTOS; i++)
        if (a->dash.photo[i].rgba == NULL && a->dash.photo[i].why[0] == '\0') snprintf(a->dash.photo[i].why, sizeof a->dash.photo[i].why, "not taken: stopped");
    a->dash.active = 0;
    a->dash.cur = -1;
    a->dash.serial++;
    snprintf(a->status, sizeof a->status, "dash photos: %d of %d%s", done, DASH_PHOTOS, a->dash.stop ? " (stopped)" : "");
}

int app_dash_poll(App *a)
{
    if (a->dash.dir[0] != '\0' && strcmp(a->dash.dir, a->dir) != 0) app_dash_free(a);   /* another project */
    if (a->kind == APP_KIND_CAR && (a->dash_stale_ticks == 0 || ++a->dash_stale_ticks >= STALE_EVERY)) app_dash_stale_refresh(a);   // at once at the first frame, then now and then
    run(a);
    if (a->dash.dir[0] != '\0' && !a->dash.active && ++a->dash.ticks >= STALE_EVERY) {   /* the dash masks' folder read now and then, not at every frame */
        a->dash.ticks = 0;
        a->dash.stale = masks_sig(a) != a->dash.sig;
    }
    return a->dash.active;
}

void app_dash_describe(const App *a, char *out, size_t cap)
{
    static const char *const NAMES[DASH_PHOTOS] = { "day-16:9", "day-21:9", "night-16:9", "night-21:9" };
    size_t used = (size_t)snprintf(out, cap, "dash:");
    for (int i = 0; i < DASH_PHOTOS && used < cap; i++) {
        const DashPhoto *p = &a->dash.photo[i];
        if (p->rgba != NULL) used += (size_t)snprintf(out + used, cap - used, " %s %dx%d", NAMES[i], p->w, p->h);
        else used += (size_t)snprintf(out + used, cap - used, " %s %s", NAMES[i], p->why[0] != '\0' ? "failed" : "none");
    }
    if (a->dash.stale && used < cap) snprintf(out + used, cap - used, " stale");
}
