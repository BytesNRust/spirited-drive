#include "game/viewer/drive_interp.h"
#include "game/viewer/drive_tv.h"

#include "game/race/tv_camera.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"

#include <string.h>

static TvButton button;
static uint32_t smoke_seed;
static TvShot shown = TV_SHOTS_ALL;

static const char *const CHOICE_NAMES[] = { "auto", "pan", "fixed", "heli-side", "heli-front", "classic" };
static const char *const SHOT_NAMES[TV_SHOTS_ALL] = { "pan", "fixed", "heli-side", "heli-front", "bumper", "tail", "heli", "sky", "chase" };

int drive_tv_active(const RaceState *race)
{
    return race->replay != 0 && port_settings_profile() == PROFILE_RESTOMOD;
}

void drive_tv_reset(void)
{
    tv_camera_forget();
    button = (TvButton){ TV_CHOICE_AUTO, 0 };
    shown = TV_SHOTS_ALL;
}

int drive_tv_press(const RaceState *race)
{
    if (!drive_tv_active(race)) return 0;
    const int own = tv_button_press(&button);
    shown = TV_SHOTS_ALL;
    port_log("replay: camera %s\n", CHOICE_NAMES[button.choice]);
    return own;
}

const char *drive_tv_label(const RaceState *race)
{
    return drive_tv_active(race) ? tv_choice_label(button.choice) : NULL;
}

static TriNode node_at(const void *race, int32_t node) { return race_node(race, node); }

static int segment_at(const void *tri, int32_t index, TrackSegment *out)
{
    const Tri *t = tri;
    const int32_t n = (int32_t)t->ring_segments;
    return n > 0 && track_decode_segment(t, (uint32_t)(((index % n) + n) % n), out) == TRI_OK;
}

static int object_at(const void *tri, uint32_t index, TrackObject *out)
{
    const Tri *t = tri;
    if (index >= t->scenery_count) return 0;
    if (track_object(t, index, out) != TRI_OK) out->corner_count = 0;   /* one bad record hides nothing */
    return 1;
}

/* what a replay is watched with just now: the car followed, the shot, and either an original view (`view`) or the
 * television's own camera (`own`); 0 when the race's own camera is watched */
typedef struct {
    Car *car;
    TvShot shot;
    int automatic;
    RaceChase view;
    TvCamera own;
} Watched;

/* how far from the last step's predecessor to it the frame being drawn stands, 0..1 */
static double between = 1;

void drive_tv_between(int32_t alpha) { between = (double)alpha / DRIVE_INTERP_ONE; }

static int watched(const RaceState *race, Watched *w)
{
    if (!drive_tv_active(race) || button.choice == TV_CHOICE_CLASSIC) return 0;
    if (race->viewed < 0 || race->viewed >= RACE_CARS || race->tri == NULL) return 0;
    Car *car = race->cars[race->viewed];
    if (car == NULL) return 0;
    w->car = car;
    /* the car's road node, not the one it is drawn at: the drawing moves that one after the camera is placed */
    const TvGround ground = { segment_at, race->tri, object_at, 1 };
    w->automatic = button.choice == TV_CHOICE_AUTO;
    const int32_t patrol = tv_patrol_of(race, car);
    w->shot = w->automatic ? tv_camera_director(node_at, race, &ground, race->circuit, car->node, patrol > 0) : (TvShot)(button.choice - TV_CHOICE_PAN);
    const TvTarget target = { car->x, car->y, car->z, car->node, tv_company_of((const Car *const *)race->cars, race->racers < RACE_CARS ? race->racers : RACE_CARS, car),
                              patrol };
    const double tick = race->tick - 1 + between;
    if (w->shot >= TV_SHOTS)
        race_chase_settled(race, car, w->shot - TV_SHOT_BUMPER + 1, &w->view);   /* the original's chase rows 1..5 */
    else
        w->own = tv_camera_at(node_at, race, &ground, w->shot, target, tick);
    /* the shot then and the one coming are made ready a little at a time */
    tv_camera_prepare(node_at, race, &ground, w->shot, target, tick);
    if (w->automatic)
        tv_camera_prepare(node_at, race, &ground, tv_camera_director(node_at, race, &ground, race->circuit, car->node + TV_PREPARE_NODES, patrol > 0), target, tick);
    return 1;
}

int drive_tv_camera(const RaceState *race, PortedCamera *cam, DriveTvFrame *frame)
{
    static Watched w;   /* the frame points at its view */
    if (!watched(race, &w)) return 0;
    if (w.shot != shown) {
        shown = w.shot;
        port_log("replay: tv shot %s\n", SHOT_NAMES[w.shot]);
    }
    if (w.shot >= TV_SHOTS) {
        *frame = (DriveTvFrame){ 0, &w.view };
        return 1;
    }
    const TvCamera c = w.own;
    *cam = (PortedCamera){ { c.position[0], c.position[1], c.position[2] }, c.yaw, c.pitch,
                           (int32_t)((uint32_t)c.node & (race->tri->ring_nodes - 1u)), 0 };
    *frame = (DriveTvFrame){ w.automatic ? tv_camera_auto_lens(w.shot, &c) : c.fov, NULL };
    return 1;
}

void drive_tv_listen(RaceState *race)
{
    RaceListener *ear = &race->port_listener;
    Watched w;
    ear->on = 0, ear->tv = 0;
    if (!watched(race, &w)) return;
    ear->on = 1;
    if (w.shot >= TV_SHOTS) {   /* an original view: the original's rules, from the point it sees from */
        memcpy(ear->position, w.view.position, sizeof ear->position);
        ear->heading = w.view.angles[1], ear->node = w.view.node, ear->kind = w.view.kind;
        return;
    }
    ear->tv = 1;
    memcpy(ear->position, w.own.position, sizeof ear->position);
    ear->heading = w.own.yaw, ear->node = (int32_t)((uint32_t)w.own.node & (race->tri->ring_nodes - 1u)), ear->kind = 2;
}

void drive_tv_frame(int32_t tick) { smoke_seed = (uint32_t)tick * 2654435761u + 1u; }

int32_t drive_tv_rand(int32_t n)
{
    smoke_seed = smoke_seed * 1103515245u + 12345u;
    return n > 0 ? (int32_t)((smoke_seed >> 16) % (uint32_t)n) : 0;
}
