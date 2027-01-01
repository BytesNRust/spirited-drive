/* The Track light window's side of the App (app.h, light_ui.h): the mode's session, the photo and its auto-refresh. */
#include "car_race.h"
#include "light_engine_file.h"
#include "app.h"
#include "app_light_private.h"
#include "formats/tri.h"
#include "kit_art.h"
#include "kit_reshape.h"
#include "original_track.h"
#include "original_track_trace.h"
#include "studio/fsio.h"
#include "library.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const char *const TRACKS[LIGHT_UI_TRACKS] = { "AL1", "AL2", "AL3", "CL1", "CL2", "CL3", "CY1", "CY2", "CY3", "TR1", "TR2", "TR3", "TR4", "TR5", "TR6", "TR7" };

const char *light_ui_track(int index)
{
    return index >= 0 && index < LIGHT_UI_TRACKS ? TRACKS[index] : NULL;
}

char light_ui_time_letter(int time)
{
    return time >= 0 && time < LIGHT_UI_TIMES ? "ABCN"[time] : '\0';
}

const char *light_ui_time_name(int time)
{
    static const char *const NAMES[LIGHT_UI_TIMES] = { "Dawn", "Day", "Dusk", "Night" };
    return time >= 0 && time < LIGHT_UI_TIMES ? NAMES[time] : "";
}

void app_light_error(App *a, const char *text)
{
    snprintf(a->light.error, sizeof a->light.error, "%s", text);
    snprintf(a->status, sizeof a->status, "%s", text);
}

/* the folder of mask PNGs the photos of an original track show: <its folder>/art-generated/track_masks; "" for a plain light folder */
void app_light_masks(App *a)
{
    char masks[APP_PATH + 32] = "";
    if (a->original_dir[0] != '\0') snprintf(masks, sizeof masks, "%s/art-generated/track_masks", a->original_dir);
    snprintf(a->light.photo.masks, sizeof a->light.photo.masks, "%s", masks);
    snprintf(a->light.compare.masks, sizeof a->light.compare.masks, "%s", masks);
}

void app_light_pools(App *a)
{
    LightUi *ui = &a->light;
    char tri[APP_PATH + 64] = "", look[16] = "", dir[3][APP_PATH + 64] = { "" };
    const char *stem = NULL;
    memset(&ui->pools, 0, sizeof ui->pools);
    if (!ui->open) return;
    if (a->kind == APP_KIND_KIT) {   /* a stage wears its look's lamps; a mountain look is one a stage */
        const char *like = a->kit_info.looks_like;
        if (like[0] != '\0') snprintf(look, sizeof look, strncmp(like, "TR", 2) == 0 ? "%.3s" : "%.2s%d", like, ui->stage + 1);
        snprintf(tri, sizeof tri, "%s/base/%d/road.tri", a->dir, ui->stage + 1);
        snprintf(dir[0], sizeof dir[0], "%s/stage%d/masks", a->dir, ui->stage + 1);
        stem = look;
    } else if (ui->track >= 0 && (stem = light_ui_track(ui->track)) != NULL) {
        snprintf(look, sizeof look, "%s", stem);
        snprintf(tri, sizeof tri, "%s/SIMDATA/MISC/%s.TRI", a->export_src.cd, stem);
        if (a->original_dir[0] != '\0') snprintf(dir[0], sizeof dir[0], "%s/art-generated/track_masks/%s", a->original_dir, stem);
        snprintf(dir[1], sizeof dir[1], "%s/track_masks/%s", a->light_dir, stem);
    } else {
        return;
    }
    if (stem[0] != '\0' && a->export_src.data[0] != '\0') snprintf(dir[2], sizeof dir[2], "%s/track_masks/%s", a->export_src.data, stem);
    const char *const dirs[3] = { dir[0], dir[1], dir[2] };
    light_pools_read(&ui->pools, tri, look, dirs, 3);
}

/* something the photo shows changed: it is due once the settle time passes */
void app_light_changed(App *a)
{
    ++a->light.edit_serial;
    a->light.edit_at = a->light.now;
}

void app_set_light_dir(App *a, const char *dir)
{
    snprintf(a->light_dir, sizeof a->light_dir, "%s", dir != NULL ? dir : "");
}

