/* Edit tweak, step 1, at the App level (app.h's app_tweak_*): the tweak folder of the open original car or track in <workspace>/tweaks/<id>/, and Apply to the game repo. No window yet: the steps
 * tweak-make and tweak-apply drive it. */
#include "app.h"
#include "car_export_kit.h"
#include "car_race.h"
#include "tweak.h"
#include "library.h"


#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>

static int car_target(const App *a, char *dir, size_t cap, char *why, size_t why_cap)
{
    const ExportCar *car = a->kind == APP_KIND_CAR ? car_race_original_of(&a->car) : NULL;
    char id[64];
    if (car == NULL) return snprintf(why, why_cap, "only one of the game's own cars has a tweak"), 0;
    if (a->workspace[0] == '\0') return snprintf(why, why_cap, "choose a workspace first"), 0;
    tweak_id(car->folder, id, sizeof id);
    snprintf(dir, cap, "%s/tweaks/%s", a->workspace, id);
    return 1;
}

int app_tweak_make(App *a)
{
    char dir[APP_PATH], why[APP_MSG] = "", masks[APP_PATH] = "", dash[APP_PATH] = "", psd[APP_PATH] = "";
    if (a->kind == APP_KIND_CAR) {
        const ExportCar *car = car_race_original_of(&a->car);
        if (!car_target(a, dir, sizeof dir, why, sizeof why)) return snprintf(a->status, sizeof a->status, "tweak: %s", why), 0;
        if (a->car.has_masks_dir) car_project_masks_dir(&a->car, masks, sizeof masks);
        car_project_dash_dir(&a->car, dash, sizeof dash);
        car_project_edit_dir(&a->car, psd, sizeof psd);
        const int colours = car->kind == EXPORT_DRIVABLE && !a->car.masks_only;
        if (!app_workspace_ready(a, why, sizeof why) || !tweak_make_car(dir, car, masks, dash, psd, a->edit.now.paints, colours ? a->edit.now.paint_count : 0, a->car.masks_only ? "" : a->edit.now.value[CE_PIPES], a->car.masks_only ? "" : a->edit.now.value[CE_POPUP], why, sizeof why))
            return snprintf(a->status, sizeof a->status, "tweak: %s", why), 0;
        return snprintf(a->status, sizeof a->status, "tweak: %s", dir), 1;
    }
    char stem[16], light[APP_PATH + 64], gen[APP_PATH + 64];
    if (a->original_dir[0] == '\0' || !original_track_stem_of(a->original_dir, stem, sizeof stem)) return snprintf(a->status, sizeof a->status, "tweak: open one of the game's own cars or tracks first"), 0;
    if (a->workspace[0] == '\0') return snprintf(a->status, sizeof a->status, "tweak: choose a workspace first"), 0;
    char id[64];
    tweak_id(stem, id, sizeof id);
    snprintf(dir, sizeof dir, "%s/tweaks/%s", a->workspace, id);
    snprintf(light, sizeof light, "%s/light/track_light/%s.txt", a->original_dir, stem);
    snprintf(gen, sizeof gen, "%s/art-generated/track_masks", a->original_dir);
    snprintf(psd, sizeof psd, "%s/art-source/masks", a->original_dir);
    if (!app_workspace_ready(a, why, sizeof why) || !tweak_make_track(dir, stem, light, gen, psd, why, sizeof why)) return snprintf(a->status, sizeof a->status, "tweak: %s", why), 0;
    return snprintf(a->status, sizeof a->status, "tweak: %s", dir), 1;
}

/* ", N removed" for the status line, nothing when no file was taken away */
static const char *removed_text(int n, char *buf, size_t cap)
{
    if (n > 0) snprintf(buf, cap, ", %d removed", n);
    else buf[0] = '\0';
    return buf;
}

