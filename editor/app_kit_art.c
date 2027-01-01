/* See app_kit.h: the pictures of a whole track (kit_art.h), and an own track's. */
#include "app.h"
#include "app_internal.h"
#include "build.h"
#include "formats/png.h"
#include "kit_art.h"
#include "kit_track_psd.h"
#include "app_kit_track_psd.h"
#include "library.h"
#include "project_art.h"
#include "studio/fsio.h"
#include "studio/track_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the path of an own track's art=; 0 when it has none */
static int own_art(const App *a, char *out, size_t cap)
{
    if (a->project.art[0] == '\0') return 0;
    if (a->project.art[0] == '/') return snprintf(out, cap, "%s", a->project.art) < (int)cap;
    return snprintf(out, cap, "%s/%s", a->dir, a->project.art) < (int)cap;
}

/* an own track's pictures were written: what shows them reads them again */
void app_track_pictures_changed(App *a)
{
    library_changed();
    app_live_art_changed(a);
    if (a->kind != APP_KIND_TRACK) return;
    a->scenery_art_path[0] = '\0';
    a->scenery_art_serial++;
    char why[200] = "";
    a->live_art_count = build_scenery_pictures(&a->project, a->dir, a->live_art, TRACK_SCENERY_OWN_MAX, why, sizeof why);
    if (a->live_art_count < 0) a->live_art_count = 0;
}

int app_kit_art_show(App *a, int stage, int part)
{
    char why[200] = "";
    if (a->kart.scanned && a->kart.stage == stage && a->kart.part == part) return 1;
    kit_art_free(&a->kart.art);
    png_free(a->kart.rgba);
    a->kart.rgba = NULL;
    a->kart.stage = stage, a->kart.part = part, a->kart.sel = -1, a->kart.scanned = 1;   /* scanned even when it fails: not again at each frame */
    if (a->kind == APP_KIND_TRACK) {   /* a track made from scratch: its art= unpacked in the project first */
        char art[APP_PATH];
        if (!own_art(a, art, sizeof art) || !project_art_unpack(a->dir, art, why, sizeof why)) {
            snprintf(a->status, sizeof a->status, "pictures: %s", why);
            return 0;
        }
    }
    if (kit_art_scan(a->dir, stage, part, &a->kart.art, why, sizeof why)) return 1;
    snprintf(a->status, sizeof a->status, "pictures: %s", why);
    return 0;
}

/* The file's pixels as RGBA; NULL when it is no PNG. */
static uint8_t *rgba_of(const char *path, int *w, int *h)
{
    ExchangeError err = { { 0 } };
    size_t size = 0;
    PngImage img;
    uint8_t *data = fsio_read_file(path, &size, &err), *out = NULL;
    if (data != NULL && png_read(data, size, &img) == PNG_OK) {
        const size_t n = (size_t)img.width * img.height;
        out = img.indexed ? malloc(n * 4) : img.pixels;
        for (size_t i = 0; img.indexed && out != NULL && i < n; ++i) memcpy(out + i * 4, img.palette + img.pixels[i] * 3, 3), out[i * 4 + 3] = 255;
        if (img.indexed) png_free(img.pixels);
        *w = (int)img.width, *h = (int)img.height;
    }
    free(data);
    return out;
}

static int picked_path(App *a, char *path, size_t cap)
{
    return a->kart.sel >= 0 && a->kart.sel < a->kart.art.count && kit_art_path(a->dir, a->kart.stage, a->kart.part, a->kart.art.item[a->kart.sel].name, path, cap);
}

int app_kit_art_pick(App *a, int i)
{
    char path[APP_PATH];
    a->kart.sel = i;
    png_free(a->kart.rgba);
    a->kart.rgba = NULL;
    if (!picked_path(a, path, sizeof path)) return 0;
    a->kart.rgba = rgba_of(path, &a->kart.w, &a->kart.h);
    a->kart.new_w = a->kart.w, a->kart.new_h = a->kart.h;
    a->kart.serial++;
    return a->kart.rgba != NULL;
}