/* a session just opened takes the engine in use; 0 with `why`, and the session is closed */
static int open_engine(LightUi *ui, LightTrackSession *next, char *why, size_t cap)
{
    if (!ui->engine_read) {
        ui->engine_read = 1;
        ui->engine = car_race_player_light_engine();
        light_engine_pref_set(ui->engine);
    }
    if (ui->engine == 0 || light_track_session_set_engine(next, ui->engine, why, cap)) return 1;
    light_track_session_close(next);
    return 0;
}

/* opens the track's light file of the light folder into `ui`'s session (one file holds the four times; `time` is the one the window shows), the old one closed only when this
 * opens; the node count is the game's TRI's, so `cd` must be known; 1, or 0 with `why` */
static int open_session(LightUi *ui, const char *dir, const char *cd, int track, int time, char *why, size_t cap)
{
    LightTrackSession next;
    unsigned nodes = 0;
    if (light_ui_track(track) == NULL) return snprintf(why, cap, "no such track"), 0;
    if (!light_track_session_check_folder(dir, why, cap)) return 0;   /* the folder's own reason first */
    if (cd == NULL || cd[0] == '\0') return snprintf(why, cap, "the game's files (the CD data) are not known: the track's node count is read from them (start the editor with --cd DIR)"), 0;
    if (!original_track_nodes(cd, light_ui_track(track), &nodes, why, cap)) return 0;
    if (!light_track_session_open(&next, dir, light_ui_track(track), nodes, why, cap) || !open_engine(ui, &next, why, cap)) return 0;
    if (ui->open) light_track_session_close(&ui->session);
    ui->session = next;
    ui->open = 1;
    ui->track = track;
    ui->time = time;
    ui->view = light_photo_view_pref();
    ui->weather = light_drive_weather_pref();
    ui->hud = light_photo_hud_pref();
    return 1;
}

int app_light_in_bundle(const char *path)
{
    if (path == NULL) return 0;
    for (const char *p = strstr(path, ".app"); p != NULL; p = strstr(p + 1, ".app"))
        if (p[4] == '/' || p[4] == '\0') return 1;   /* a folder named *.app, anywhere on the way */
    return 0;
}

int app_light_default_dir(const char *game, char *out, size_t cap)
{
    if (game == NULL || game[0] == '\0' || cap == 0) return 0;
    char base[APP_PATH];
    snprintf(base, sizeof base, "%s", game);
    char *slash = strrchr(base, '/');
    if (slash == NULL) return 0;
    *slash = '\0';   /* the program's folder */
    static const char *const WHERE[2] = { "%s/../Resources/data", "%s/data" };
    for (int i = 0; i < 2; ++i) {
        char dir[APP_PATH + 32], probe[APP_PATH + 48];
        snprintf(dir, sizeof dir, WHERE[i], base);
        snprintf(probe, sizeof probe, "%s/track_light", dir);
        struct stat st;
        if (stat(probe, &st) == 0 && S_ISDIR(st.st_mode) && !app_light_in_bundle(dir)) {   /* never a default inside an app bundle: Save would break its signature */
            snprintf(out, cap, "%s", dir);
            return 1;
        }
    }
    return 0;
}

int app_light_set_folder(App *a, const char *dir)
{
    LightUi *ui = &a->light;
    if (a->kind != APP_KIND_LIGHT || dir == NULL || dir[0] == '\0') return 0;
    if (app_modified(a)) {
        app_light_error(a, "the file has unsaved changes: Save or Revert before another folder");
        return 0;
    }
    const int track = ui->open ? ui->track : 0, time = ui->open ? ui->time : 1;
    char why[APP_MSG];
    why[0] = '\0';
    if (!open_session(ui, dir, a->export_src.cd, track, time, why, sizeof why)) {
        app_light_error(a, why);
        return 0;
    }
    snprintf(a->light_dir, sizeof a->light_dir, "%s", dir);
    ui->error[0] = '\0';
    snprintf(a->status, sizeof a->status, "Track light: %s", a->light_dir);
    app_light_set_node(a, ui->node);
    app_light_pools(a);
    app_light_changed(a);
    return 1;
}

static const char *const NO_FOLDER = "Choose a light folder: none is set (pick a folder that holds track_light/ and is not inside an app)";

