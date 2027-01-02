/* The Masks panel of an original track (app.h's app_track_mask*, dep103 phase B): the folder's masks scanned, the PNGs made from the PSDs that need them, one mask shown over its texture. */
#include "app.h"
#include "app_job.h"
#include "app_light.h"
#include "app_kit_track_psd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "formats/psd_mask.h"
#include "track_mask_make_psd.h"
#include "project_art.h"
#include "track_tex.h"
#include "library.h"

/* The art source of what is open (dep103's TrackArtSource): the folder whose mask PSDs and PNGs the panel works on (track_masks_folders), the track's stem, and where its textures are read
 * from. An original track (the Track light window) reads the CD's; an own track (the track editor) reads the project's own art FAM, art= of its project.ini; a whole track (a kit) reads the
 * stage on show, over the kit's copy of its midday art. */
typedef struct {
    char root[APP_PATH];
    char stem[16];
    char fam[APP_PATH];   /* "" for an original track: its textures are the CD's */
} ArtSource;

static int art_source(const App *a, ArtSource *out)
{
    memset(out, 0, sizeof *out);
    if (a->kind == APP_KIND_LIGHT && a->original_dir[0] != '\0' && original_track_stem_of(a->original_dir, out->stem, sizeof out->stem)) return snprintf(out->root, sizeof out->root, "%s", a->original_dir), 1;
    if (a->kind == APP_KIND_KIT && a->dir[0] != '\0') {
        snprintf(out->stem, sizeof out->stem, "%s", a->kit_info.stem);
        snprintf(out->fam, sizeof out->fam, "%s/base/%d/day-english.fam", a->dir, a->tmask_stage + 1);
        return snprintf(out->root, sizeof out->root, "%s/stage%d", a->dir, a->tmask_stage + 1), 1;
    }
    if (a->kind != APP_KIND_TRACK || a->dir[0] == '\0') return 0;
    snprintf(out->stem, sizeof out->stem, "%s", a->project.stem);
    if (a->project.art[0] != '\0') {
        if (a->project.art[0] == '/') snprintf(out->fam, sizeof out->fam, "%s", a->project.art);
        else snprintf(out->fam, sizeof out->fam, "%s/%s", a->dir, a->project.art);
    }
    return snprintf(out->root, sizeof out->root, "%s", a->dir), 1;
}

static int stem_of(const App *a, char *stem, size_t cap)
{
    ArtSource src;
    if (!art_source(a, &src)) return 0;
    snprintf(stem, cap, "%s", src.stem);
    return 1;
}

static double clock_of(const App *a)
{
    return a->kind == APP_KIND_LIGHT ? a->light.now : a->tmask_now;
}

static void drop_picture(App *a)
{
    free(a->tmask_rgba);
    a->tmask_rgba = NULL;
    a->tmask_w = a->tmask_h = 0;
    a->tmask_sel = -1;
    ++a->tmask_serial;
}

/* the textures of the track from the game's files, when they are there: for the sizes and the pictures. The set is kept (a click on a row must not read and decode the track's whole file
 * again, a slow volume made it a freeze): opened the first time and again when the scan reads the folders again (`fresh`) or the track is another (the one set stays until then: one track's file, about 1 MB).
 * The caller never closes it. NULL when the files are not there (that too is kept). */
static TrackTexSet *tex_set;
static char tex_key[APP_PATH + 40];
static int tex_have, tex_opens, file_reads;

static TrackTexSet *textures(const App *a, const char *stem, int fresh)
{
    ArtSource src;
    char key[APP_PATH + 40];
    const int fam = art_source(a, &src) && src.fam[0] != '\0';
    char serial[16] = "";
    if (fam && a->kind == APP_KIND_TRACK) snprintf(serial, sizeof serial, "%d", a->scenery_art_serial);   /* its pictures may have been written */
    snprintf(key, sizeof key, "%s|%s", fam ? src.fam : a->export_src.cd, fam ? serial : stem);
    if (tex_have && !fresh && strcmp(key, tex_key) == 0) return tex_set;
    track_tex_close(tex_set);
    ++tex_opens;
    if (fam && a->kind == APP_KIND_TRACK) {   /* the project's own pictures, when it has changed some */
        size_t size = 0;
        char why[1];
        uint8_t *bytes = project_art_fam_built(a->dir, src.fam, project_models_removed(&a->project), &size, why, sizeof why);
        tex_set = bytes != NULL ? track_tex_open_bytes(bytes, size, NULL, 0) : NULL;
    } else {
        tex_set = fam ? track_tex_open_fam(src.fam, NULL, 0) : a->export_src.cd[0] != '\0' ? track_tex_open(a->export_src.cd, stem, NULL, 0) : NULL;
    }
    snprintf(tex_key, sizeof tex_key, "%s", key);
    tex_have = 1;
    return tex_set;
}

