#include "app.h"
#include "kit_plan.h"
#include "kit_reshape.h"
#include "light_drive.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the race job's photo, copied: it is freed by the job's next start */
static int keep(AbPhoto *to, const uint8_t *from, int w, int h)
{
    const size_t size = (size_t)w * (size_t)h * 4;
    uint8_t *rgba = malloc(size);
    if (rgba == NULL) return 0;
    memcpy(rgba, from, size);
    free(to->rgba);
    to->rgba = rgba, to->w = w, to->h = h;
    return 1;
}

/* the window opens on the project's photo */
static void open_pair(App *a)
{
    a->ab.step = AB_IDLE;
    a->ab.open = 1, a->ab.project = 1;
    a->ab.serial++;
    snprintf(a->status, sizeof a->status, "A/B: the project and the original, same track and moment");
}

int app_ab_start(App *a)
{
    if (app_race_busy(a)) return snprintf(a->status, sizeof a->status, "the game is already running: wait for it, or stop it"), 0;
    app_ab_close(a);
    if (!app_race(a, 1)) return 0;
    a->ab.car = car_race_original_of(&a->car);
    a->ab.step = AB_PROJECT;
    return 1;
}

static void ab_again(App *a) { (void)app_track_ab_start(a); }

/* the track's clone or retouch at the Card step's picked node, then the CD's stage it came from at the same node (the two look the same until the road was changed) */
int app_track_ab_start(App *a)
{
    const KitPlan *const plan = a->kit_plan;
    if (app_race_busy(a) || car_race_busy(&a->race)) return snprintf(a->status, sizeof a->status, "the game is already running: wait for it, or stop it"), 0;
    if (install_job_busy(&a->install) || app_install_busy(a)) return snprintf(a->status, sizeof a->status, "A/B: an install is running: wait for it to end"), 0;
    if (a->kind != APP_KIND_KIT || plan == NULL || plan->nodes == 0 || a->kit_info.looks_like[0] == '\0') return snprintf(a->status, sizeof a->status, "A/B: this track has no original on the CD to compare with"), 0;
    char stem[8], why[APP_MSG];
    const int circuit = app_kit_circuit(a);
    snprintf(stem, sizeof stem, "%s", a->kit_info.looks_like);
    for (char *c = stem; *c != '\0'; ++c) *c = (char)toupper((unsigned char)*c);
    if (!circuit) snprintf(stem + strlen(stem), sizeof stem - strlen(stem), "%d", plan->stage);
    if (car_race_track_find(stem) < 0) return snprintf(a->status, sizeof a->status, "A/B: %s is not a track of the CD", stem), 0;
    if (!app_check_game(a)) return a->settings_dialog = 1, 0;
    if (a->export_src.cd[0] == '\0') return snprintf(a->status, sizeof a->status, "A/B: the game's files were not found (start the editor with --cd DIR)"), 0;
    RoadReshapeList *const list = calloc(1, sizeof *list);
    if (list == NULL) return snprintf(a->status, sizeof a->status, "A/B: out of memory"), 0;
    kit_reshape_list(a->dir, plan->stage, list);   /* a cut or a repeat numbers the built road's nodes anew */
    unsigned built = 0;
    const unsigned from = (unsigned)(a->kit_from < 0 ? 0 : a->kit_from), run_off = (unsigned)atoi(a->kit_info.run_off);
    const unsigned node = kit_reshape_built_node(list, from, (unsigned)plan->nodes, &built);
    free(list);
    const int b = app_build_async(a, ab_again);
    if (b != APP_BUILT) return b == APP_BUILD_STARTED;
    app_ab_close(a);
    drive_choice_default(&a->drive);
    drive_choice_load(a->dir, &a->drive);   /* the Drive dialog's time of day */
    DrivePieces p = { 0 };
    p.track_zip = a->zip, p.track_id = a->kit_info.id, p.car = car_race_menu_car(0), p.photo = 1, p.night = a->drive.night;
    p.from_stage = plan->stage, p.from_node = light_drive_kit_node(circuit, built, node, run_off);
    a->drive_state_dir[0] = '\0';   /* a photo is no test of the build */
    if (!car_race_start_pieces(&a->race, a->game, a->export_src.cd, &p, &a->race_look, why, sizeof why)) return snprintf(a->status, sizeof a->status, "A/B: %s", why), 0;
    a->ab.car = p.car;
    snprintf(a->ab.stem, sizeof a->ab.stem, "%s", stem);
    a->ab.node = light_drive_kit_node(circuit, (unsigned)plan->nodes, from, run_off);
    a->ab.step = AB_PROJECT;
    snprintf(a->status, sizeof a->status, "A/B: taking the track's photo...");
    return 1;
}