const KitSizeNote *app_kit_size_notes(App *a, int *count)
{
    if (!a->kart.sizes_read) {
        free(a->kart.sizes);
        a->kart.sizes = malloc(KIT_ART_SIZE_NOTES * sizeof *a->kart.sizes);
        a->kart.size_count = a->kart.sizes != NULL ? kit_art_size_notes(a->dir, a->kart.sizes, KIT_ART_SIZE_NOTES) : 0;
        a->kart.sizes_read = 1;
    }
    *count = a->kart.size_count;
    return a->kart.sizes;
}

void app_kit_art_reread(App *a)
{
    app_live_art_changed(a);
    a->kart.sizes_read = 0;
    char name[KIT_ART_NAME] = "";
    if (!a->kart.scanned) return;
    if (a->kind == APP_KIND_TRACK) app_track_pictures_changed(a);   /* painted outside: what shows them elsewhere reads them again too */
    if (a->kart.sel >= 0 && a->kart.sel < a->kart.art.count) snprintf(name, sizeof name, "%s", a->kart.art.item[a->kart.sel].name);
    a->kart.scanned = 0;
    app_kit_art_show(a, a->kart.stage, a->kart.part);
    for (int i = 0; name[0] != '\0' && i < a->kart.art.count; ++i)
        if (strcmp(a->kart.art.item[i].name, name) == 0) app_kit_art_pick(a, i);
}

/* a picture of the day bank put in or back: its texture PSD takes it, or the next save of that PSD would bring the old one back */
static void psd_follows(App *a, const char *name, int all_banks)
{
    char why[200] = "";
    if (a->kind != APP_KIND_KIT || (!all_banks && strcmp(TRACK_KIT_PARTS[a->kart.part].kit, "art/day-english") != 0)) return;
    if (!kit_track_psd_follow(a->dir, a->kart.stage, name, why, sizeof why)) snprintf(a->status, sizeof a->status, "%s", why);
}

int app_kit_art_revert(App *a)
{
    a->kart.sizes_read = 0;
    char why[200] = "";
    const int i = a->kart.sel;
    if (i < 0 || i >= a->kart.art.count) return 0;
    const int added = a->kart.art.item[i].added;
    char name[KIT_ART_NAME];
    snprintf(name, sizeof name, "%s", a->kart.art.item[i].name);
    if (added && a->kind == APP_KIND_TRACK && strncmp(name, "c1/c", 4) == 0) {   /* an own track's objects name the picture by its bank */
        const int picture = atoi(name + 4);
        for (int k = 0; k < a->trace.scenery_count; ++k)
            if (a->trace.scenery[k].picture == picture) {
                snprintf(a->status, sizeof a->status, "revert: object %d shows this picture: remove it first", k + 1);
                return 0;
            }
    }
    if (added && a->kind == APP_KIND_TRACK && strncmp(name, "c0/c", 4) == 0) {   /* an own track's points name a road texture by its bank */
        const int texture = atoi(name + 4);
        for (int k = 0; k < a->trace.key_count; ++k)
            if ((a->trace.keys[k].has & TRACE_KEY_ROAD_PICTURE) && a->trace.keys[k].road_picture == texture) {
                snprintf(a->status, sizeof a->status, "revert: the road shows this texture from point %d: give it another first", a->trace.keys[k].point + 1);
                return 0;
            }
    }
    app_kit_track_psd_stop(a);   /* one writer of the kit at a time */
    if (!kit_art_revert(a->dir, a->kart.stage, a->kart.part, name, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "revert: %s", why);
        return 0;
    }
    app_track_pictures_changed(a);
    if (added) {   /* it is gone from the list: read the bank again */
        a->kart.scanned = 0;
        app_kit_art_show(a, a->kart.stage, a->kart.part);
        app_kit_plan_reread(a);
        snprintf(a->status, sizeof a->status, "%s is taken out", name);
        return 1;
    }
    snprintf(a->status, sizeof a->status, "%s is the original's again", a->kart.art.item[i].name);
    a->kart.art.changed -= a->kart.art.item[i].changed;
    a->kart.art.item[i].changed = 0;
    psd_follows(a, name, 0);
    app_kit_art_pick(a, i);
    return 1;
}

