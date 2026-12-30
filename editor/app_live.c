/* The Live view of the open track (app.h): the session (live_view.h) fed with what the person edits. */
#include "live/live_wire.h"
#include "app.h"
#include "app_kit_track_psd.h"
#include "app_light.h"
#include "build.h"
#include "formats/track_piece.h"
#include "car_race.h"
#include "game/race/view_pick_id.h"
#include "game/sys/port_settings.h"
#include "kit_unsaved.h"
#include "mask_edit.h"
#include "studio/track_kit.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef environ   /* MinGW's is a macro of <stdlib.h> */
extern char **environ;
#endif

static unsigned long long mix(unsigned long long h, const void *data, size_t size)
{
    const unsigned char *const p = data;
    for (size_t i = 0; i < size; ++i) h = (h ^ p[i]) * 1099511628211ull;   /* FNV-1a */
    return h;
}

/* what the road is made of: equal hashes, no road to make (a struct's padding can only make one that live_view_road then finds equal) */
static unsigned long long trace_hash(const Trace *t)
{
    unsigned long long h = 14695981039346656037ull;
    h = mix(h, &t->count, sizeof t->count), h = mix(h, &t->width, sizeof t->width), h = mix(h, &t->closed, sizeof t->closed);
    h = mix(h, t->points, (size_t)t->count * sizeof *t->points);
    h = mix(h, t->keys, (size_t)t->key_count * sizeof *t->keys);
    return mix(h, t->scenery, (size_t)t->scenery_count * sizeof *t->scenery);
}

static const int GAME_TIME[LIGHT_UI_TIMES] = { LIGHT_TIME_DAWN, LIGHT_TIME_DAY, LIGHT_TIME_DUSK, LIGHT_TIME_NIGHT };

#define LIVE_ART_QUIET 1.0   /* seconds without a change before the view starts again */

static void live_again(App *a) { (void)app_live_start(a); }

/* the Track light window's own time; another chosen there (the Light step of this track) is the view's too */
static void take_window_time(App *a)
{
    if (a->light.open && a->light.time >= 0 && a->light.time < LIGHT_UI_TIMES && a->light.time + 1 != a->live_light_time) {
        a->live_light_time = a->light.time + 1;
        a->live_conditions.time = GAME_TIME[a->light.time];
    }
}

static unsigned rows_key(const LiveView *v) { return v->lights * 8u + (unsigned)v->sent_time + 1u; }

int app_live_rows_due(const App *a) { return app_live_retouch(a) && (a->live.time != a->live.sent_time || rows_key(&a->live) != a->live_rows_key); }

/* the rows the game made for the light it has drawn: the band's and the Rows tab's values; read once for each light and time */
static void take_rows(App *a)
{
    const LiveView *v = &a->live;
    if (v->state != LIVE_VIEW_RUNNING || v->client.frames == 0 || live_view_light_pending(v) || live_client_busy(&v->client) || v->time != v->sent_time) return;
    const unsigned key = rows_key(v);
    if (key == a->live_rows_key) return;
    for (int t = 0; t < LIGHT_UI_TIMES; ++t)
        if (GAME_TIME[t] == v->sent_time && light_photo_keep_rows(&a->light.photo, a->light.session.track, light_ui_time_letter(t), a->light.session.file.nodes, v->rows)) {
            a->live_rows_key = key;
            ++a->light.photo.serial;   /* what is drawn from the rows is made again */
        }
}

void app_live_auto(App *a)
{
    if (!app_live_retouch(a)) a->live_auto = 0;
    else if (!a->live_auto && !a->tmasks_making && app_game_found(a) && a->export_src.cd[0] != '\0' && a->light.session.has_file) a->live_auto = 1, (void)app_live_start(a);
}

int app_live_retouch(const App *a) { return a->kind == APP_KIND_LIGHT && a->original_dir[0] != '\0' && a->light.open; }