int app_tweak_apply(App *a, const char *id)
{
    char rm[32];
    TweakApplied done;
    char why[APP_MSG] = "", dir[APP_PATH];
    if (a->workspace[0] == '\0') return snprintf(a->status, sizeof a->status, "apply to game repo: choose a workspace first"), 0;
    snprintf(dir, sizeof dir, "%s/tweaks/%s", a->workspace, id);
    if (app_repo_data(a)[0] == '\0') return snprintf(a->status, sizeof a->status, "apply to game repo: the game repo's data/ is not set (File > Settings...)"), 0;
    if (!tweak_apply(dir, app_repo_data(a), &done, why, sizeof why)) return snprintf(a->status, sizeof a->status, "apply to game repo: %s", why), 0;
    return snprintf(a->status, sizeof a->status, "applied to the game repo: %d car mask%s, %d dash file%s, %d light file%s, %d track mask%s%s, colors %s%s%s",
        done.masks, done.masks == 1 ? "" : "s", done.dash, done.dash == 1 ? "" : "s", done.light, done.light == 1 ? "" : "s", done.track_masks, done.track_masks == 1 ? "" : "s", removed_text(done.removed, rm, sizeof rm), done.colors ? "written" : "unchanged", done.pipes ? ", exhaust pipes written" : "", done.popup ? ", pop-up headlights written" : ""), 1;
}

/* ---- step 2: the list, Open, and the Tweak panel's calls ---- */

static int exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

const char *app_tweak_base(const App *a)
{
    if (app_repo_data(a)[0] != '\0') return app_repo_data(a);
    return a->data_dir[0] != '\0' ? a->data_dir : a->export_src.data;
}

static void row_fill(App *a, TweakRow *r, const char *id, const char *project)
{
    char dir[APP_PATH], mod[APP_PATH + 16];
    snprintf(r->id, sizeof r->id, "%s", id);
    snprintf(dir, sizeof dir, "%s/tweaks/%s", a->workspace, id);
    snprintf(mod, sizeof mod, "%s/mod.ini", dir);
    r->has = a->workspace[0] != '\0' && exists(mod);
    r->old = !r->has && a->workspace[0] != '\0' && project != NULL && exists(project);
    if (r->has) {
        char why[APP_MSG] = "";
        static TweakStatus scratch;   /* the panel's own status (a->tweak_st) is made when a tweak opens */
        if (tweak_status(dir, app_tweak_base(a), &scratch, why, sizeof why)) snprintf(r->summary, sizeof r->summary, "%s", scratch.summary);
        else snprintf(r->summary, sizeof r->summary, "%s", why);
    } else if (r->old) {
        snprintf(r->summary, sizeof r->summary, "from the old workspace");
    }
}

void app_tweak_list_refresh(App *a)
{
    a->tweak_rows = 0;
    for (int i = 0; i < EXPORT_CARS; ++i) {
        const ExportCar *car = car_export_car(i);
        TweakRow *r = &a->tweak_row[a->tweak_rows++];
        char id[64], kit[96], project[APP_PATH];
        memset(r, 0, sizeof *r);
        snprintf(r->name, sizeof r->name, "%s", car->label);
        snprintf(r->kind, sizeof r->kind, "%s", car->kind == EXPORT_DRIVABLE ? "drivable" : car->kind == EXPORT_TRAFFIC ? "traffic" : "police");
        r->usable = car_export_available(&a->export_src, i, r->why, sizeof r->why);
        tweak_id(car->folder, id, sizeof id);
        car_export_kit_folder(i, kit, sizeof kit);
        if (!workspace_path(a->workspace, WORKSPACE_KIND_CAR, kit, project, sizeof project)) project[0] = '\0';
        row_fill(a, r, id, project);
    }
    for (int i = 0; i < OT_STEMS; ++i) {
        const char *stem = original_track_stem(i);
        TweakRow *r = &a->tweak_row[a->tweak_rows++];
        char id[64], project[APP_PATH];
        memset(r, 0, sizeof *r);
        snprintf(r->name, sizeof r->name, "%s", stem);
        snprintf(r->kind, sizeof r->kind, "track");
        r->usable = a->data_dir_ok;
        if (!r->usable) snprintf(r->why, sizeof r->why, "the game's data/ is not found: %s", a->data_dir[0] != '\0' ? a->data_dir : "(none)");
        tweak_id(stem, id, sizeof id);
        if (!original_track_dir(a->workspace, stem, project, sizeof project) || !original_track_present(project)) project[0] = '\0';
        row_fill(a, r, id, project[0] != '\0' ? project : NULL);
    }
    if (a->tweak_pick >= a->tweak_rows) a->tweak_pick = -1;
}

