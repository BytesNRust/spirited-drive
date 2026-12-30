/* Test drive of the open track (app.h): the checks the Drive window's button makes, then the build and the game's run (car_race_start_drive). Its own file:
 * app.c is the session's. */
#include "app.h"
#include "app_car.h"
#include "studio_log.h"

#include "format2.h"

#include "build.h"
#include "kit_plan.h"
#include "kit_reshape.h"
#include "library.h"
#include "light_drive.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* the road as the game will take it for a test drive: 0 with the status saying why (the first red problem, as the Problems window says it) */
static int road_drivable(App *a)
{
    char text[APP_MSG];
    if (!a->road_made) return snprintf(a->status, sizeof a->status, "drive: %s", a->road_text), 0;
    for (int i = 0; i < a->problem_count; ++i)
        if (a->problems[i].red) {
            track_trace_problem_text(&a->problems[i], text, sizeof text);
            return snprintf(a->status, sizeof a->status, "drive: fix the red problems first: %s", text), 0;
        }
    if (a->stage_short) return snprintf(a->status, sizeof a->status, "drive: %s", a->stage_text), 0;
    return 1;
}

static void test_drive_again(App *a) { (void)app_test_drive(a); }   // the track is built in a thread first
static void drive_here_again(App *a) { (void)app_track_drive_here(a); }

/* what every drive of the open track asks before the build */
static int drive_checks(App *a)
{
    const int whole = a->kind == APP_KIND_KIT;
    if (a->kind != APP_KIND_TRACK && !whole) return snprintf(a->status, sizeof a->status, "drive: open a track first"), 0;
    if (car_race_busy(&a->race)) return snprintf(a->status, sizeof a->status, "drive: the game is running already"), 0;
    if (install_job_busy(&a->install)) return snprintf(a->status, sizeof a->status, "drive: an install is running: wait for it to end"), 0;
    if (!whole) {
        app_recompute(a);   /* the road as it is now, not as the last frame had it */
        if (!road_drivable(a)) return 0;
    }
    if (!app_check_game(a)) return a->settings_dialog = 1, 0;   /* the first Drive is when Studio asks where the game is: Settings, with why in the status */
    if (car_race_menu_car(a->drive_pick) == NULL) return snprintf(a->status, sizeof a->status, "drive: pick a car"), 0;
    const char *const id = whole ? a->kit_info.id : a->project.id;
    if (!car_race_piece_id_ok(id)) return snprintf(a->status, sizeof a->status, "drive: the id %s has more than letters, digits, - and _", id), 0;
    if (a->export_src.cd[0] == '\0') return snprintf(a->status, sizeof a->status, "drive: the game's files were not found (start the editor with --cd DIR)"), 0;
    return 1;
}

int app_test_drive(App *a)
{
    char why[APP_MSG];
    if (!drive_checks(a)) return 0;
    const int whole = a->kind == APP_KIND_KIT;
    const char *const id = whole ? a->kit_info.id : a->project.id;
    const int b = app_build_async(a, test_drive_again);
    if (b != APP_BUILT) return b == APP_BUILD_STARTED;
    if (!car_race_start_drive(&a->race, a->game, a->export_src.cd, a->zip, id, car_race_menu_car(a->drive_pick), &a->race_look, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "drive: %s", why);
        return 0;
    }
    snprintf(a->status, sizeof a->status, "drive: installing %s, then the game runs on it: close its window or Stop to end it", id);
    return 1;
}

