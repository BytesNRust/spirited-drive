/* The light window's runs of the game (app_light.h): the test drive, the photo and the comparison pictures. */
#include "light_engine_file.h"
#include "app_light_private.h"
#include "car_race.h"
#include "app.h"
#include "kit_reshape.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* the photo's node on the road the game runs, `*built` nodes long: a whole track's stage may be cut or lengthened (kit_reshape.h) */
static unsigned game_node(const LightUi *ui, unsigned *built)
{
    const unsigned node = (unsigned)(ui->node < 0 ? 0 : ui->node);
    *built = ui->session.file.nodes;
    return ui->stages > 1 ? kit_reshape_built_node(&ui->road, node, ui->session.file.nodes, built) : node;
}

/* the numbering of the road the game runs, NULL for a track that is not a whole one */
static const KitNumbering *built_road(const LightUi *ui) { return ui->stages > 1 ? &ui->road : NULL; }

/* read when a drive or a photo starts, so that a cut made since the stage was opened counts */
static void road_reread(App *a)
{
    if (a->kind == APP_KIND_KIT && a->light.stages > 1) kit_numbering(a->dir, a->light.stage + 1, &a->light.road);
}

char *app_light_game_text(App *a, size_t *size)
{
    road_reread(a);
    return kit_reshape_built_text(built_road(&a->light), light_track_session_drive_text(&a->light.session, size), size);
}

/* the node the test drive starts at: the photo's node, brought to where the game runs a car (light_drive_node) */
static unsigned drive_node(const App *a)
{
    const LightUi *const ui = &a->light;
    if (ui->stages > 1) {   /* a whole track's stage */
        unsigned built = 0;
        const unsigned node = game_node(ui, &built);
        return light_drive_kit_node(app_kit_circuit(a), built, node, (unsigned)atoi(a->kit_info.run_off));
    }
    return light_drive_node(ui->session.track, ui->session.file.nodes, (unsigned)(ui->node < 0 ? 0 : ui->node));
}

static void light_drive_again(App *a) { (void)app_light_drive(a); }

RaceLook *app_retouch_look(App *a)
{
    if (!a->retouch_look_made) {
        a->retouch_look = car_race_look_default();
        a->retouch_look.scale = car_race_player_render_scale();
        a->retouch_look_made = 1;
    }
    return &a->retouch_look;
}

/* the car, race and look of the Retouch's Drive window; none of them for a whole track's drive or the plain light window's */
static void set_drive_picks(App *a, LightDriveJob *d)
{
    d->car = d->race = 0;
    d->forced[0] = '\0';
    if (!app_live_retouch(a)) return;
    const ExportCar *car = car_race_menu_car(a->drive_pick);
    d->car = car != NULL ? car_race_menu_pick(car->model) + 1 : 0;
    d->race = a->drive_race;
    const RaceLook *look = app_retouch_look(a);
    snprintf(d->forced, sizeof d->forced, "render_scale=%d\n%s%s%s%s", look->scale, look->reflections ? "" : "body_shine=0\n", look->car_colours ? "" : "car_colours=0\n",
             look->soft_shadow ? "" : "car_soft_shadow=0\n", look->texture_filter ? "" : "texture_filter=0\n");
}

void app_light_drive_again(App *a)
{
    if (app_light_drive_running(a)) light_drive_again(a);
}

int app_light_drive(App *a)
{
    LightUi *ui = &a->light;
    if (!ui->open || !ui->session.has_file) return app_light_error(a, "there is no light file to drive with: this track's light is made in code"), 0;
    if (a->game[0] == '\0') return app_light_error(a, "the game's program is not known: the drive is the game in a window"), 0;
    if (a->export_src.cd[0] == '\0') return app_light_error(a, "the game's files (the CD data) are not known: the drive needs them"), 0;
    if (ui->photo.state == LIGHT_PHOTO_RUNNING) light_photo_stop(&ui->photo);   /* one game at a time: the photo is made again after the drive */
    const int kit = a->kind == APP_KIND_KIT;
    /* a whole track is driven as the installed piece, built when the drive starts (the light is saved into it); a restart of a running drive keeps the piece */
    const int ready = kit && !app_light_drive_running(a) ? app_build_async(a, light_drive_again) : APP_BUILT;
    if (ready == APP_BUILD_STARTED) return 1;
    if (ready == APP_BUILD_FAILED) {
        char said[APP_MSG];
        snprintf(said, sizeof said, "%s", a->status);
        return app_light_error(a, said), 0;
    }
    snprintf(ui->drive.piece_zip, sizeof ui->drive.piece_zip, "%s", kit ? a->zip : "");
    snprintf(ui->drive.piece_id, sizeof ui->drive.piece_id, "%s", kit ? a->kit_info.id : "");
    ui->drive.stage = kit ? ui->stage + 1 : 0;
    char why[LIGHT_DRIVE_WHY];
    set_drive_picks(a, &ui->drive);
    app_light_masks(a);
    snprintf(ui->drive.masks, sizeof ui->drive.masks, "%s", ui->photo.masks);
    snprintf(ui->drive.window, sizeof ui->drive.window, "%s", a->drive_window);
    size_t size = 0;
    road_reread(a);
    char *text = kit_reshape_built_text(built_road(ui), light_track_session_drive_text(&ui->session, &size), &size);
    if (text == NULL) return app_light_error(a, "out of memory"), 0;
    const int ok = light_drive_start(&ui->drive, a->game, a->export_src.cd, ui->session.track, light_ui_time_letter(ui->time), drive_node(a), ui->weather, text, size, why, sizeof why);
    free(text);
    if (!ok) return app_light_error(a, why), 0;
    ui->drive_serial = ui->edit_serial;
    ui->error[0] = '\0';
    unsigned built = 0;
    if (drive_node(a) != game_node(ui, &built))
        snprintf(a->status, sizeof a->status, "drive: %s, %s, node %u (the car runs only there: the photo's node %d is outside the race): the game's window follows every edit (F10 holds the car, F11 copies a brightness line)", ui->session.track,
                 light_ui_time_name(ui->time), drive_node(a), ui->node);
    else
        snprintf(a->status, sizeof a->status, "drive: %s, %s, node %u: the game's window follows every edit (F10 holds the car, F11 copies a brightness line)", ui->session.track,
                 light_ui_time_name(ui->time), drive_node(a));
    if (built_road(ui) != NULL && (ui->road.list.splice_count > 0 || ui->road.redraws > 0)) {   /* the game cannot know the tables' numbers */
        const size_t len = strlen(a->status);
        snprintf(a->status + len, sizeof a->status - len, "; on a cut or lengthened road the copied line has the built road's nodes");
    }
    return 1;
}