int app_light_read(App *next, const App *a, const char *dir, int track)
{
    app_begin(next, a->game, a->user, a->generic[0] != '\0' ? a->generic : NULL);
    next->kind = APP_KIND_LIGHT;
    snprintf(next->light_dir, sizeof next->light_dir, "%s", dir);
    char why[APP_MSG];
    why[0] = '\0';
    if (dir[0] == '\0') {   /* no folder: the window opens to ask for one (Choose...) */
        snprintf(next->light.error, sizeof next->light.error, "%s", NO_FOLDER);
    } else if (!open_session(&next->light, dir, a->export_src.cd, track, 1, why, sizeof why)) {
        snprintf(next->status, sizeof next->status, "%s", why);
        return 0;
    }
    return 1;
}

void app_light_take(App *a, App *next)
{
    char dir[APP_PATH];
    snprintf(dir, sizeof dir, "%s", next->light_dir);
    app_carry_window(next, a);
    snprintf(next->light_dir, sizeof next->light_dir, "%s", dir);
    app_free(a);
    *a = *next;   /* the new state's session belongs to `a` now */
    free(next);
    light_compare_init(&a->light.compare);   /* after the move: its jobs start only now */
    app_light_pools(a);
    snprintf(a->status, sizeof a->status, "Track light: %s", a->light_dir[0] != '\0' ? a->light_dir : "no folder set");
    app_light_changed(a);
}

int app_open_light_on(App *a, int track)
{
    App *next = calloc(1, sizeof *next);
    if (next == NULL) {
        snprintf(a->open_error, sizeof a->open_error, "out of memory");
        return 0;
    }
    if (a->light_dir[0] == '\0') app_light_default_dir(a->game, a->light_dir, sizeof a->light_dir);   /* the game's own light files, when it has them */
    if (!app_light_read(next, a, a->light_dir, track)) {
        snprintf(a->open_error, sizeof a->open_error, "%s", next->status);
        snprintf(a->status, sizeof a->status, "%s", next->status);
        app_free(next);
        free(next);
        return 0;
    }
    app_light_take(a, next);
    return 1;
}

int app_open_light(App *a)
{
    return app_open_light_on(a, 0);
}

int app_light_select(App *a, int track, int time)
{
    LightUi *ui = &a->light;
    ui->error[0] = '\0';
    if (!ui->open || (light_ui_track(track) == NULL && track != ui->track) || light_ui_time_letter(time) == '\0') {
        app_light_error(a, "no such track or time of day");
        return 0;
    }
    if (track == ui->track) {   /* the same track: the file holds every time, nothing is read again */
        ui->time = time;
        app_light_changed(a);
        return 1;
    }
    if (app_modified(a)) {
        app_light_error(a, "the file has unsaved changes: Save or Revert before another track");
        return 0;
    }
    char why[APP_MSG];
    why[0] = '\0';
    if (!open_session(ui, a->light_dir, a->export_src.cd, track, time, why, sizeof why)) {
        app_light_error(a, why);
        return 0;
    }
    app_light_set_node(a, ui->node);   /* the new file's road may be shorter */
    app_light_pools(a);
    app_light_changed(a);
    return 1;
}

void app_light_set_node(App *a, long node)
{
    LightUi *ui = &a->light;
    const int now = (int)light_track_session_clamp_node(&ui->session, node);
    if (now != ui->node) {
        ui->node = now;
        app_light_changed(a);
    }
}

void app_light_set_view(App *a, int view)
{
    LightUi *ui = &a->light;
    const int now = light_photo_view_clamp(view);
    light_photo_view_pref_set(now);
    if (now != ui->view) {
        ui->view = now;
        app_light_changed(a);
    }
}

void app_light_set_hud(App *a, int hud)
{
    LightUi *ui = &a->light;
    light_photo_hud_pref_set(hud);
    if ((hud != 0) != ui->hud) {
        ui->hud = hud != 0;
        app_light_changed(a);
    }
}

static void touched(App *a)
{
    a->light.file_edits++;
    light_track_session_changed(&a->light.session);
    a->light.error[0] = '\0';
    app_light_changed(a);
}

void app_light_touch(App *a)
{
    light_track_session_record(&a->light.session, a->light.gesture);
    touched(a);
}

void app_light_touch_kept(App *a)
{
    light_track_session_seen(&a->light.session);
    touched(a);
}

void app_light_revert(App *a)
{
    light_track_session_revert(&a->light.session);
    a->light.error[0] = '\0';
    app_light_changed(a);
}