/* a retouched light's pair: the window's node, time and camera, the working light first */
int app_retouch_ab_start(App *a)
{
    LightUi *const ui = &a->light;
    char why[APP_MSG];
    if (app_race_busy(a) || car_race_busy(&a->race) || ui->drive.state == LIGHT_DRIVE_RUNNING) return snprintf(a->status, sizeof a->status, "the game is already running: wait for it, or stop it"), 0;
    if (a->kind != APP_KIND_LIGHT || !ui->open || !ui->session.has_file) return snprintf(a->status, sizeof a->status, "A/B: this track has no light file to compare"), 0;
    if (!app_check_game(a)) return a->settings_dialog = 1, 0;
    if (a->export_src.cd[0] == '\0') return snprintf(a->status, sizeof a->status, "A/B: the game's files were not found (start the editor with --cd DIR)"), 0;
    app_ab_close(a);
    if (ui->photo.state == LIGHT_PHOTO_RUNNING) {   /* one game at a time: the window's own photo is made again after the pair */
        light_photo_stop(&ui->photo);
        ui->photo_serial = ui->edit_serial - 1;
    }
    if (!app_light_ab_photo(a, 0, 0, why, sizeof why)) return snprintf(a->status, sizeof a->status, "A/B: %s", why), 0;
    a->ab.node = (unsigned)(ui->node < 0 ? 0 : ui->node);
    a->ab.light = 1;
    a->ab.step = AB_PROJECT;
    snprintf(a->status, sizeof a->status, "A/B: taking the retouch's photo...");
    return 1;
}

static void light_finished(App *a)
{
    const LightPhotoJob *const job = &a->light.ab;
    const int project = a->ab.step == AB_PROJECT;
    char why[APP_MSG];
    why[0] = '\0';
    if (job->state != LIGHT_PHOTO_DONE) snprintf(why, sizeof why, "%s", job->why);
    else if (!keep(&a->ab.photo[project], job->rgba, job->w, job->h)) snprintf(why, sizeof why, "out of memory");
    else if (!project) {
        open_pair(a);
        return;
    } else if (app_light_ab_photo(a, 1, a->ab.node, why, sizeof why)) {
        a->ab.step = AB_ORIGINAL;
        snprintf(a->status, sizeof a->status, "A/B: taking the original's photo...");
        return;
    }
    app_ab_close(a);
    snprintf(a->status, sizeof a->status, "A/B: %s", why);
}

int app_ab_busy(const App *a)
{
    return a->ab.step != AB_IDLE;
}

/* the project's photo is in: the original's, on the same track, time and look */
static void shoot_original(App *a)
{
    char track[sizeof a->race.photo_track], why[APP_MSG];
    const RaceLook look = a->race.look;   /* the job's start clears the job */
    const int night = a->race.photo_night;
    snprintf(track, sizeof track, "%s", a->race.photo_track);
    if (!keep(&a->ab.photo[1], a->race.photo, a->race.photo_w, a->race.photo_h)) {
        app_ab_close(a);
        snprintf(a->status, sizeof a->status, "out of memory");
        return;
    }
    int started;
    if (a->ab.stem[0] != '\0') {
        DrivePieces o = { 0 };
        o.track_stem = a->ab.stem, o.car = a->ab.car, o.photo = 1, o.night = night, o.from_node = a->ab.node;
        started = car_race_start_pieces(&a->race, a->game, a->export_src.cd, &o, &look, why, sizeof why);
    } else started = car_race_start_photo_original(&a->race, a->game, a->export_src.cd, a->ab.car, track, night, &look, why, sizeof why);
    if (!started) {
        app_ab_close(a);
        snprintf(a->status, sizeof a->status, "%s", why);
        return;
    }
    a->ab.step = AB_ORIGINAL;
    snprintf(a->status, sizeof a->status, "A/B: taking the original's photo...");
}

/* both are in: the window opens, and the Drive window keeps showing the project's photo */
static void show(App *a)
{
    uint8_t *mine = malloc((size_t)a->ab.photo[1].w * (size_t)a->ab.photo[1].h * 4);
    if (!keep(&a->ab.photo[0], a->race.photo, a->race.photo_w, a->race.photo_h) || mine == NULL) {
        free(mine);
        app_ab_close(a);
        snprintf(a->status, sizeof a->status, "out of memory");
        return;
    }
    memcpy(mine, a->ab.photo[1].rgba, (size_t)a->ab.photo[1].w * (size_t)a->ab.photo[1].h * 4);
    free(a->race.photo);
    a->race.photo = mine, a->race.photo_w = a->ab.photo[1].w, a->race.photo_h = a->ab.photo[1].h;
    a->race.photo_serial++;
    open_pair(a);
}

void app_ab_finished(App *a)
{
    if (a->ab.step == AB_IDLE) return;
    if (a->ab.light) {   /* the Track light window's job, not the race's (app_light_poll) */
        if (a->light.ab.state != LIGHT_PHOTO_RUNNING) light_finished(a);
        return;
    }
    if (!a->race.ok || a->race.photo == NULL) {   /* the status already says why */
        app_ab_close(a);
        return;
    }
    if (a->ab.step == AB_PROJECT) shoot_original(a);
    else show(a);
}

void app_ab_flip(App *a)
{
    if (a->ab.open) a->ab.project = !a->ab.project;
}

void app_ab_close(App *a)
{
    if (a->ab.light) light_photo_stop(&a->light.ab);
    free(a->ab.photo[0].rgba), free(a->ab.photo[1].rgba);
    const int serial = a->ab.serial;
    memset(&a->ab, 0, sizeof a->ab);
    a->ab.serial = serial + 1;
}