int app_track_drive_here(App *a)
{
    char why[APP_MSG];
    if (a->kind != APP_KIND_TRACK) return snprintf(a->status, sizeof a->status, "drive: open a track first"), 0;
    if (!drive_checks(a)) return 0;
    const int b = app_build_async(a, drive_here_again);
    if (b != APP_BUILT) return b == APP_BUILD_STARTED;
    app_sync_selection(a);
    if (a->node < 0) return snprintf(a->status, sizeof a->status, "drive: select a point of the road first"), 0;
    DrivePieces p = { 0 };
    p.track_zip = a->zip, p.track_id = a->project.id, p.car = car_race_menu_car(a->drive_pick);
    p.from_stage = 1, p.from_node = light_drive_kit_node(a->trace.closed, (unsigned)a->node_count, (unsigned)a->node, (unsigned)atoi(a->project.run_off));
    a->drive_state_dir[0] = '\0';   /* a part of the road: no test of the build */
    snprintf(a->drive_run_dir, sizeof a->drive_run_dir, "%s", a->dir);
    if (!car_race_start_pieces(&a->race, a->game, a->export_src.cd, &p, &a->race_look, why, sizeof why)) return snprintf(a->status, sizeof a->status, "drive: %s", why), 0;
    snprintf(a->status, sizeof a->status, "drive: from node %u: installing, then the game runs: close its window or Stop to end it", p.from_node);
    return 1;
}

/* the folder of the open project, the one studio/drive.ini and state.ini live in: "" with nothing open */
static const char *project_dir(const App *a)
{
    if (a->kind == APP_KIND_TRACK || a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT) return a->dir;
    if (a->kind == APP_KIND_CAR && app_car_is_kit(a)) return a->car.root;
    return "";
}

/* the zip of a project's last build: the .zip in <dir>/build that is not one to share (format2.h); `id` gets its name without the extension. 0 when there is none (it was not built) */
static int last_zip(const char *dir, char *zip, size_t zip_cap, char *id, size_t id_cap)
{
    char build[APP_PATH];
    if (snprintf(build, sizeof build, "%s/build", dir) >= (int)sizeof build) return 0;
    DIR *d = opendir(build);
    if (d == NULL) return 0;
    int found = 0;
    for (struct dirent *e; !found && (e = readdir(d)) != NULL;) {
        const size_t n = strlen(e->d_name);
        if (n < 5 || strcmp(e->d_name + n - 4, ".zip") != 0 || n - 4 >= id_cap || format2_is_shared(build, e->d_name)) continue;
        if (snprintf(zip, zip_cap, "%s/%s", build, e->d_name) >= (int)zip_cap) continue;
        memcpy(id, e->d_name, n - 4), id[n - 4] = '\0';
        found = 1;
    }
    closedir(d);
    return found;
}

/* the folder of the own piece `name` of `kind` (WORKSPACE_KIND_*): the open project's own for its side, else the workspace's; 0 when there is none */
static int own_dir(const App *a, int kind, const char *name, char *dir, size_t cap)
{
    const char *const open = project_dir(a);
    if (open[0] != '\0' && (kind == WORKSPACE_KIND_CAR) == (a->kind == APP_KIND_CAR)) return snprintf(dir, cap, "%s", open) < (int)cap;
    return a->workspace[0] != '\0' && workspace_path(a->workspace, kind, name, dir, cap);
}

/* the hash of the zips of the own pieces of the choice (the track's, then the car's): 0 when a piece has none; `none` is 1 when the choice has no own piece */
static int choice_hash(const App *a, uint32_t *hash)
{
    char dir[APP_PATH], zip[APP_PATH], id[64];
    uint32_t h = 2166136261u, one;
    int own = 0;
    for (int kind = 0; kind < 2; ++kind) {
        const int is_own = (kind == WORKSPACE_KIND_TRACK ? a->drive.track_own : a->drive.car_own) == DRIVE_WORKSPACE;
        const char *name = kind == WORKSPACE_KIND_TRACK ? a->drive.track : a->drive.car;
        if (!is_own) continue;
        if (!own_dir(a, kind, name, dir, sizeof dir) || !last_zip(dir, zip, sizeof zip, id, sizeof id) || !drive_file_hash(zip, &one)) return 0;
        h = (h ^ one) * 16777619u, ++own;
    }
    *hash = h;
    return own > 0;
}

/* the installed tracks and cars of the player's folder (only read) */
static void scan_installed(App *a)
{
    a->drive_track_n = race_mods_scan_type(a->user, MOD_TYPE_TRACK, a->drive_tracks, RACE_MOD_TRACKS);
    a->drive_car_n = race_mods_scan_type(a->user, MOD_TYPE_CAR, a->drive_cars, RACE_MOD_TRACKS);
}