int app_light_save(App *a)
{
    char why[APP_MSG];
    why[0] = '\0';
    char where[LIGHT_TRACK_SESSION_PATH];
    light_track_session_path(&a->light.session, where, sizeof where);
    if (app_light_in_bundle(where) || app_light_in_bundle(a->light_dir)) {
        app_light_error(a, "not saved: this light file is inside an app bundle (*.app), and writing there breaks the app's signature: choose another light folder");
        return 0;
    }
    if (!light_track_session_save(&a->light.session, why, sizeof why)) {
        app_light_error(a, why);
        return 0;
    }
    a->light.error[0] = '\0';
    char path[LIGHT_TRACK_SESSION_PATH];
    light_track_session_path(&a->light.session, path, sizeof path);
    snprintf(a->status, sizeof a->status, "saved %s", path);
    library_changed();
    return 1;
}

void app_light_set_compare(App *a, int mode)
{
    LightCompare *c = &a->light.compare;
    if (mode < 0 || mode >= LIGHT_COMPARE_MODES || mode == c->mode) return;
    c->mode = mode;
    c->why[0] = '\0';
}

int app_light_busy(const App *a)
{
    return a->light.photo.state == LIGHT_PHOTO_RUNNING;
}

int app_light_drive_running(const App *a)
{
    return a->light.drive.state == LIGHT_DRIVE_RUNNING;
}

/* the header and the four times with nothing set: the game's own made light, until something is */
static int own_default(const char *path, const char *root, char *why, size_t cap)
{
    struct stat st;
    if (stat(path, &st) == 0) return 1;
    FILE *f = fopen(path, "wb");
    const int ok = f != NULL && fprintf(f, "# tnfs track light 2\n" ORIGINAL_LIGHT_SCALE_MARK "\ntrack %s\n\ntime A\n\ntime B\n\ntime C\n\ntime N\n", root) > 0;
    if (f == NULL || fclose(f) != 0 || !ok) return snprintf(why, cap, "cannot write %s: %s", path, strerror(errno)), 0;
    return 1;
}

/* the node count of a whole track's stage, from the road its build takes; 0 when it cannot be read */
static unsigned kit_nodes(const char *path)
{
    size_t size = 0;
    ExchangeError err = { { 0 } };
    uint8_t *d = fsio_read_file(path, &size, &err);
    Tri tri;
    const unsigned nodes = d != NULL && tri_open(&tri, d, size) == TRI_OK ? tri.node_count : 0;
    free(d);
    return nodes;
}

/* A whole track's stage: its own light.txt beside the stage's tables, made with the game's own light if the stage has none. A failure is kept (own_tried). */
static void kit_open(App *a, int stage, int time, int node)
{
    LightUi *ui = &a->light;
    char why[APP_MSG] = "", file[APP_PATH + 32], road[APP_PATH + 32], root[16];
    ui->stage = stage;
    ui->stages = kit_art_stages(a->dir);
    ui->own_tried = 1;
    snprintf(root, sizeof root, "%.7s%d", a->kit_info.stem, stage + 1);
    snprintf(file, sizeof file, "%s/stage%d/light.txt", a->dir, stage + 1);
    snprintf(road, sizeof road, "%s/base/%d/road.tri", a->dir, stage + 1);
    const unsigned nodes = kit_nodes(road);
    if (nodes == 0) {
        snprintf(why, sizeof why, "cannot read the road of stage %d: %s", stage + 1, road);
        app_light_error(a, why);
        return;
    }
    LightTrackSession next;
    if (!own_default(file, root, why, sizeof why) || !light_track_session_open_file(&next, file, root, nodes, why, sizeof why) || !open_engine(ui, &next, why, sizeof why)) {
        app_light_error(a, why);
        return;
    }
    ui->session = next;
    ui->open = 1;
    ui->own_tried = 0;
    ui->track = -1;   /* none of the CD's */
    ui->time = time;
    ui->error[0] = '\0';
    ui->node = (int)light_track_session_clamp_node(&ui->session, node);
    app_light_pools(a);
}

int app_light_kit_stage(App *a, int stage)
{
    LightUi *ui = &a->light;
    if (a->kind != APP_KIND_KIT || stage == ui->stage || stage < 0 || stage >= ui->stages) return 0;
    if (ui->open && light_track_session_dirty(&ui->session)) return app_light_error(a, "the light has unsaved changes: Save or Revert before another stage"), 0;
    const int time = ui->open ? ui->time : 1, node = ui->node;
    if (ui->open) light_track_session_close(&ui->session);
    ui->open = 0;
    kit_open(a, stage, time, node);
    app_light_changed(a);   /* a running drive goes to the new stage */
    if (a->kit_plan == NULL || a->kit_plan->stage != stage + 1) (void)app_kit_plan_show(a, stage + 1);   /* one stage on show: the Layout's and the Live view's follow (the plan counts from 1) */
    if (a->live.state != LIVE_VIEW_OFF) (void)app_live_start(a);
    return ui->open;
}