/* the project the view belongs to: a Retouch has its own folder */
static const char *live_project(const App *a) { return app_live_retouch(a) ? a->original_dir : a->dir; }

int app_live_start(App *a)
{
    char why[APP_MSG];
    app_live_stop(a);
    const int own = a->kind == APP_KIND_TRACK;   /* a track drawn here: its road is made as it is edited; a whole or an imported one is shown as built */
    const int retouch = app_live_retouch(a);
    if (!own && !retouch && a->kind != APP_KIND_KIT && a->kind != APP_KIND_IMPORT) return 0;
    const char *const id = own ? a->project.id : retouch ? a->light.session.track : a->kit_info.id;
    if (!app_check_game(a)) return a->settings_dialog = 1, 0;
    if (!car_race_piece_id_ok(id)) return snprintf(a->status, sizeof a->status, "live view: the id %s has more than letters, digits, - and _", id), 0;
    if (a->export_src.cd[0] == '\0') return snprintf(a->status, sizeof a->status, "live view: the game's files were not found (start the editor with --cd DIR)"), 0;
    const int b = retouch ? APP_BUILT : app_build_async(a, live_again);
    if (b != APP_BUILT) return b == APP_BUILD_STARTED;
    if (own) {
        a->live_art_count = build_scenery_pictures(&a->project, a->dir, a->live_art, TRACK_SCENERY_OWN_MAX, why, sizeof why);
        if (a->live_art_count < 0) a->live_art_count = 0;
    }
    const int stage = a->kind == APP_KIND_KIT && a->kit_plan != NULL ? a->kit_plan->stage : 0;
    if (!live_view_start(&a->live, a->game, a->export_src.cd, retouch ? NULL : a->zip, id, stage, environ, why, sizeof why)) {
        snprintf(a->status, sizeof a->status, "live view: %s", why);
        return 0;
    }
    if (retouch) snprintf(a->live.masks_from, sizeof a->live.masks_from, "%s/art-generated/track_masks", a->original_dir);
    if (strcmp(a->live_dir, live_project(a)) != 0) a->live_along = 0;   /* another track: from its start */
    snprintf(a->live_dir, sizeof a->live_dir, "%s", live_project(a));
    a->live_stage = stage > 0 ? stage - 1 : 0;   /* as light.stage counts */
    ++a->live_starts;
    if (!a->live_repaint) a->live_light_time = 0;   /* a start for the night keeps the time chosen */
    a->live_light_serial = a->light.edit_serial - 1, a->live_rows_key = 0;   /* the window's time and light go to the new game */
    a->live_road = own ? trace_hash(&a->trace) : a->kind == APP_KIND_KIT ? kit_unsaved_changes() : 0;
    a->live_node = -1;
    a->live_at_asked = -1;
    const ExportCar *const car = car_race_menu_car(a->live_car);
    a->live.car = car != NULL ? car->model : 0;   /* --live takes the car's model, not the menu's number */
    take_window_time(a);
    a->live.conditions = a->live_conditions;
    a->live_repaint = 0;
    a->live_look_sent = 0;
    memset(a->live_car_sent, 0, sizeof a->live_car_sent);
    return 1;
}

void app_live_stop(App *a)
{
    live_view_stop(&a->live);
    a->live_frames = a->live_asked = a->live_picked = 0;
    a->live_chased = 0;
    a->live_art_dirty = 0;
    a->live_restart_at = 0;
    if (!a->live_keep) a->live_picture = 0;
    if (!a->live_repaint) a->live_free = 0;
}

void app_live_art_changed(App *a)
{
    if (a->live.state != LIVE_VIEW_OFF) a->live_art_dirty = 1;
}

/* the view again with the pictures as they are now: the old one stays up while the track is built, and on a build that refuses */
static void live_restart(App *a)
{
    if (a->live.state == LIVE_VIEW_OFF) return;
    if (!app_live_retouch(a) && app_build_async(a, live_restart) != APP_BUILT) return;
    a->live_keep = a->live_repaint = 1;
    app_live_start(a);
    a->live_keep = a->live_repaint = 0;
}

