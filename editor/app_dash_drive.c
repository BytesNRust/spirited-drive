#include "app_dash_drive.h"

#include "app_internal.h"
#include "app_original.h"

#include <stdio.h>
#include <string.h>

enum { WEATHER_RAIN = 2 };   /* RaceLook weather: rain (the game then runs the wipers) */

static const ExportCar *games_car(const App *a) { return a->kind == APP_KIND_CAR ? car_race_original_of(&a->car) : NULL; }

int app_dash_drive_possible(const App *a)
{
    const ExportCar *const car = games_car(a);
    if (car != NULL) return car->kind == EXPORT_DRIVABLE;
    return a->kind == APP_KIND_CAR && app_car_is_kit(a) && !app_car_is_original(a);
}

void app_dash_drive_choice(App *a)
{
    if (strcmp(a->dash_choice_dir, a->dir) == 0) return;
    dash_drive_choice_default(&a->dash_choice);
    (void)dash_drive_choice_load(a->dir, &a->dash_choice);   /* nothing kept: the default stays */
    snprintf(a->dash_choice_dir, sizeof a->dash_choice_dir, "%s", a->dir);
}

/* the choice's rain and window over the Preview's look */
static void dash_look(const App *a, RaceLook *look)
{
    look->dash_start = 1, look->screen = a->dash_choice.screen;
    look->weather = a->dash_choice.rain ? WEATHER_RAIN : 0;
}

/* a car of the workspace, built: its zip installed as a piece and driven on the Drive window's track, a time trial */
static void drive_built(App *a)
{
    char why[APP_MSG], zip[APP_PATH], id[64];
    const RaceTrack *const track = car_race_track(a->race_track);
    snprintf(id, sizeof id, "%s", a->car.info.id[0] != '\0' ? a->car.info.id : a->car.info.stem);
    if (track == NULL || !app_car_zip_path(a, zip, sizeof zip)) {
        snprintf(a->status, sizeof a->status, "drive: no track, or the car's path is too long");
        return;
    }
    DrivePieces p = { 0 };
    p.track_stem = track->stem, p.car_zip = zip, p.car_id = id, p.night = a->dash_choice.night;
    RaceLook look = a->race_look;
    dash_look(a, &look);
    if (!car_race_start_pieces(&a->race, a->game, a->export_src.cd, &p, &look, why, sizeof why)) snprintf(a->status, sizeof a->status, "drive: %s", why);
    else snprintf(a->status, sizeof a->status, "drive: installing, then the game runs: close its window or Stop to end it");
}

int app_dash_drive(App *a)
{
    if (!app_dash_drive_possible(a)) return snprintf(a->status, sizeof a->status, "drive: open a car you drive first"), 0;
    app_dash_drive_choice(a);
    (void)dash_drive_choice_save(a->dir, &a->dash_choice);
    if (a->dash_drive_pending || car_race_busy(&a->race) || a->dash.active) return snprintf(a->status, sizeof a->status, "drive: the game is running already"), 0;
    if (install_job_busy(&a->install) || app_install_busy(a)) return snprintf(a->status, sizeof a->status, "drive: an install is running: wait for it to end"), 0;
    if (!app_check_game(a)) return a->settings_dialog = 1, 0;
    if (a->export_src.cd[0] == '\0') return snprintf(a->status, sizeof a->status, "drive: the game's files were not found (start the editor with --cd DIR)"), 0;
    if (games_car(a) != NULL) {   /* as the Drive button, with the choice in place of the window's for this one start */
        const RaceLook look = a->race_look;
        const int night = a->race_night;
        char mod[sizeof a->race_mod];
        memcpy(mod, a->race_mod, sizeof mod);
        dash_look(a, &a->race_look);
        a->race_night = a->dash_choice.night, a->race_mod[0] = '\0';
        const int ok = app_race_drive(a);
        a->race_look = look, a->race_night = night;
        memcpy(a->race_mod, mod, sizeof mod);
        return ok;
    }
    if (!app_build_car(a, 0)) return 0;
    a->dash_drive_pending = 1;
    snprintf(a->dash_drive_dir, sizeof a->dash_drive_dir, "%s", a->dir);
    return 1;
}

void app_dash_drive_poll(App *a)
{
    if (!a->dash_drive_pending || app_car_building(a)) return;
    a->dash_drive_pending = 0;
    if (strcmp(a->dash_drive_dir, a->dir) == 0 && a->car_build.ok) drive_built(a);   /* another project by now, or a build that failed (the status says why): nothing starts */
}