const TrackTexSet *app_track_textures(const App *a, const char *stem) { return textures(a, stem, 0); }

int app_track_masks_reads(void)
{
    return tex_opens + file_reads;
}

int app_track_masks_fam_opens(void)
{
    return tex_opens;
}

static const char *root_of(const App *a)
{
    static ArtSource src;
    return art_source(a, &src) ? src.root : "";
}

/* what shows the masks is made again with them as they are now: the comparison's photos, and a Retouch's Live view */
static void photos_again(App *a)
{
    app_live_art_changed(a);   /* the game reads the masks as it loads the track */
    if (a->kind != APP_KIND_LIGHT) return;
    ++a->light.edit_serial;
    a->light.edit_at = a->light.now;
    memset(a->light.compare.shown, 0, sizeof a->light.compare.shown);
}

/* the PNGs of the track against the game repo's data/track_masks (read once per scan, never per frame): the list the panel shows. Nothing when the repo's data/ is not set. */
static void changes_scan(App *a, const char *stem)
{
    char why[OT_WHY] = "";
    memset(&a->tmask_changes, 0, sizeof a->tmask_changes);
    a->tmask_changes_have = 0;
    if (a->kind == APP_KIND_KIT || app_repo_data(a)[0] == '\0') return;   // a whole track's masks are its own, not the game's
    a->tmask_changes_have = track_masks_publish_plan(root_of(a), app_repo_data(a), stem, &a->tmask_changes, why, sizeof why);
    if (!a->tmask_changes_have) memset(&a->tmask_changes, 0, sizeof a->tmask_changes);
}

int app_track_masks_refresh(App *a)
{
    char stem[16], why[APP_MSG] = "";
    if (!stem_of(a, stem, sizeof stem)) return 0;
    TrackTexSet *set = textures(a, stem, 1);   // the scan reads the game's file again
    TrackTexInfo info[TRACK_TEX_MAX];
    int n = 0;
    for (int i = 0; set != NULL && i < track_tex_count(set) && n < TRACK_TEX_MAX; ++i) info[n++] = *track_tex_info(set, i);
    drop_picture(a);
    a->tmask_note[0] = '\0';
    if (!track_masks_scan(root_of(a), info, n, &a->tmasks, why, sizeof why)) {
        memset(&a->tmasks, 0, sizeof a->tmasks);
        memset(&a->tmask_changes, 0, sizeof a->tmask_changes);
        a->tmask_changes_have = 0;
        snprintf(a->tmask_note, sizeof a->tmask_note, "%s", why);
        return a->tmasks_loaded = 1, 0;
    }
    a->tmask_psd_seen = track_masks_newest_psd(root_of(a));
    changes_scan(a, stem);
    app_light_pools(a);   /* a lamp mark painted or removed moves where the pools are */
    return a->tmasks_loaded = 1;
}

/* The PNGs are made from the PSDs in a thread (a slow or network disk must not freeze the window): the job works on its own copy of the folder, the scan and the names */
enum { MAKE_LOAD, MAKE_SAVED_AGAIN, MAKE_UPDATE };

static struct {
    AppJob job;
    char root[APP_PATH];
    TrackMasks m;                             /* big: not on the stack */
    int what, written, ok;
    char why[APP_MSG];
} make;

static void make_work(void *arg)
{
    (void)arg;
    app_job_slow();
    int written = 0;
    make.ok = track_masks_generate(make.root, &make.m, &written, make.why, sizeof make.why);
    make.written = written;
}