int app_tweak_active(const App *a)
{
    if (a->kind == APP_KIND_CAR) return car_race_original_of(&a->car) != NULL;
    return a->kind == APP_KIND_LIGHT && a->original_dir[0] != '\0';
}

/* the open tweak's folder name; 0 when what is open has none */
static int open_id(const App *a, char *id, size_t cap)
{
    if (a->kind == APP_KIND_CAR && car_race_original_of(&a->car) != NULL) return tweak_id(car_race_original_of(&a->car)->folder, id, cap), 1;
    char stem[16];
    if (a->kind == APP_KIND_LIGHT && a->original_dir[0] != '\0' && original_track_stem_of(a->original_dir, stem, sizeof stem)) return tweak_id(stem, id, cap), 1;
    return 0;
}

static int photo_zip_of(void *a, int pack, char *zip, size_t cap)
{
    return app_tweak_photo_zip((App *)a, pack, zip, cap);
}

int app_tweak_refresh(App *a)
{
    char id[64], dir[APP_PATH];
    a->tweak_st_ok = 0;
    a->tweak_why[0] = '\0';
    a->tweak_seen = a->tmask_serial;   /* also when it fails: the panel does not try again every frame */
    if (!open_id(a, id, sizeof id)) return snprintf(a->tweak_why, sizeof a->tweak_why, "only one of the game's own cars or tracks has a tweak"), 0;
    char said[APP_MSG];
    snprintf(said, sizeof said, "%s", a->status);   /* making the tweak again is the panel's own work: what the status said stays */
    const int made = app_tweak_make(a);
    if (!made) snprintf(a->tweak_why, sizeof a->tweak_why, "%s", a->status);
    snprintf(a->status, sizeof a->status, "%s", said);
    if (!made) return 0;
    a->photo_zip = photo_zip_of;
    snprintf(a->tweak_id, sizeof a->tweak_id, "%s", id);
    snprintf(dir, sizeof dir, "%s/tweaks/%s", a->workspace, id);
    const char *base = app_tweak_base(a);
    if (base[0] != '\0' && !tweak_base_write(dir, base, a->tweak_why, sizeof a->tweak_why)) return 0;
    if (!tweak_status(dir, base, &a->tweak_st, a->tweak_why, sizeof a->tweak_why)) return 0;
    a->tweak_st_ok = 1;
    a->tweak_seen = a->tmask_serial;
    library_changed();   // the tweak was made again
    return 1;
}

int app_tweak_check(App *a)
{
    char dir[APP_PATH];
    if (!app_tweak_refresh(a)) return snprintf(a->tweak_report, sizeof a->tweak_report, "%s", a->tweak_why), 0;
    snprintf(dir, sizeof dir, "%s/tweaks/%s", a->workspace, a->tweak_id);
    const int ok = tweak_check(dir, a->tweak_report, sizeof a->tweak_report) && tweak_check_masks(dir, a->tweak_report, sizeof a->tweak_report) && snprintf(a->tweak_report, sizeof a->tweak_report, "ok");
    library_check_save(dir, ok ? 0 : 1, (long)time(NULL));   // after the tweak was made again: nothing in it is newer
    return ok;
}

int app_tweak_pack(App *a)
{
    char dir[APP_PATH], build[APP_PATH + 8], zip[APP_PATH + 64], report[APP_MSG];
    if (!app_tweak_refresh(a)) return snprintf(a->status, sizeof a->status, "pack zip: %s", a->tweak_why), 0;
    snprintf(dir, sizeof dir, "%s/tweaks/%s", a->workspace, a->tweak_id);
    snprintf(build, sizeof build, "%s/build", dir);
    snprintf(zip, sizeof zip, "%s/%s.zip", build, a->tweak_id);
    mkdir(build, 0777);
    const int ok = tweak_pack(dir, app_tweak_base(a), zip, 1, report, sizeof report);
    snprintf(a->status, sizeof a->status, "%s%s", ok ? "pack zip: " : "pack zip: not made: ", report);
    return ok;
}