static const RaceModTrack *installed(const RaceModTrack *list, int n, const char *id)
{
    for (int i = 0; i < n; ++i)
        if (strcmp(list[i].id, id) == 0) return &list[i];
    return NULL;
}

/* The open project is what is being worked on, so it is its side of the choice: the car editor picks only the track, a track editor only the car. Its name is the folder's,
 * whether the workspace holds it or not (own_dir finds it). The other side keeps what was chosen; with nothing kept, the game's first piece. */
static void fix_subject(App *a)
{
    const char *dir = project_dir(a);
    if (dir[0] == '\0') return;
    char name[APP_PATH], real[APP_PATH];
    drive_folder_name(dir, name, sizeof name);
    if ((strcmp(name, ".") == 0 || strcmp(name, "..") == 0) && realpath(dir, real) != NULL) drive_folder_name(real, name, sizeof name);
    if (a->kind == APP_KIND_CAR) {
        snprintf(a->drive.car, sizeof a->drive.car, "%s", name), a->drive.car_own = DRIVE_WORKSPACE;
        if (a->drive.track[0] == '\0') snprintf(a->drive.track, sizeof a->drive.track, "%s", car_race_track(0)->stem), a->drive.track_own = DRIVE_GAME;
    } else {
        snprintf(a->drive.track, sizeof a->drive.track, "%s", name), a->drive.track_own = DRIVE_WORKSPACE;
        if (a->drive.car[0] == '\0') snprintf(a->drive.car, sizeof a->drive.car, "0"), a->drive.car_own = DRIVE_GAME;
    }
}

int app_drive_open(App *a)
{
    if (a->kind != APP_KIND_TRACK && a->kind != APP_KIND_KIT && a->kind != APP_KIND_IMPORT && !(a->kind == APP_KIND_CAR && app_car_is_kit(a))) return snprintf(a->status, sizeof a->status, "drive: open a track or a car of the workspace first"), 0;
    if (a->kind == APP_KIND_CAR && app_car_is_original(a)) {   /* one of the game's own cars has no zip of its own: its Drive is the docked panel's, with the tweak */
        a->race_front = 1;   /* the window brings it forward and starts the run */
        return 1;
    }
    drive_choice_default(&a->drive);
    drive_choice_load(project_dir(a), &a->drive);   /* nothing kept: the default stays */
    a->drive_dialog = 1;
    scan_installed(a);
    app_drive_refresh(a);
    return 1;
}

static void drive_again(App *a);

/* the zip and the id of the workspace project `name` of `kind` (WORKSPACE_KIND_*): the open one is built now when it is a track, a car (or another project) goes by its last build */
static int own_zip(App *a, int kind, const char *name, char *zip, size_t zip_cap, char *id, size_t id_cap)
{
    char dir[APP_PATH];
    if (!own_dir(a, kind, name, dir, sizeof dir)) return snprintf(a->status, sizeof a->status, "drive: no workspace holds %s", name), 0;
    if (kind == WORKSPACE_KIND_TRACK && a->kind == APP_KIND_TRACK && strcmp(dir, a->dir) == 0) {   /* the open track: as it is now */
        app_recompute(a);
        if (!road_drivable(a)) return 0;
        const int b = app_build_async(a, drive_again);
        if (b != APP_BUILT) return b == APP_BUILD_STARTED ? -1 : 0;   /* -1: then the drive */
        snprintf(zip, zip_cap, "%s", a->zip), snprintf(id, id_cap, "%s", a->project.id);
        return car_race_piece_id_ok(id) ? 1 : (snprintf(a->status, sizeof a->status, "drive: the id %s has more than letters, digits, - and _", id), 0);
    }
    if (kind == WORKSPACE_KIND_TRACK && (a->kind == APP_KIND_KIT || a->kind == APP_KIND_IMPORT) && strcmp(dir, a->dir) == 0) {   /* the open whole track: built as its files are now */
        const int b = app_build_async(a, drive_again);
        if (b != APP_BUILT) return b == APP_BUILD_STARTED ? -1 : 0;   /* -1: then the drive */
        snprintf(zip, zip_cap, "%s", a->zip), snprintf(id, id_cap, "%s", a->kit_info.id);
        return 1;
    }
    if (!last_zip(dir, zip, zip_cap, id, id_cap)) return snprintf(a->status, sizeof a->status, "drive: %s has no zip yet: open it and make one (Deliver > Zip)", name), 0;
    return 1;
}