static void saved_again(App *a)
{
    photos_again(a);
    snprintf(a->status, sizeof a->status, "masks: a PSD was saved again: the PNGs are made again");
}

/* the thread has ended: the folder is scanned again and the window says what was made */
static void make_done(App *a)
{
    a->tmasks_making = 0;
    library_changed();   // PNGs may be written, also when a later one failed
    if (strcmp(make.root, root_of(a)) != 0) return;   // another track is open by now
    app_track_masks_refresh(a);
    if (!make.ok) snprintf(a->tmask_note, sizeof a->tmask_note, "%s", make.why);
    if (make.what == MAKE_UPDATE) {
        if (!make.ok) return;
        if (make.written > 0) photos_again(a);
        snprintf(a->status, sizeof a->status, "masks: %d PNG%s made from the PSDs", make.written, make.written == 1 ? "" : "s");
        return;
    }
    if (make.ok) snprintf(a->status, sizeof a->status, "masks: %d PNG%s made from the PSDs", make.written, make.written == 1 ? "" : "s");
    if (make.what == MAKE_SAVED_AGAIN) saved_again(a);
}

void app_track_masks_making_poll(App *a)
{
    if (a->tmasks_making && !app_job_running(&make.job)) make_done(a);
}

void app_track_masks_wait(App *a)
{
    if (!a->tmasks_making) return;
    app_job_wait(&make.job);
    make_done(a);
}

/* A quick disk is done before the frame is drawn */
static void make_start(App *a, int what)
{
    snprintf(make.root, sizeof make.root, "%s", root_of(a));
    make.m = a->tmasks;
    make.what = what;
    make.why[0] = '\0';
    a->tmasks_making = 1;
    if (!app_job_start(&make.job, make_work, NULL)) make_work(NULL);   // no thread: here
    if (!app_job_running_after(&make.job, 200)) make_done(a);
}

/* An original track's PNG with no PSD gets one, with the texture from the game's files under it: everything in art-generated is made from art-source. */
static void adopt_pngs(App *a)
{
    char stem[16], why[APP_MSG] = "";
    if (a->kind == APP_KIND_KIT || !stem_of(a, stem, sizeof stem)) return;
    int carried = 0;
    for (int i = 0; i < a->tmasks.count; ++i) {
        if (a->tmasks.row[i].state != TM_PNG_SOURCE) continue;
        TrackTexSet *set = textures(a, stem, 0);
        int w = 0, h = 0;
        uint8_t *tex = NULL;
        if (set != NULL && track_tex_rgba(set, a->tmasks.row[i].name, &w, &h, &tex)) carried += track_masks_carry(root_of(a), a->tmasks.row[i].name, tex, w, h, a->kind == APP_KIND_LIGHT, why, sizeof why);
        free(tex);
    }
    if (carried > 0) app_track_masks_refresh(a), library_changed();
}

static int load_masks(App *a, int what)
{
    if (a->tmasks_loaded) return 1;
    app_track_masks_wait(a);   // another track's, still being made
    if (!app_track_masks_refresh(a)) return 0;
    adopt_pngs(a);
    if (a->tmasks.to_make > 0) {
        make_start(a, what);
    } else {
        track_masks_lock(root_of(a), &a->tmasks);
        if (what == MAKE_SAVED_AGAIN) saved_again(a);
    }
    return 1;
}

int app_track_masks_load(App *a)
{
    return load_masks(a, MAKE_LOAD);
}

int app_track_masks_load_now(App *a)
{
    const int ok = load_masks(a, MAKE_LOAD);
    app_track_masks_wait(a);
    return ok;
}