void app_light_own_sync(App *a)
{
    LightUi *ui = &a->light;
    if (a->kind == APP_KIND_KIT && a->dir[0] != '\0') {
        /* read once, not every frame; at the stage the plan is on */
        if (!ui->open && ui->own_tried == 0) kit_open(a, a->kit_plan != NULL && a->kit_plan->nodes > 0 ? a->kit_plan->stage - 1 : ui->stage, 1, ui->node);
        return;
    }
    if (a->kind != APP_KIND_TRACK || a->dir[0] == '\0') return;
    app_recompute(a);
    if (!a->road_made) return;
    const unsigned nodes = (unsigned)a->node_count;
    if (ui->open && (ui->session.nodes == nodes || light_track_session_dirty(&ui->session))) return;
    if (!ui->open && ui->own_tried == nodes + 1) return;
    const int time = ui->open ? ui->time : 1, node = ui->node;
    char why[APP_MSG] = "", folder[APP_PATH + 32], sub[APP_PATH + 64], path[APP_PATH + 96], root[16];
    snprintf(root, sizeof root, "%.7s1", a->project.stem);   /* the piece's one stage (track_piece_paths) */
    snprintf(folder, sizeof folder, "%s/light", a->dir);
    snprintf(sub, sizeof sub, "%s/track_light", folder);
    snprintf(path, sizeof path, "%s/%s.txt", sub, root);
    LightTrackSession next;
    int ok = (mkdir(folder, 0777) == 0 || errno == EEXIST) && (mkdir(sub, 0777) == 0 || errno == EEXIST);
    if (!ok) snprintf(why, sizeof why, "cannot make %s: %s", sub, strerror(errno));
    ok = ok && own_default(path, root, why, sizeof why) && light_track_session_open(&next, folder, root, nodes, why, sizeof why) && open_engine(ui, &next, why, sizeof why);
    if (ui->open) light_track_session_close(&ui->session);
    ui->open = 0;
    ui->own_tried = nodes + 1;
    if (!ok) {
        app_light_error(a, why);
        return;
    }
    ui->session = next;
    ui->open = 1;
    ui->own_tried = 0;
    ui->track = -1;   /* none of the CD's */
    ui->time = time;
    ui->error[0] = '\0';
    ui->node = (int)light_track_session_clamp_node(&ui->session, node);
}

void app_light_free(App *a)
{
    light_drive_free(&a->light.drive);
    if (a->ab.light) app_ab_close(a);
    light_photo_free(&a->light.photo);
    light_photo_free(&a->light.ab);
    light_compare_free(&a->light.compare);
    if (a->light.open) light_track_session_close(&a->light.session);
    memset(&a->light, 0, sizeof a->light);
}

// ---- Copy to... ---------------------------------------------------------------------------------------------------------------------------------------------------------------