int app_tweak_zip(App *a)
{
    if (!app_tweak_pack(a)) return 0;
    char dir[APP_PATH], name[APP_PATH];
    snprintf(dir, sizeof dir, "%s/tweaks/%s", a->workspace, a->tweak_id);
    snprintf(name, sizeof name, "%s.zip", a->tweak_id);
    library_packed_save(dir, name, (long)time(NULL));
    return 1;
}

static void zip_work(void *arg)
{
    app_job_slow();
    (void)app_tweak_zip((App *)arg);   /* the status says how it went */
}

int app_tweak_zip_start(App *a)
{
    if (app_zip_busy(a)) return 0;
    if (!app_job_start(&a->zip_job, zip_work, a)) return snprintf(a->status, sizeof a->status, "pack zip: it could not be started"), 0;
    a->zip_ask = APP_ZIP_PACKING;
    return 1;
}

static int cannot_open(App *a, const char *what, const char *why)
{
    snprintf(a->open_error, sizeof a->open_error, "Could not open %s: %s", what, why);
    snprintf(a->status, sizeof a->status, "%s", a->open_error);
    return 0;
}

/* the project is open: its tweak made (`what`: what the status says of it) */
static int make_opened(App *a, const char *what)
{
    app_workspace_refresh(a);
    if (!app_tweak_refresh(a)) return snprintf(a->status, sizeof a->status, "opened %s, but its tweak was not made: %s", what, a->tweak_why), 0;
    return snprintf(a->status, sizeof a->status, "tweak %s: %s/tweaks/%s", what, a->workspace, a->tweak_id), 1;
}

/* the project is there: opened, and its tweak made */
static int open_made(App *a, int car, const char *dir, const char *said)
{
    char what[sizeof a->opening.said];   /* opening starts the App's state again */
    snprintf(what, sizeof what, "%s", said);
    if (!(car ? app_open_car(a, dir) : app_open_project(a, dir))) return 0;
    if (!a->opening.busy) return make_opened(a, what);
    a->opening.then = make_opened;   /* still being read: once it is in */
    snprintf(a->opening.said, sizeof a->opening.said, "%s", what);
    return 1;
}

static int tweak_created(App *a)
{
    const int car = a->create.kind == APP_CREATE_TWEAK_CAR;
    const char *const what = car ? car_export_car(a->create.index)->label : original_track_stem(a->create.index);
    if (!a->create.ok) return cannot_open(a, what, a->create.why);
    char dir[APP_PATH];
    snprintf(dir, sizeof dir, "%s", a->create.made);
    return open_made(a, car, dir, what);
}

int app_tweak_open_car(App *a, int index)
{
    a->photo_zip = photo_zip_of;
    char kit[96], dir[APP_PATH], why[APP_MSG] = "";
    const ExportCar *car = car_export_car(index);
    if (car == NULL) return 0;
    car_export_kit_folder(index, kit, sizeof kit);
    if (!app_workspace_ready(a, why, sizeof why)) return snprintf(a->status, sizeof a->status, "%s", why), 0;
    if (a->workspace[0] == '\0' || !workspace_path(a->workspace, WORKSPACE_KIND_CAR, kit, dir, sizeof dir)) return snprintf(a->status, sizeof a->status, "choose a workspace first (File > Workspace)"), 0;
    if (exists(dir)) return open_made(a, 1, dir, car->label);
    a->create.finish = tweak_created;
    a->create.index = index;   /* the project the tweak is made from, as the old Export original car made it */
    snprintf(a->create.made, sizeof a->create.made, "%s", dir);
    return app_create_run(a, APP_CREATE_TWEAK_CAR);
}