void app_light_drive_stop(App *a)
{
    light_drive_stop(&a->light.drive);
    a->light.drive.why[0] = '\0';   /* a stop the person asked for is not a failure to report */
    a->light.photo_serial = a->light.edit_serial - 1;   /* the photo is made again now that the game is free */
}

void app_light_set_engine(App *a, int engine)
{
    LightUi *ui = &a->light;
    if (!ui->open || ui->engine == 0 || engine == ui->engine || (engine != 1 && engine != 2)) return;
    char why[APP_MSG] = "";
    if (!light_track_session_set_engine(&ui->session, engine, why, sizeof why)) {
        app_light_error(a, why);
        return;
    }
    ui->engine = engine;
    light_engine_pref_set(engine);
    ui->error[0] = '\0';
    app_light_changed(a);   /* the photo is made again and a running drive restarts */
    if (a->live.state == LIVE_VIEW_RUNNING || a->live.state == LIVE_VIEW_INSTALLING) (void)app_live_start(a);   /* the game takes its engine when it starts */
}

void app_light_set_weather(App *a, int weather)
{
    a->light.weather = light_drive_weather_clamp(weather);
    light_drive_weather_pref_set(a->light.weather);
    app_light_changed(a);   /* a running drive restarts with it, once it settles */
}

/* the running drive follows the panel: another track, time, node or weather restarts it once the change has settled; an edit of the file is written into its copy at once */
static void drive_follow(App *a, double now)
{
    LightUi *ui = &a->light;
    const LightDriveJob *d = &ui->drive;
    if (ui->edit_serial == ui->drive_serial) return;
    const int moved = strcmp(d->track, ui->session.track) != 0 || d->letter != light_ui_time_letter(ui->time) || d->node != drive_node(a) || d->weather != ui->weather || d->engine != light_engine_pref();
    if (moved && now - ui->edit_at < LIGHT_UI_SETTLE) return;
    if (moved) {
        app_light_drive(a);
        return;
    }
    if (now - ui->drive_wrote < LIGHT_UI_DRIVE_WRITE) return;   // the edit stays due: the next frames after the pause write it
    ui->drive_wrote = now;
    size_t size = 0;
    char *text = kit_reshape_built_text(built_road(ui), light_track_session_drive_text(&ui->session, &size), &size);
    char why[LIGHT_DRIVE_WHY];
    if (text == NULL || !light_drive_update(&ui->drive, text, size, why, sizeof why)) app_light_error(a, text == NULL ? "out of memory" : why);
    else ui->drive_serial = ui->edit_serial;   // only a copy written has the edit: a failed write stays due for the next frames after the pause
    free(text);
}

int app_light_photo(App *a)
{
    LightUi *ui = &a->light;
    ui->photo_serial = ui->edit_serial;   /* tried: a refusal is not tried again every frame */
    if (!ui->open || !ui->session.has_file) {
        app_light_error(a, "there is no light file to photograph: this track's light is made in code");
        return 0;
    }
    if (a->game[0] == '\0') {
        app_light_error(a, "the game's program is not known: the photo is the game run headless");
        return 0;
    }
    if (a->export_src.cd[0] == '\0') {
        app_light_error(a, "the game's files (the CD data) are not known: the photo needs them");
        return 0;
    }
    size_t size = 0;
    road_reread(a);
    char *text = kit_reshape_built_text(built_road(ui), light_track_session_text(&ui->session, &size), &size);
    if (text == NULL) {
        app_light_error(a, "out of memory");
        return 0;
    }
    char why[LIGHT_PHOTO_WHY];
    app_light_masks(a);   /* an original track: the masks of its folder go in front of the game's */
    ui->photo.nodes = ui->session.nodes;   /* the made rows of the Rows grid come back with the photo */
    unsigned built = 0;
    const int ok = light_photo_start(&ui->photo, a->game, a->export_src.cd, ui->session.track, light_ui_time_letter(ui->time), game_node(ui, &built), ui->view, ui->hud, light_photo_view_ticks(ui->view), text, size,
                                     why, sizeof why);
    free(text);
    if (!ok) {
        app_light_error(a, why);
        return 0;
    }
    ui->error[0] = '\0';
    return 1;
}