int app_track_mask_select(App *a, int i)
{
    char stem[16];
    drop_picture(a);
    a->tmask_note[0] = '\0';
    if (!stem_of(a, stem, sizeof stem) || i < 0 || i >= a->tmasks.count) return 0;
    const TrackMaskRow *row = &a->tmasks.row[i];
    unsigned char *marks = NULL;
    unsigned mw = 0, mh = 0;
    if (row->state != TM_NONE && row->has_png) ++file_reads;
    if (row->state == TM_NONE || !row->has_png || !track_masks_load(root_of(a), row->name, &marks, &mw, &mh)) {   // no mask to lay over it: the texture as it is
        TrackTexSet *set = textures(a, stem, 0);
        int tw = 0, th = 0;
        uint8_t *tex = NULL;
        const int ok = set != NULL && track_tex_rgba(set, row->name, &tw, &th, &tex);
        a->tmask_sel = i;
        if (!ok) return snprintf(a->tmask_note, sizeof a->tmask_note, "the game's files were not found: there is no texture to show"), 0;
        a->tmask_rgba = tex, a->tmask_w = tw, a->tmask_h = th;
        ++a->tmask_serial;
        snprintf(a->tmask_note, sizeof a->tmask_note, row->state == TM_NONE ? "this texture has no mask" : row->state == TM_EMPTY ? "nothing is painted in this PSD's mask layer, and there is no PNG" : "no PNG to show");
        return 1;
    }
    TrackTexSet *set = textures(a, stem, 0);
    int tw = 0, th = 0;
    uint8_t *tex = NULL;
    if (set == NULL || !track_tex_rgba(set, row->name, &tw, &th, &tex)) {
        tw = (int)mw, th = (int)mh;   // no texture (the game's files are not found): the mask alone, on dark grey
        tex = malloc((size_t)tw * (size_t)th * 4);
        for (size_t k = 0; tex != NULL && k < (size_t)tw * (size_t)th; ++k) memcpy(tex + k * 4, "\x30\x30\x30\xff", 4);
        snprintf(a->tmask_note, sizeof a->tmask_note, "the game's files were not found: the mask is shown without its texture");
    }
    if (tex == NULL) return free(marks), 0;
    for (int y = 0; y < th; ++y)   // the mask scaled to the texture by nearest neighbour, as the game does
        for (int x = 0; x < tw; ++x) {
            const unsigned char m = marks[((size_t)y * mh / (size_t)th) * mw + ((size_t)x * mw / (size_t)tw)];
            uint8_t *p = tex + ((size_t)y * (size_t)tw + (size_t)x) * 4;
            if (m == TRACK_MASK_REFLECTIVE) p[0] = (uint8_t)((p[0] + 2 * 0) / 3), p[1] = (uint8_t)((p[1] + 2 * 230) / 3), p[2] = (uint8_t)((p[2] + 2 * 210) / 3), p[3] = 255;
            else if (m == TRACK_MASK_LAMP) p[0] = 255, p[1] = 230, p[2] = 0, p[3] = 255;
            else if (m == TRACK_MASK_LIT) p[0] = 0, p[1] = 230, p[2] = 0, p[3] = 255;
        }
    free(marks);
    a->tmask_rgba = tex, a->tmask_w = tw, a->tmask_h = th, a->tmask_sel = i;
    ++a->tmask_serial;
    return 1;
}

int app_track_mask_regenerate(App *a)
{
    char why[APP_MSG] = "", name[TRACK_TEX_NAME];
    const int sel = a->tmask_sel;
    if (sel < 0 || sel >= a->tmasks.count) return snprintf(a->tmask_note, sizeof a->tmask_note, "pick a mask first"), 0;
    snprintf(name, sizeof name, "%s", a->tmasks.row[sel].name);
    if (a->tmasks.row[sel].state == TM_CARRY) return app_track_masks_update(a);   // painted in the PNG: carried into the PSD, not replaced by it
    if (!track_masks_regenerate(root_of(a), name, why, sizeof why)) return snprintf(a->tmask_note, sizeof a->tmask_note, "%s", why), 0;
    app_track_masks_refresh(a);
    for (int i = 0; i < a->tmasks.count; ++i)
        if (strcmp(a->tmasks.row[i].name, name) == 0) app_track_mask_select(a, i);
    snprintf(a->status, sizeof a->status, "masks: %s made again from its PSD", name);
    library_changed();
    return 1;
}

/* the new PSD of `name` on show, and said */
static int psd_made(App *a, const char *name)
{
    a->tmask_note[0] = '\0';
    app_track_masks_refresh(a);
    for (int i = 0; i < a->tmasks.count; ++i)
        if (strcmp(a->tmasks.row[i].name, name) == 0) app_track_mask_select(a, i);
    char psd[APP_PATH], png[APP_PATH];
    const char *root = root_of(a);
    track_masks_folders(root, psd, png, sizeof psd);
    snprintf(a->status, sizeof a->status, "masks: %s.psd made in %s: paint its mask layer", name, psd + strlen(root) + 1);
    library_changed();
    return 1;
}