/* the choice's pieces installed and driven. from_stage > 0 (Drive from here): the track is the open whole track, on that stage from node `from_node` of its built road; the
 * choice is not kept and the run is no test of the build (Tested) */
static int pieces_start(App *a, int from_stage, unsigned from_node)
{
    char why[APP_MSG], track_zip[APP_PATH], track_id[64], car_zip[APP_PATH], car_id[64];
    DrivePieces p = { 0 };
    const char *dir = project_dir(a);
    if (dir[0] == '\0') return snprintf(a->status, sizeof a->status, "drive: open a track or a car of the workspace first"), 0;
    if (car_race_busy(&a->race)) return snprintf(a->status, sizeof a->status, "drive: the game is running already"), 0;
    if (install_job_busy(&a->install) || app_install_busy(a)) return snprintf(a->status, sizeof a->status, "drive: an install is running: wait for it to end"), 0;
    if (from_stage <= 0 && a->drive.track[0] == '\0') return snprintf(a->status, sizeof a->status, "drive: pick a track"), 0;
    if (a->drive.car[0] == '\0') return snprintf(a->status, sizeof a->status, "drive: pick a car"), 0;
    if (!app_check_game(a)) return a->settings_dialog = 1, 0;   /* the first Drive is when Studio asks where the game is: Settings, with why in the status */
    if (a->export_src.cd[0] == '\0') return snprintf(a->status, sizeof a->status, "drive: the game's files were not found (start the editor with --cd DIR)"), 0;
    scan_installed(a);
    a->drive_from_stage = from_stage, a->drive_from_node = from_node;   /* kept for drive_again */
    if (from_stage > 0) {
        const int b = app_build_async(a, drive_again);
        if (b != APP_BUILT) return b == APP_BUILD_STARTED;
        snprintf(track_zip, sizeof track_zip, "%s", a->zip), snprintf(track_id, sizeof track_id, "%s", a->kit_info.id);
        p.track_zip = track_zip, p.track_id = track_id, p.from_stage = from_stage, p.from_node = from_node;
    } else if (a->drive.track_own == DRIVE_WORKSPACE) {
        const int got = own_zip(a, WORKSPACE_KIND_TRACK, a->drive.track, track_zip, sizeof track_zip, track_id, sizeof track_id);
        if (got != 1) return got < 0;
        p.track_zip = track_zip, p.track_id = track_id;
    } else if (a->drive.track_own == DRIVE_INSTALLED) {
        const RaceModTrack *const m = installed(a->drive_tracks, a->drive_track_n, a->drive.track);
        if (m == NULL) return snprintf(a->status, sizeof a->status, "drive: %s is not installed any more", a->drive.track), 0;
        p.track_id = m->id, p.track_dir = m->dir;
    } else p.track_stem = a->drive.track;
    if (a->drive.car_own == DRIVE_WORKSPACE) {
        if (!own_zip(a, WORKSPACE_KIND_CAR, a->drive.car, car_zip, sizeof car_zip, car_id, sizeof car_id)) return 0;
        p.car_zip = car_zip, p.car_id = car_id;
    } else if (a->drive.car_own == DRIVE_INSTALLED) {
        const RaceModTrack *const m = installed(a->drive_cars, a->drive_car_n, a->drive.car);
        if (m == NULL) return snprintf(a->status, sizeof a->status, "drive: %s is not installed any more", a->drive.car), 0;
        p.car_id = m->id, p.car_dir = m->dir;
    } else if ((p.car = car_race_menu_car(atoi(a->drive.car))) == NULL) return snprintf(a->status, sizeof a->status, "drive: pick a car"), 0;
    if (from_stage <= 0 && a->drive.track_own != DRIVE_WORKSPACE && a->drive.car_own != DRIVE_WORKSPACE) return snprintf(a->status, sizeof a->status, "drive: pick a track or a car of the workspace: the game's own and installed ones are a Test race"), 0;
    p.night = a->drive.night, p.race = from_stage > 0 ? 0 : a->drive.race;
    if (from_stage <= 0) drive_choice_save(dir, &a->drive);
    if (!car_race_start_pieces(&a->race, a->game, a->export_src.cd, &p, &a->race_look, why, sizeof why)) return snprintf(a->status, sizeof a->status, "drive: %s", why), 0;
    /* the project the run was started from is Tested when it ends well: the hash of its own zips (the track's and the car's) */
    a->drive_state_dir[0] = '\0';
    snprintf(a->drive_run_dir, sizeof a->drive_run_dir, "%s", dir);
    if (from_stage <= 0 && choice_hash(a, &a->drive_hash)) snprintf(a->drive_state_dir, sizeof a->drive_state_dir, "%s", dir);
    snprintf(a->status, sizeof a->status, "drive: installing, then the game runs: close its window or Stop to end it");
    return 1;
}