// the words for what the plan did at each time (the (?) beside the status) and the short note
static void copy_words(App *a, const LightTrackCopyPlan *plan, const LightTrackCopyResult *r, int replace)
{
    LightUi *ui = &a->light;
    char *d = ui->copy_detail;
    size_t used = 0;
    char done[40] = "", same[48] = "", kept[48] = "", replaced[48] = "";
    d[0] = '\0';
    for (int t = 0; t < LT_TIMES; t++) {
        const LightTrackCopyTime *to = &plan->to[t];
        const char *name = light_ui_time_name(t);
        char one[88] = "";
        if (to->action == LT_COPY_ADD) snprintf(one, sizeof one, "%s: added%s", name, to->overlaps > 0 ? " (overlaps a line: the file's order matters)" : "");
        else if (to->action == LT_COPY_SAME) snprintf(one, sizeof one, "%s: already has it", name);
        else if (to->action == LT_COPY_CLASH) snprintf(one, sizeof one, "%s: %s", name, replace ? "replaced" : "kept its own value");
        if (one[0] != '\0') used += (size_t)snprintf(d + used, sizeof ui->copy_detail - used, "%s%s", used > 0 ? "\n" : "", one);
        if (used >= sizeof ui->copy_detail) used = sizeof ui->copy_detail - 1;
        if (to->action == LT_COPY_ADD) snprintf(done + strlen(done), sizeof done - strlen(done), "%s%s", done[0] ? ", " : "", name);
        else if (to->action == LT_COPY_SAME) snprintf(same + strlen(same), sizeof same - strlen(same), "%s%s", same[0] ? ", " : "", name);
        else if (to->action == LT_COPY_CLASH && replace) snprintf(replaced + strlen(replaced), sizeof replaced - strlen(replaced), "%s%s", replaced[0] ? ", " : "", name);
        else if (to->action == LT_COPY_CLASH) snprintf(kept + strlen(kept), sizeof kept - strlen(kept), "%s%s", kept[0] ? ", " : "", name);
    }
    char *n = ui->copy_note;
    n[0] = '\0';
    if (done[0]) snprintf(n + strlen(n), sizeof ui->copy_note - strlen(n), "Copied to %s", done);
    if (replaced[0]) snprintf(n + strlen(n), sizeof ui->copy_note - strlen(n), "%sReplaced at %s", n[0] ? " \xc2\xb7 " : "", replaced);
    if (same[0]) snprintf(n + strlen(n), sizeof ui->copy_note - strlen(n), "%s%s already has it", n[0] ? " \xc2\xb7 " : "", same);
    if (kept[0]) snprintf(n + strlen(n), sizeof ui->copy_note - strlen(n), "%s%s kept its own", n[0] ? " \xc2\xb7 " : "", kept);
    if (n[0] == '\0') snprintf(n, sizeof ui->copy_note, "Nothing to copy");
    (void)r;
}

static int copy_do(App *a, const LightTrackCopyPlan *plan, int replace)
{
    LightUi *ui = &a->light;
    LightTrack *f = &ui->session.file;
    char why[LT_WHY];
    LightTrackCopyResult r;
    unsigned key[3] = { 0, 0, 0 };
    unsigned times = 0;
    for (int t = 0; t < LT_TIMES; t++)
        if (plan->to[t].action != LT_COPY_NONE) times |= 1u << t;
    light_track_copy_key(f, plan->kind, plan->from_time, plan->index, key);
    if (!light_track_copy_apply(f, plan, replace, &r, why, sizeof why)) return app_light_error(a, why), 0;
    ui->error[0] = '\0';
    copy_words(a, plan, &r, replace);
    if (r.added + r.replaced > 0 || ((plan->kind == LT_PAINT || plan->kind == LT_COPY_RETOUCHES) && r.skipped > 0)) app_light_touch(a);   /* a skipped moment of paint still takes the nodes it did not have */
    ui->copy_mark_kind = plan->kind, ui->copy_mark_times = times, memcpy(ui->copy_mark_key, key, sizeof key), ui->copy_mark_edits = ui->file_edits;
    return 1;
}

int app_light_undo(App *a)
{
    LightUi *ui = &a->light;
    char why[LT_WHY];
    if (!ui->open || !ui->session.has_file || !light_undo_pop(&ui->session.undo, &ui->session.file, why, sizeof why)) return 0;
    app_light_touch_kept(a);
    return 1;
}

int app_light_redo(App *a)
{
    LightUi *ui = &a->light;
    char why[LT_WHY];
    if (!ui->open || !ui->session.has_file || !light_undo_redo(&ui->session.undo, &ui->session.file, why, sizeof why)) return 0;
    app_light_touch_kept(a);
    return 1;
}

int app_light_copy(App *a, int kind, int index, unsigned times, int mode)
{
    LightUi *ui = &a->light;
    LightTrackCopyPlan plan;
    char why[LT_WHY];
    if (!app_light_here(a) || !ui->session.has_file) return app_light_error(a, "there is no light file open"), 0;
    if (!light_track_copy_plan(&ui->session.file, kind, ui->time, index, times, &plan, why, sizeof why)) return app_light_error(a, why), 0;
    int clash = 0;
    for (int t = 0; t < LT_TIMES; t++) clash += plan.to[t].action == LT_COPY_CLASH;
    if (clash > 0 && mode == 0) return ui->copy_plan = plan, ui->copy_pending = 1, 1;
    return copy_do(a, &plan, mode == 1);
}

int app_light_copy_answer(App *a, int answer)
{
    LightUi *ui = &a->light;
    if (!ui->copy_pending) return 0;
    ui->copy_pending = 0;
    if (answer == 3) return 1;
    return copy_do(a, &ui->copy_plan, answer == 1);
}