int app_light_ab_photo(App *a, int original, unsigned node, char *why, size_t cap)
{
    LightUi *ui = &a->light;
    ui->ab.original = original;
    if (original) {   /* the job's start clears nothing of these, but it copies the track over itself */
        char track[sizeof ui->ab.track];
        snprintf(track, sizeof track, "%s", ui->ab.track);
        return light_photo_start(&ui->ab, a->game, a->export_src.cd, track, ui->ab.letter, node, ui->ab.view, ui->ab.hud, light_photo_view_ticks(ui->ab.view), NULL, 0, why, cap);
    }
    size_t size = 0;
    road_reread(a);
    char *text = kit_reshape_built_text(built_road(ui), light_track_session_text(&ui->session, &size), &size);
    if (text == NULL) return snprintf(why, cap, "out of memory"), 0;
    app_light_masks(a);
    snprintf(ui->ab.masks, sizeof ui->ab.masks, "%s", ui->photo.masks);
    unsigned built = 0;
    const int ok = light_photo_start(&ui->ab, a->game, a->export_src.cd, ui->session.track, light_ui_time_letter(ui->time), game_node(ui, &built), ui->view, ui->hud, light_photo_view_ticks(ui->view), text, size, why, cap);
    free(text);
    return ok;
}

int app_light_poll(App *a, double now)
{
    LightUi *ui = &a->light;
    ui->now = now;
    if (!ui->open || (a->kind != APP_KIND_LIGHT && a->kind != APP_KIND_KIT)) return 0;   /* an own track's Light step has no photo: the track's Drive shows its light */
    if (ui->drive.state == LIGHT_DRIVE_RUNNING) {
        if (light_drive_poll(&ui->drive)) {
            drive_follow(a, now);
            return 0;   /* a drive running is no picture in the making: a headless run does not wait for it, and no photo starts beside it */
        }
        if (ui->drive.state == LIGHT_DRIVE_FAILED && ui->drive.why[0] != '\0') {
            app_light_error(a, ui->drive.why);
            ui->drive.why[0] = '\0';   /* said once */
        } else if (ui->drive.state == LIGHT_DRIVE_ENDED) {
            snprintf(a->status, sizeof a->status, "drive: the game's window was closed");
        }
        ui->photo_serial = ui->edit_serial - 1;   /* the photo is made again now that the game is free */
    }
    if (a->kind == APP_KIND_KIT) return 0;   /* a whole track's Light step drives, it has no photo */
    if (a->ab.light && app_ab_busy(a)) {   /* one game at a time: the window's photo and the comparison wait */
        if (!light_photo_poll(&ui->ab)) app_ab_finished(a);
        return 1;
    }
    if (ui->photo.state == LIGHT_PHOTO_RUNNING && light_photo_poll(&ui->photo)) return 1;
    if (ui->photo.state == LIGHT_PHOTO_FAILED && ui->photo.why[0] != '\0' && strcmp(ui->photo.why, "stopped") != 0) {
        app_light_error(a, ui->photo.why);
        ui->photo.why[0] = '\0';   /* said once */
    }
    if (app_live_retouch(a)) ui->photo_serial = ui->edit_serial;   /* a Retouch has no photo: its Live view shows the track */
    if (ui->session.has_file && ui->edit_serial != ui->photo_serial && now - ui->edit_at >= LIGHT_UI_SETTLE) return app_light_photo(a);
    /* the comparison pictures wait for the window's own photo (one game at a time) and for a change to settle */
    const int waiting = ui->photo.state == LIGHT_PHOTO_RUNNING || ui->edit_serial != ui->photo_serial || now - ui->edit_at < LIGHT_UI_SETTLE;
    app_light_masks(a);
    unsigned built = 0;
    ui->compare.road = built_road(ui);
    return light_compare_poll(&ui->compare, &ui->session, ui->edit_serial, light_ui_time_letter(ui->time), (int)game_node(ui, &built), ui->view, ui->hud, a->game, a->export_src.cd, waiting);
}

int app_light_photo_due(const App *a)
{
    const LightUi *ui = &a->light;
    return a->kind == APP_KIND_LIGHT && !app_live_retouch(a) && ui->open && ui->session.has_file && ui->edit_serial != ui->photo_serial && ui->drive.state != LIGHT_DRIVE_RUNNING;
}

int app_light_here(const App *a)
{
    return a->light.open && (a->kind == APP_KIND_LIGHT || a->kind == APP_KIND_TRACK || a->kind == APP_KIND_KIT);
}