int app_track_mask_create_psd(App *a)
{
    char stem[16], name[TRACK_TEX_NAME], why[APP_MSG] = "";
    const int sel = a->tmask_sel;
    if (!stem_of(a, stem, sizeof stem)) return 0;
    if (sel < 0 || sel >= a->tmasks.count) return snprintf(a->tmask_note, sizeof a->tmask_note, "pick a texture first"), 0;
    if (a->tmasks.row[sel].has_psd) return snprintf(a->tmask_note, sizeof a->tmask_note, "this texture has a PSD already"), 0;
    snprintf(name, sizeof name, "%s", a->tmasks.row[sel].name);
    if (a->kind == APP_KIND_KIT) {   /* from the kit's own pictures: a saved PSD makes them */
        if (!app_kit_track_psd_make_one(a, a->tmask_stage + 1, name, why, sizeof why)) return snprintf(a->tmask_note, sizeof a->tmask_note, "%s", why), 0;
        return psd_made(a, name);
    }
    TrackTexSet *set = textures(a, stem, 0);
    int tw = 0, th = 0;
    uint8_t *tex = NULL;
    const int have = set != NULL && track_tex_rgba(set, name, &tw, &th, &tex);
    if (!have) return snprintf(a->tmask_note, sizeof a->tmask_note, "the game's files were not found: there is no texture to make a PSD from"), 0;
    const int ok = track_mask_make_psd(root_of(a), name, tex, tw, th, a->kind == APP_KIND_LIGHT, why, sizeof why);
    free(tex);
    if (!ok) return snprintf(a->tmask_note, sizeof a->tmask_note, "%s", why), 0;
    return psd_made(a, name);
}

int app_track_masks_reveal(App *a)
{
    char src[APP_PATH], gen[APP_PATH];
    struct stat st;
    const char *root = root_of(a);
    if (root[0] == '\0') return 0;
    track_masks_folders(root, src, gen, sizeof src);
    if (stat(src, &st) != 0 || !S_ISDIR(st.st_mode)) {
        snprintf(a->tmask_note, sizeof a->tmask_note, "There is no PSD folder yet: Create PSD makes it");
        return 0;
    }
    snprintf(a->reveal, sizeof a->reveal, "%s", src);
    return 1;
}

int app_track_masks_update(App *a)
{
    app_track_masks_wait(a);
    if (!a->tmasks_loaded && !app_track_masks_refresh(a)) return 0;
    make_start(a, MAKE_UPDATE);
    return a->tmasks_making || make.ok;
}

int app_track_masks_rescan(App *a)
{
    if (!app_track_masks_refresh(a)) return 0;
    photos_again(a);
    snprintf(a->status, sizeof a->status, "masks: scanned again (%d texture%s)", a->tmasks.count, a->tmasks.count == 1 ? "" : "s");
    return 1;
}

void app_track_masks_stage(App *a, int stage)
{
    if (stage == a->tmask_stage) return;
    drop_picture(a);
    a->tmask_stage = stage;
    a->tmasks_loaded = 0;
}

int app_track_masks_changes_text(const App *a, char *out, size_t cap)
{
    char stem[16];
    if (cap > 0) out[0] = '\0';
    if (!a->tmask_changes_have || !stem_of(a, stem, sizeof stem)) return 0;
    original_track_publish_text(&a->tmask_changes, stem, out, cap);
    return 1;
}