int app_kit_art_set(App *a, int png, int w, int h)
{
    a->kart.sizes_read = 0;
    char why[200] = "";
    const int i = a->kart.sel;
    if (i < 0 || i >= a->kart.art.count) return 0;
    char name[KIT_ART_NAME];
    snprintf(name, sizeof name, "%s", a->kart.art.item[i].name);
    int banks = 1;
    app_kit_track_psd_stop(a);
    const int ok = a->kart.all_banks ? kit_art_set_all(a->dir, a->kart.stage, name, png ? a->tex_png : NULL, w, h, &banks, why, sizeof why)
                                     : kit_art_set(a->dir, a->kart.stage, a->kart.part, name, png ? a->tex_png : NULL, w, h, why, sizeof why);
    if (!ok) {
        snprintf(a->status, sizeof a->status, "picture: %s", why);
        return 0;
    }
    app_track_pictures_changed(a);
    app_kit_art_reread(a);
    if (banks > 1) snprintf(a->status, sizeof a->status, "%s is %d x %d in %d banks", name, a->kart.w, a->kart.h, banks);
    else snprintf(a->status, sizeof a->status, "%s is %d x %d", name, a->kart.w, a->kart.h);
    psd_follows(a, name, a->kart.all_banks);
    return 1;
}

int app_kit_art_add(App *a)
{
    a->kart.sizes_read = 0;
    char why[200] = "";
    int id = 0, kind = 0;
    if (!kit_art_add(a->dir, a->kart.stage, a->tex_png, 0, 0, &id, &kind, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "add: %s", why);
        return 0;
    }
    app_track_pictures_changed(a);
    a->kart.scanned = 0;
    app_kit_art_show(a, a->kart.stage, a->kart.part);
    app_kit_plan_reread(a);
    char folder[32], end[32];   /* a bank of its own (c1/c<id>/...), or an entry NN00 of the one bank */
    snprintf(folder, sizeof folder, "c1/c%d/", id);
    snprintf(end, sizeof end, "_%02d00.png", id);
    for (int i = 0; i < a->kart.art.count; ++i) {
        const KitPicture *p = &a->kart.art.item[i];
        const size_t n = strlen(p->name), e = strlen(end);
        if (p->added && (strncmp(p->name, folder, strlen(folder)) == 0 || (n > e && strcmp(p->name + n - e, end) == 0))) app_kit_art_pick(a, i);
    }
    if (kind < 0) snprintf(a->status, sizeof a->status, "added: roadside picture %d", id + 1);
    else snprintf(a->status, sizeof a->status, "added: texture %d, object kind %d", id, kind);
    return 1;
}

int app_kit_art_add_road(App *a)
{
    a->kart.sizes_read = 0;
    char why[200] = "", like[KIT_ART_NAME];
    int id = 0;
    if (a->kart.sel < 0 || a->kart.sel >= a->kart.art.count) return 0;
    snprintf(like, sizeof like, "%s", a->kart.art.item[a->kart.sel].name);
    if (!kit_art_add_road(a->dir, a->kart.stage, like, a->tex_png, &id, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "add road texture: %s", why);
        return 0;
    }
    app_track_pictures_changed(a);
    a->kart.scanned = 0;
    app_kit_art_show(a, a->kart.stage, a->kart.part);
    app_kit_plan_reread(a);
    char folder[32];
    snprintf(folder, sizeof folder, "c0/c%d/", id);
    const char *file = strrchr(like, '/');   /* the new group's picture of the same letter and size */
    for (int i = 0; file != NULL && i < a->kart.art.count; ++i) {
        const char *name = a->kart.art.item[i].name;
        if (strncmp(name, folder, strlen(folder)) == 0 && strcmp(name + strlen(folder) - 1, file) == 0) app_kit_art_pick(a, i);
    }
    snprintf(a->status, sizeof a->status, "added: road texture %d", id);
    return 1;
}

int app_kit_art_open(App *a)
{
    char path[APP_PATH];
    if (!picked_path(a, path, sizeof path)) return 0;
    snprintf(a->open_file, sizeof a->open_file, "%s", path);
    return 1;
}