#define HEADING_RADIANS (6.28318530717958647692 / 16384.0)   /* the generator's headings are 0x4000 a turn */

void app_live_pick(App *a, int x, int y)
{
    if (a->live.state == LIVE_VIEW_RUNNING && live_client_pick(&a->live.client, x, y)) ++a->live_asked;
}

/* the node the camera is at: the selected one of a track drawn here, the slider's of a whole or imported one */
static int live_node_of(const App *a) { return a->kind != APP_KIND_TRACK ? a->live_along : a->road_made && a->node >= 0 ? a->node : 0; }

/* where `node` is and the road's heading there: from the road made here, or for a whole or imported track as the game answered; 0 when not known (yet) */
static int node_place(const App *a, int node, int32_t pos[3], int *heading)
{
    if (a->kind != APP_KIND_TRACK) {
        if (a->live.client.at_node != node) return 0;
        memcpy(pos, a->live.client.at_pos, 3 * sizeof *pos), *heading = a->live.client.at_heading;
        return 1;
    }
    if (!a->road_made || node >= a->node_count) return 0;
    memcpy(pos, a->nodes[node].position, 3 * sizeof *pos), *heading = a->nodes[node].heading;
    return 1;
}

/* the orbit starts behind the selected node, looking down the road */
static int free_camera(App *a)
{
    int32_t pos[3];
    int heading;
    if (a->live.state != LIVE_VIEW_RUNNING) return 0;
    if (!a->live_free) {
        if (!node_place(a, live_node_of(a), pos, &heading)) return 0;
        live_orbit_start(&a->live_orbit, heading * HEADING_RADIANS);
        a->live_orbit_node = live_node_of(a);
        a->live_free = 1;
        a->live_node = -1;   /* the next follow sends the chase again */
        memset(a->live_cam, 0, sizeof a->live_cam);
    }
    return 1;
}

/* a mirrored picture has the road's right on its left: what goes sideways on the screen goes the other way on the road */
static int sideways(const App *a) { return a->live.conditions.mirror ? -1 : 1; }

void app_live_turn(App *a, double dx, double dy)
{
    if (free_camera(a)) live_orbit_turn(&a->live_orbit, sideways(a) * dx, dy);
}

void app_live_pan(App *a, double dx, double dy)
{
    if (free_camera(a)) live_orbit_pan(&a->live_orbit, sideways(a) * dx, dy);
}

void app_live_lift(App *a, double dy)
{
    if (free_camera(a)) live_orbit_lift(&a->live_orbit, dy);
}

void app_live_zoom(App *a, double notches)
{
    if (free_camera(a)) live_orbit_zoom(&a->live_orbit, notches);
}

/* whether the open road closes on itself */
static int live_closed(const App *a)
{
    if (a->kind == APP_KIND_TRACK) return a->trace.closed;
    if (app_live_retouch(a)) return strncmp(a->light.session.track, "TR", 2) == 0;   /* the CD's circuits are TR1..TR7 */
    return app_kit_circuit(a);
}

void app_live_rail(App *a, float delta)
{
    const int count = a->kind != APP_KIND_TRACK ? a->live.client.nodes : a->road_made ? a->node_count : 0;
    if (a->live.state != LIVE_VIEW_RUNNING || count < 2) return;
    const int steps = mask_edit_wheel_steps(&a->live_rail_wheel, delta);
    if (steps == 0) return;
    if (a->live_free) app_live_follow(a);
    a->live_across = a->live_turn = 0.0f;
    int node = live_node_of(a) + steps;
    if (live_closed(a)) node = (node % count + count) % count;
    else node = node < 0 ? 0 : node >= count ? count - 1 : node;
    if (a->kind == APP_KIND_TRACK) app_select_node(a, node);
    else if (app_live_retouch(a)) app_light_set_node(a, node), a->live_along = a->light.node;
    else a->live_along = node;
}