int app_tweak_open_track(App *a, int index)
{
    a->photo_zip = photo_zip_of;
    char dir[APP_PATH], why[OT_WHY] = "";
    const char *stem = original_track_stem(index);
    if (stem == NULL) return 0;
    if (!app_workspace_ready(a, why, sizeof why)) return snprintf(a->status, sizeof a->status, "%s", why), 0;
    if (a->workspace[0] == '\0' || !original_track_dir(a->workspace, stem, dir, sizeof dir)) return snprintf(a->status, sizeof a->status, "choose a workspace first (File > Workspace)"), 0;
    if (!a->data_dir_ok) return original_track_present(dir) ? open_made(a, 0, dir, stem) : cannot_open(a, stem, "the game's data/ is not found (File > Settings...)");
    AppCreate *const c = &a->create;   /* the track is made from the game's files; what was edited is never touched */
    c->finish = tweak_created;
    c->index = index;
    snprintf(c->made, sizeof c->made, "%s", dir);
    snprintf(c->into, sizeof c->into, "%s", a->workspace);
    snprintf(c->word, sizeof c->word, "%s", stem);
    snprintf(c->port, sizeof c->port, "%s", a->data_dir);
    snprintf(c->source, sizeof c->source, "%s", a->art_dir);
    return app_create_run(a, APP_CREATE_TWEAK_TRACK);
}

int app_tweak_open_row(App *a, int row)
{
    if (a->create.busy || row < 0 || row >= a->tweak_rows || !a->tweak_row[row].usable) return 0;
    return row < EXPORT_CARS ? app_tweak_open_car(a, row) : app_tweak_open_track(a, row - EXPORT_CARS);
}

int app_tweak_open_row_window(App *a, int row)
{
    if (a->create.busy) return 0;
    a->create.async = a->opening.async = 1;
    const int done = app_tweak_open_row(a, row);
    a->create.async = a->opening.async = 0;
    return done;
}

static int apply_now(App *a)
{
    char dir[APP_PATH], why[APP_MSG] = "";
    TweakApplied done;
    snprintf(dir, sizeof dir, "%s/tweaks/%s", a->workspace, a->tweak_id);
    if (!tweak_apply_skipping(dir, app_repo_data(a), &done, why, sizeof why)) return snprintf(a->status, sizeof a->status, "apply to game repo: %s", why), 0;
    char said[APP_MSG], rm[32];
    snprintf(said, sizeof said, "applied to the game repo: %d file%s written%s, %d left as the repo has them, colors %s%s%s",
        done.masks + done.dash + done.light + done.track_masks, done.masks + done.dash + done.light + done.track_masks == 1 ? "" : "s", removed_text(done.removed, rm, sizeof rm), done.skipped, done.colors ? "written" : "unchanged", done.pipes ? ", exhaust pipes written" : "", done.popup ? ", pop-up headlights written" : "");
    app_tweak_refresh(a);   /* the list shows what is left */
    snprintf(a->status, sizeof a->status, "%s", said);
    return 1;
}

int app_tweak_apply_open(App *a)
{
    if (app_repo_data(a)[0] == '\0') {   /* the first time: the repo's folder is asked for, here and only here, and kept */
        app_repo_data_pick(a);
        return snprintf(a->status, sizeof a->status, "choose the game repo's folder, then Apply again"), 0;
    }
    if (!app_tweak_refresh(a)) return snprintf(a->status, sizeof a->status, "apply to game repo: %s", a->tweak_why), 0;
    a->tweak_confirm_dialog = 1;   /* what it writes is listed first, as Copy to game repo did: nothing is written before the answer */
    return 0;
}

int app_tweak_apply_confirmed(App *a)
{
    a->tweak_confirm_dialog = 0;
    if (!app_tweak_refresh(a)) return snprintf(a->status, sizeof a->status, "apply to game repo: %s", a->tweak_why), 0;
    if (a->tweak_st.own > 0) return a->tweak_own_dialog = 1, 0;
    return apply_now(a);
}

int app_tweak_apply_answer(App *a, int replace)
{
    a->tweak_own_dialog = 0;
    if (!replace) return apply_now(a);
    /* Replace: the repo's own changes are overwritten: the base is forgotten, so nothing is "its own" */
    char base[APP_PATH];
    snprintf(base, sizeof base, "%s/tweaks/%s/studio/base.txt", a->workspace, a->tweak_id);
    remove(base);
    return apply_now(a);
}

static void refresh_work(void *arg)
{
    app_job_slow();
    (void)app_tweak_refresh((App *)arg);   /* tweak_why says what went wrong */
}