/* Copy to game repo (app.h): the preview is the light files and the masks' PNGs of the open original track against data/; the copy writes the changed and new ones */
int app_original_copy_ask(App *a)
{
    if (a->kind == APP_KIND_CAR) return app_car_copy_ask(a);
    a->publish_car = 0;
    OriginalPublish *plan = &a->publish_plan;
    char why[OT_WHY] = "", stem[16];
    if (!app_original_can_copy(a)) return snprintf(a->status, sizeof a->status, "copy to game repo: the game repo's data/ is not set (--port-data, or repo data in workspace.txt)"), 0;
    if (app_modified(a)) return snprintf(a->status, sizeof a->status, "copy to game repo: Save the light file first"), 0;
    if (!original_track_stem_of(a->original_dir, stem, sizeof stem)) return 0;
    app_track_masks_load_now(a);   // the PNGs are made from the PSDs before they are compared
    if (!original_track_publish_plan(a->original_dir, app_repo_data(a), plan, why, sizeof why) || !track_masks_publish_plan(a->original_dir, app_repo_data(a), stem, plan, why, sizeof why))
        return snprintf(a->status, sizeof a->status, "copy to game repo: %s", why), 0;
    original_track_publish_text(plan, stem, a->publish_text, sizeof a->publish_text);
    a->publish_dialog = 1;
    return 1;
}

int app_original_copy(App *a)
{
    if (a->publish_car) return app_car_copy(a);
    char why[OT_WHY] = "";
    int written = 0;
    a->publish_dialog = 0;
    if (!app_original_can_copy(a)) return 0;
    if (!original_track_publish(a->original_dir, app_repo_data(a), &written, why, sizeof why) || !track_masks_publish(a->original_dir, app_repo_data(a), &a->publish_plan, &written, why, sizeof why))
        return snprintf(a->status, sizeof a->status, "copy to game repo: %s", why), 0;
    snprintf(a->status, sizeof a->status, "copied to the game repo: %d file%s written into %s", written, written == 1 ? "" : "s", app_repo_data(a));
    return 1;
}

int app_original_check_all(App *a, char *out, size_t cap)
{
    int tracks = 0, masks = 0, equal = 0, differ = 0, added = 0, failed = 0, accept_bad = 0;
    char detail[1024] = "";
    char why[OT_WHY] = "";
    if (a->workspace[0] == '\0' || app_repo_data(a)[0] == '\0') return snprintf(out, cap, "originals: needs a workspace and the game's data folder"), 0;
    for (int i = 0; i < OT_STEMS; ++i) {
        char dir[APP_PATH];
        if (!original_track_dir(a->workspace, original_track_stem(i), dir, sizeof dir) || !original_track_present(dir)) continue;
        ++tracks;
        static TrackMasks m;   // big: not on the stack
        int written = 0;
        OriginalPublish plan;
        memset(&plan, 0, sizeof plan);
        if (!track_masks_scan(dir, NULL, 0, &m, why, sizeof why)) continue;   // no masks in that folder
        if (!track_masks_generate(dir, &m, &written, why, sizeof why) || !track_masks_publish_plan(dir, app_repo_data(a), original_track_stem(i), &plan, why, sizeof why)) ++failed;
        masks += plan.count, equal += plan.same, differ += plan.changed, added += plan.added;
        char report[1024] = "";   // the acceptance check: a track made by hand through the same code path may differ only in the mask folders
        const int bad = original_track_acceptance(dir, original_track_stem(i), a->data_dir, report, sizeof report, why, sizeof why);
        if (bad < 0) ++failed;
        else if (bad > 0 && detail[0] == '\0') snprintf(detail, sizeof detail, " %s:\n%s", original_track_stem(i), report);
        accept_bad += bad > 0 ? bad : 0;
    }
    snprintf(out, cap, "originals: %d tracks, %d masks: %d equal, %d differ, %d new in the workspace; acceptance: %d differences outside art-source/masks%s%s%s", tracks, masks, equal, differ, added, accept_bad,
             failed > 0 ? "; failed: " : "", failed > 0 ? why : "", detail);
    return differ == 0 && failed == 0 && accept_bad == 0;
}

int app_track_masks_poll(App *a)
{
    const char *root = root_of(a);
    if (a->tmasks_making || app_kit_track_psd_working() || !a->tmasks_loaded || root[0] == '\0' || clock_of(a) < a->tmask_check_at) return 0;
    a->tmask_check_at = clock_of(a) + 1.0;
    if (track_masks_newest_psd(root) <= a->tmask_psd_seen) return 0;
    a->tmasks_loaded = 0;   // a PSD was saved again: scan, make the PNGs, and show the photos again with them
    load_masks(a, MAKE_SAVED_AGAIN);
    return 1;
}