void app_live_camera(App *a)
{
    a->live_view = (a->live_view + 1) % LIVE_VIEWS;
    app_live_follow(a);
}

void app_live_car(App *a, int car)
{
    a->live_car = car;
    app_live_start(a);
}

void app_live_conditions(App *a, const LiveConditions *c)
{
    const LiveConditions was = a->live_conditions;
    a->live_conditions = *c;
    if (a->live.state != LIVE_VIEW_OFF && (c->weather != was.weather || c->mirror != was.mirror || c->rally != was.rally)) app_live_start(a);
}

void app_live_follow(App *a)
{
    if (a->live_free) a->live_node = -1;   /* the game's picture is the free camera's: the chase is sent again */
    a->live_free = 0;
}

/* a clone's road as its files are now, to the running game: the frames go on, nothing restarts. A road that does not build keeps the last one shown */
static void kit_road_now(App *a, double now)
{
    a->live_road = kit_unsaved_changes();
    uint8_t *tri = NULL;
    size_t size = 0;
    ExchangeError err = { { 0 } };
    const int rally = a->live_conditions.rally && app_kit_circuit(a);   /* a circuit's rally road is its stage 2 */
    if (!(rally && track_kit_road_built(a->dir, TRACK_PIECE_RALLY_STAGE, &tri, &size, &err)) && !track_kit_road_built(a->dir, a->live_stage + 1, &tri, &size, &err)) {
        snprintf(a->status, sizeof a->status, "live view: %s", err.message);
        return;
    }
    live_view_road(&a->live, tri, size, now);
    a->live_at_asked = -1;                                   /* where the node is may have moved */
    a->live_light_serial = a->light.edit_serial - 1;         /* a cut or repeat numbers the light's nodes anew */
}