static void drive_again(App *a) { (void)pieces_start(a, a->drive_from_stage, a->drive_from_node); }

int app_drive_start(App *a)
{
    studio_log_action("drive", a->dir);
    return studio_log_result("drive", pieces_start(a, 0, 0), a->status);
}

int app_kit_drive_here(App *a)
{
    const KitPlan *const plan = a->kit_plan;
    if (a->kind != APP_KIND_KIT || plan == NULL || plan->nodes == 0) return snprintf(a->status, sizeof a->status, "drive: pick a stretch of the road first"), 0;
    KitNumbering *const list = calloc(1, sizeof *list);
    if (list == NULL) return snprintf(a->status, sizeof a->status, "drive: out of memory"), 0;
    kit_numbering(a->dir, plan->stage, list);   /* the built road numbers its nodes anew after a cut or a repeat */
    unsigned built = 0;
    const unsigned node = kit_reshape_built_node(list, (unsigned)(a->kit_from < 0 ? 0 : a->kit_from), (unsigned)plan->nodes, &built);
    free(list);
    drive_choice_default(&a->drive);
    drive_choice_load(a->dir, &a->drive);   /* the Drive dialog's car and time of day */
    if (a->drive.car[0] == '\0') snprintf(a->drive.car, sizeof a->drive.car, "0"), a->drive.car_own = 0;   /* none kept: the game's first car, as the dialog starts */
    const unsigned at = light_drive_kit_node(app_kit_circuit(a), built, node, (unsigned)atoi(a->kit_info.run_off));
    studio_log_action("drive from here", a->dir);
    if (!studio_log_result("drive from here", pieces_start(a, plan->stage, at), a->status)) return 0;
    snprintf(a->status, sizeof a->status, "drive: from node %u of stage %d: installing, then the game runs: close its window or Stop to end it", at, plan->stage);
    return 1;
}

void app_drive_finished(App *a)
{
    studio_log_message(a->race.ok ? "the drive ended" : "the drive ended with a failure");
    if (a->drive_state_dir[0] == '\0') return;
    const RaceJob *j = &a->race;   /* it ended well, and the game took each own piece (its log says so): a run Stopped before that is no test of the build */
    const int took = (a->drive.track_own != DRIVE_WORKSPACE || j->piece_track > 0) && (a->drive.car_own != DRIVE_WORKSPACE || j->car_piece_n > 0);
    if (j->ok && took) drive_tested_set(a->drive_state_dir, a->drive_hash);
    else drive_tested_clear(a->drive_state_dir);
    library_changed();
    a->drive_state_dir[0] = '\0';
    app_drive_refresh(a);
}

void app_drive_refresh(App *a)
{
    fix_subject(a);   /* whatever picked (the dialog opening, a combo, a script step), the open project stays on its side */
    const char *dir = project_dir(a);
    uint32_t hash;
    a->drive_tested = dir[0] != '\0' && choice_hash(a, &hash) && drive_tested_is(dir, hash);
}

int app_drive_tested(const App *a)
{
    return a->drive_tested;
}

int app_drive_run_here(const App *a)
{
    const char *dir = project_dir(a);
    return dir[0] != '\0' && strcmp(a->drive_run_dir, dir) == 0;
}