/* a quick disk answers before the frame is drawn: no dialog then */
void app_tweak_refresh_start(App *a)
{
    if (!app_job_start(&a->zip_job, refresh_work, a)) {
        (void)app_tweak_refresh(a);
        return;
    }
    a->zip_ask = APP_ZIP_REFRESHING;
    if (!app_job_running_after(&a->zip_job, 100)) a->zip_ask = APP_ZIP_NONE;
}

static void check_work(void *arg)
{
    app_job_slow();
    (void)app_tweak_check((App *)arg);   /* tweak_report says how it went */
}

int app_tweak_check_start(App *a)
{
    if (app_zip_busy(a)) return 0;
    if (!app_job_start(&a->zip_job, check_work, a)) return snprintf(a->status, sizeof a->status, "check: it could not be started"), 0;
    a->zip_ask = APP_ZIP_CHECKING;
    return 1;
}

/* the dialogs these set are only drawn once the job has ended (tweak_panel.cpp) */
static void apply_work(void *arg)
{
    App *const a = (App *)arg;
    app_job_slow();
    if (a->tweak_job == APP_TWEAK_LIST) (void)app_tweak_apply_open(a);
    else if (a->tweak_job == APP_TWEAK_CONFIRMED) (void)app_tweak_apply_confirmed(a);
    else (void)app_tweak_apply_answer(a, a->tweak_job == APP_TWEAK_REPLACE);
}

static int apply_start(App *a, int job)
{
    if (app_zip_busy(a)) return 0;
    a->tweak_job = job;
    a->tweak_confirm_dialog = a->tweak_own_dialog = 0;   /* answered: the question is down while its answer is carried out */
    if (!app_job_start(&a->zip_job, apply_work, a)) return snprintf(a->status, sizeof a->status, "apply to game repo: it could not be started"), 0;
    a->zip_ask = APP_ZIP_APPLYING;
    return 1;
}

int app_tweak_apply_open_start(App *a)
{
    if (app_repo_data(a)[0] == '\0') return app_tweak_apply_open(a);   /* asks for the folder: the system's dialog is the window's thread's */
    return apply_start(a, APP_TWEAK_LIST);
}

int app_tweak_apply_confirmed_start(App *a) { return apply_start(a, APP_TWEAK_CONFIRMED); }

int app_tweak_apply_answer_start(App *a, int replace) { return apply_start(a, replace ? APP_TWEAK_REPLACE : APP_TWEAK_SKIP); }

int app_race_drive(App *a)
{
    char why[APP_MSG], zip[APP_PATH + 80];
    const ExportCar *car = a->kind == APP_KIND_CAR ? car_race_original_of(&a->car) : NULL;
    const RaceTrack *track = car_race_track(a->race_track);
    if (car == NULL || track == NULL || a->race_mod[0] != '\0' || a->dash.active || !app_tweak_active(a) || !app_tweak_pack(a)) return app_race(a, 0);   // not a tweak of one of the game's cars on the game's own track, or nothing to pack: the run as it was
    RaceLook look;
    app_race_look(a, car, &look);
    snprintf(zip, sizeof zip, "%s/tweaks/%s/build/%s.zip", a->workspace, a->tweak_id, a->tweak_id);   // the tweak goes in as a piece the game installs, as a player's game would take it
    if (!car_race_start_race_tweak(&a->race, a->game, a->export_src.cd, car, track->stem, a->race_night, &look, zip, a->tweak_id, why, sizeof why)) return snprintf(a->status, sizeof a->status, "%s", why), 0;
    snprintf(a->status, sizeof a->status, "the game is running with the car's tweak: close its window to end the test");
    return 1;
}

int app_tweak_photo_zip(App *a, int pack, char *zip, size_t cap)
{
    if (a->kind != APP_KIND_CAR || !app_tweak_active(a)) return 0;
    const ExportCar *const car = car_race_original_of(&a->car);
    if (car == NULL || car->kind != EXPORT_DRIVABLE) return 0;   // a traffic or police car's tweak has no photo in the game: its photos take the kit's masks
    if (pack && !app_tweak_pack(a)) return 0;
    return snprintf(zip, cap, "%s/tweaks/%s/build/%s.zip", a->workspace, a->tweak_id, a->tweak_id) < (int)cap;
}