int app_live_poll(App *a, double now)
{
    if (a->live.state == LIVE_VIEW_OFF) return 0;
    const int own = a->kind == APP_KIND_TRACK;
    const int retouch = app_live_retouch(a);
    if ((!own && !retouch && a->kind != APP_KIND_KIT && a->kind != APP_KIND_IMPORT) || strcmp(a->live_dir, live_project(a)) != 0) return app_live_stop(a), 0;
    if (a->live_art_dirty) a->live_art_dirty = 0, a->live_restart_at = now + LIVE_ART_QUIET;   /* several saves in a row: one start */
    if (a->live_restart_at > 0 && now >= a->live_restart_at && a->build_again == NULL && !a->tmasks_making && !app_kit_track_psd_working()) {
        a->live_restart_at = 0;
        live_restart(a);
        return 1;
    }
    if (a->kind == APP_KIND_KIT && kit_unsaved_changes() != a->live_road) kit_road_now(a, now);
    const unsigned long long road = own ? trace_hash(&a->trace) : a->live_road;
    if (road != a->live_road && a->road_made) {   /* a trace that makes no road keeps the last one shown */
        uint8_t *tri = NULL;
        size_t len = 0;
        char why[APP_MSG];
        a->live_road = road;
        if (build_road_tri(&a->trace, a->live_art, a->live_art_count, &tri, &len, why, sizeof why)) live_view_road(&a->live, tri, len, now);
    }
    take_window_time(a);
    /* the lamps' bulbs and the lit windows are painted into the textures as the game loads: to the night or from it, it starts again */
    if (a->live.state != LIVE_VIEW_FAILED && (a->live_conditions.time == LIGHT_TIME_NIGHT) != (a->live.conditions.time == LIGHT_TIME_NIGHT)) {
        a->live_repaint = 1;
        (void)app_live_start(a);
        return 1;
    }
    live_view_time(&a->live, a->live_conditions.time);
    /* the light being edited goes to the game without a Save; a whole track's is one stage's, so only to that stage's view */
    if (a->light.open && a->light.session.has_file && (a->kind != APP_KIND_KIT || a->light.stage == a->live_stage) && a->light.edit_serial != a->live_light_serial) {
        size_t size = 0;
        char *const text = app_light_game_text(a, &size);
        if (text != NULL) live_view_light(&a->live, text, size), a->live_light_serial = a->light.edit_serial;
    }
    if (retouch) a->live_along = a->light.node;   /* the band and the view look at one node */
    const unsigned frames = a->live.client.frames;
    const unsigned road_sent = a->live.sent + a->live.settled;
    live_view_poll(&a->live, now);
    if (a->live.sent + a->live.settled != road_sent) a->live_chased = a->live.client.frames;   /* live-wait: the edit is seen only in a later picture */
    if (retouch) take_rows(a);
    if (a->live.state == LIVE_VIEW_RUNNING) {
        if (a->live.client.picks != a->live_picked) {   /* the answer to a click: the road, a fence or an object, all on a node; sky and ground past them select nothing */
            a->live_picked = a->live.client.picks;
            if (a->live.client.pick_kind != VIEW_PICK_ID_NONE) {
                if (own) app_select_node(a, a->live.client.pick_node);
                else if (retouch) app_light_set_node(a, a->live.client.pick_node), a->live_along = a->light.node;
                else a->live_along = a->live.client.pick_node;
            }
        }
        if (!own && a->live.client.nodes > 0 && a->live_along >= a->live.client.nodes) a->live_along = a->live.client.nodes - 1;   /* a cut made the road shorter */
        const int node = live_node_of(a);
        int32_t pos[3];
        int heading;
        if (!own && node != a->live_at_asked && live_client_at(&a->live.client, node)) a->live_at_asked = node;
        const int look = a->live_view * 4 + a->live_car_shown * 2 + a->live_headlights_off;
        if (look != a->live_look_sent && live_client_look(&a->live.client, a->live_view, a->live_car_shown, a->live_headlights_off)) a->live_look_sent = look, a->live_chased = a->live.client.frames;
        /* the car stands at the selected point whatever the camera: a chase takes it there too, but not its turn */
        const int32_t car[3] = { node, (int32_t)lround(sideways(a) * a->live_across * 65536.0), (int32_t)lround(sideways(a) * a->live_turn * (0x1000000 / 360.0)) };
        if (!a->live_free && node != a->live_node && live_client_chase(&a->live.client, node, car[1])) {
            a->live_node = node, a->live_chased = a->live.client.frames;
            a->live_car_sent[0] = car[0], a->live_car_sent[1] = car[1];
        }
        if (memcmp(car, a->live_car_sent, sizeof car) != 0 && live_client_car(&a->live.client, car[0], car[1], car[2])) {
            memcpy(a->live_car_sent, car, sizeof car);
            a->live_chased = a->live.client.frames;
        }
        if (a->live_free && node_place(a, node, pos, &heading)) {
            if (node != a->live_orbit_node) {   /* another point selected: it is what the camera looks at */
                a->live_orbit.shift_x = a->live_orbit.shift_y = a->live_orbit.shift_z = 0;
                a->live_orbit_node = node;
            }
            int32_t cam[5];
            live_orbit_camera(&a->live_orbit, pos, cam);
            if ((node != a->live_node || memcmp(cam, a->live_cam, sizeof cam) != 0) && live_client_cam(&a->live.client, cam[0], cam[1], cam[2], cam[3], cam[4])) {
                a->live_node = node;
                memcpy(a->live_cam, cam, sizeof cam);
                a->live_chased = a->live.client.frames;   /* live-wait: the picture of this camera is a later one */
            }
        }
    }
    const int fresh = a->live.client.frames != frames || a->live.client.frames != a->live_frames;
    a->live_frames = a->live.client.frames;
    return a->live.state == LIVE_VIEW_INSTALLING || a->live.waiting || live_view_light_pending(&a->live) || a->live.stale || a->live_restart_at > 0 || a->live_asked != a->live_picked || fresh;
}
