/* The car editor's test drive: start, poll and stop the game's race (split from app.c) */
#include "app.h"
#include "app_internal.h"
#include "aw6_import.h"
#include "track_tex.h"
#include "edit_seq.h"
#include "track_kit_project.h"
#include "studio_log.h"

#include "build.h"
#include "library.h"
#include "game_find.h"
#include "car_export_kit.h"
#include "formats/car_kit_paths.h"
#include "formats/car_piece.h"
#include "studio/car_card.h"

#include <sys/stat.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void set_status(App *a, const char *text)
{
    snprintf(a->status, sizeof a->status, "%s", text);
}

int app_race_busy(const App *a)
{
    return car_race_busy(&a->race);
}

const char *app_race_look(const App *a, const ExportCar *car, RaceLook *look)
{
    *look = a->race_look;   /* Preview's colour, when the catalogue has it: the race shows the car painted as the Preview does */
    const int p = a->preview_paint;
    look->paint_model = car->model, look->paint = p >= 0 && p < a->edit.now.paint_count ? car_race_paint_digit(car, a->edit.now.paints[p].rgb) : 0;
    return app_car_is_kit(a) ? a->car.root : a->car.piece;   /* a kit: its art-generated/ masks, as they are now (car_race stages them); else the piece's */
}

static int race_start(App *a, int photo);

int app_race(App *a, int photo)
{
    const char *const what = photo ? "race photo" : "drive";
    studio_log_action(what, a->dir);
    return studio_log_result(what, race_start(a, photo), a->status);
}

static int race_start(App *a, int photo)
{
    char why[APP_MSG];
    if (a->kind != APP_KIND_CAR) return set_status(a, "open a car first"), 0;
    if (a->dash.active) return set_status(a, "wait for the dash photos, or stop them"), 0;
    const RaceTrack *track = car_race_track(a->race_track);
    const ExportCar *car = car_race_original_of(&a->car);
    if (track == NULL || car == NULL) return set_status(a, "Drive is for the game's own cars: open one from Edit tweak"), 0;
    RaceLook look;
    const char *masks_of = app_race_look(a, car, &look);
    if (a->race_mod[0] != '\0') {   // an installed track: the window's race only (the photo is of the game's own tracks), on the folder the scan finds it in now
        if (photo) return set_status(a, "the in-game photo is for the game's own tracks: choose one of them"), 0;
        RaceModTrack mods[RACE_MOD_TRACKS];
        const int n = race_mods_scan(a->user, mods, RACE_MOD_TRACKS);
        int at = -1;
        for (int i = 0; i < n && at < 0; i++) at = strcmp(mods[i].id, a->race_mod) == 0 ? i : -1;
        if (at < 0) return snprintf(a->status, sizeof a->status, "the installed track %s is not in the player's mods folder any more", a->race_mod), 0;
        if (!car_race_start_race_mod(&a->race, a->game, a->export_src.cd, masks_of, car, a->race_mod, mods[at].dir, a->race_night, &look, why, sizeof why)) return set_status(a, why), 0;
        set_status(a, "the game is running: close its window to end the test");
        return 1;
    }
    char tzip[APP_PATH + 80];
    if (photo && a->photo_zip != NULL && a->photo_zip(a, 1, tzip, sizeof tzip)) {   // the tweak goes in as a piece the game installs, as in Test drive
        if (!car_race_start_photo_tweak(&a->race, a->game, a->export_src.cd, car, track->stem, a->race_night, &look, tzip, a->tweak_id, why, sizeof why)) return set_status(a, why), 0;
        sheet_free(&a->sheet), a->sheet_serial++;
        return set_status(a, "taking the in-game photo..."), 1;
    }
    const int ok = photo ? car_race_start_photo(&a->race, a->game, a->export_src.cd, masks_of, car, track->stem, a->race_night, &look, why, sizeof why)
                         : car_race_start_race(&a->race, a->game, a->export_src.cd, masks_of, car, track->stem, a->race_night, &look, why, sizeof why);
    if (!ok) return set_status(a, why), 0;
    if (photo) sheet_free(&a->sheet), a->sheet_serial++;   // a single photo replaces the sheet in the Race window
    set_status(a, photo ? "taking the in-game photo..." : "the game is running: close its window to end the test");
    return 1;
}

int app_race_poll(App *a)
{
    const int was = car_race_busy(&a->race);
    const int running = car_race_poll(&a->race);
    if (was && !running && a->race.summary[0] != '\0') set_status(a, a->race.summary);
    if (was && !running) app_drive_finished(a);
    if (was && !running) app_ab_finished(a);
    return running;
}

void app_race_stop(App *a)
{
    if (a->dash.active) a->dash.stop = 1;   /* the window's Stop ends the dash photos too, not only the one in progress */
    a->dash_drive_pending = 0;   /* a car still being built is not driven when it ends */
    if (app_ab_busy(a)) app_ab_close(a);   /* no half pair */
    car_race_stop(&a->race);
}
