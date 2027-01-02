#include "viewer/live_run.h"

#include "game/race/ai_lanes.h"
#include "game/race/car_load.h"
#include "game/race/race_chase.h"
#include "game/race/race_sound.h"
#include "game/sys/fixed_math.h"
#include "game/sys/rigid_math.h"
#include "live/live_frame.h"
#include "live/live_shm.h"
#include "live/live_wire.h"
#include "sys/port_log.h"
#include "sys/port_settings.h"
#include "viewer/drive_light.h"
#include "viewer/drive_session.h"
#include "viewer/drive_shade.h"
#include "viewer/ported_view.h"
#include "viewer/drive_run_private.h"
#include "viewer/view_pick.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

static const char *wanted;

void live_run_wanted(const char *shm_name) { wanted = shm_name; }
const char *live_run_name(void) { return wanted; }

static int car_hidden, lamps_off;

int live_run_car_hidden(void) { return car_hidden; }
int live_run_headlights_off(void) { return car_hidden || lamps_off; }

typedef struct {
    Track *t;
    uint8_t *pixels;
    uint8_t *tri_bytes;   /* the last LIVE_TRI's, which t->tri reads */
    int32_t node, lane, turn;   /* where the car stands (LIVE_CHASE, LIVE_CAR), the node < 0 none yet: the node followed */
    int free_camera;      /* LIVE_CAM's `cam` shows, not the followed node */
    int32_t cam[5];       /* x, y, z, yaw, pitch */
    int follow_camera, follow_ring;   /* the race's own, which a free camera sets */
    RaceChase start;                  /* the camera as the race set it up, and its views' rows: each placing starts from them, */
    ChaseKind rows[CHASE_KINDS];      /* the views move their own rows as they glide */
    void *frame;
    uint32_t frames;
    int width, height;   /* the last frame's */
    int view, car_shown; /* LIVE_LOOK's */
} Live;

enum { LIVE_CAMERA_KIND = 1, VIEW_SETTLE_TICKS = 128, HALF_VERGE = 0x1000 };   /* a verge is in 1/8 metres: half of one in 16.16 */
/* LIVE_LOOK's views: the race's own first, then the game's other camera kinds */
static const int32_t VIEW_KINDS[LIVE_VIEWS] = { LIVE_CAMERA_KIND, 2, 3, 4, 5, 0 };

/* the view drawn as the headless screenshot draws it, into the shared frame */
static int draw(Live *live)
{
    render_drive(live->t, live->pixels);
    int width;
    const uint8_t *const shown = drive_output(live->pixels, &width);
    ViewerImage im;
    drive_compose_image(shown, width, live->t->art.palette, &im);
    uint8_t *const rgb = live_frame_begin(live->frame, im.width, im.height);
    if (rgb == NULL) return 0;
    track_viewer_image_rgb(&im, 0, im.width * im.height, rgb);
    live_frame_publish(live->frame);
    live->width = im.width, live->height = im.height;
    printf("live:frame %u\n", (unsigned)++live->frames);
    fflush(stdout);
    return 1;
}

/* the renderer's way for a camera that may look anywhere (the 360 camera's: the road behind the node is drawn too), or the race's own. The segments kept are
 * another number of them: the track is bound again */
static void look_anywhere(Live *live, int on)
{
    RaceState *const race = &drive_sim.race;
    if (live->free_camera == on) return;
    live->free_camera = on;
    race->port_follow_camera = on || live->follow_camera;
    race->port_follow_ring = on || live->follow_ring;
    ported_view_forget_track();
}

/* the node of the road nearest to a point on the ground */
static int32_t nearest_node(const Tri *tri, int32_t x, int32_t z)
{
    int32_t best = 0;
    double least = -1;
    for (uint32_t n = 0; n < tri->node_count; n++) {
        TriNode at;
        if (tri_node(tri, n, &at) != TRI_OK) continue;
        const double dx = (double)at.position.x - x, dz = (double)at.position.z - z, far = dx * dx + dz * dz;
        if (least < 0 || far < least) best = (int32_t)n, least = far;
    }
    return best;
}

/* the car in the frame, after the camera is placed: a race that never ticks lists none to draw and keeps the rows of its start */
static void list_car(const Live *live)
{
    RaceState *const race = &drive_sim.race;
    race->drawn_count = 0;
    if (!live->car_shown || race->cars[0] == NULL) return;
    race->drawn[0] = race->cars[0];
    race->drawn_count = 1;
    car_keep_draw_state(race->cars[0]);
    uint8_t behind[MIRROR_CAR_ROWS];
    ported_view_frame_rows(behind);
}

/* the car on its node of the road, `lane` (16.16 metres, right positive) off the middle of the carriageway: the nodes' own line can be its edge (CY's), so the verges tell the middle */
static int seat_car(Live *live)
{
    RaceState *const race = &drive_sim.race;
    Car *const car = race->cars[0];
    if (live->node < 0 || car == NULL || race->tri == NULL || race->tri->node_count == 0) return 0;
    const int32_t node = live->node < (int32_t)race->tri->node_count ? live->node : (int32_t)race->tri->node_count - 1;
    const uint32_t seed = race->random_seed, last = race->random_last, mul = race->random_mul;
    race_random_seed(race, 1);   /* the placing jitters the car by the race's random: the same draw every time, so a node is always the same picture */
    place_car(car, race, (double)node);
    const TriNode at = race_node(race, node);
    car->ai_target_lateral = live->lane + ((int32_t)at.right_verge - (int32_t)at.left_verge) * HALF_VERGE;
    race_random_seed(race, 1);
    ai_snap_to_road(car, race);
    race->random_seed = seed, race->random_last = last, race->random_mul = mul;
    return 1;
}

/* the car turned where it stands, once the camera that follows it is placed: the camera keeps to the road */
static void turn_car(const Live *live)
{
    Car *const car = drive_sim.race.cars[0];
    if (car == NULL || live->turn == 0) return;
    int32_t turn[9];
    rm_turn_y(turn, live->turn);
    rm_mul(car->matrix, turn, car->matrix);
    car->yaw = (int32_t)((uint32_t)fx_atan2(car->matrix[6], car->matrix[8]) << 8);   /* as place_car */
}

/* where the car stands, told to Studio */
static void tell_car(void)
{
    const Car *const car = drive_sim.race.cars[0];
    if (car == NULL) return;
    printf("live:car %d %d %d %d\n", (int)car->model, (int)car->x, (int)car->z, (int)(((uint32_t)fx_atan2(car->matrix[6], car->matrix[8]) << 8) & 0xffffff));
    fflush(stdout);
}

/* LIVE_CAM's camera, where Studio put it */
static void place_camera(Live *live)
{
    RaceState *const race = &drive_sim.race;
    look_anywhere(live, 1);
    if (seat_car(live)) turn_car(live);   /* each time: a road sent since can have moved under it */
    for (int i = 0; i < 3; i++) race->chase.position[i] = live->cam[i];
    race->chase.angles[1] = (int32_t)((uint32_t)live->cam[3] & 0xffffff);
    race->chase.angles[0] = (int32_t)((uint32_t)live->cam[4] & 0xffffff);
    race->chase.angles[2] = 0;
    race->chase.node = nearest_node(&live->t->tri, live->cam[0], live->cam[2]);
    ported_view_stream(&live->t->tri, &live->t->art, race->chase.node);
    list_car(live);
}

/* the car and its camera at the followed node of the road */
static void chase(Live *live)
{
    RaceState *const race = &drive_sim.race;
    if (!seat_car(live)) return;
    Car *const car = race->cars[0];
    look_anywhere(live, 0);
    race->chase = live->start;
    memcpy(race->chase_kinds, live->rows, sizeof race->chase_kinds);
    race->chase.car = NULL;
    race_chase_follow(race, &race->chase, car, VIEW_KINDS[live->view]);
    if (live->view != 0)   /* the outside views glide to their place: the picture is where they end */
        for (int i = 0; i < VIEW_SETTLE_TICKS; i++) race_chase_tick(race, &race->chase);
    turn_car(live);
    ported_view_stream(&live->t->tri, &live->t->art, chase_camera(&race->chase, live->t->tri.ring_nodes).node);
    list_car(live);
}

/* the track Studio is editing, over the one loaded; the light keeps its rows until LIVE_SETTLE, and is off when the nodes are not those it was made for. 1 taken; 0 a file
 * that is no track (answered, the view stays); -1 without memory */
static int take_tri(Live *live, const uint8_t *data, size_t size)
{
    uint8_t *const bytes = malloc(size > 0 ? size : 1);
    if (bytes == NULL) return -1;
    memcpy(bytes, data, size);
    Tri tri;
    if (tri_open(&tri, bytes, size) != TRI_OK) {
        free(bytes);
        printf("live:error tri\n");
        fflush(stdout);
        return 0;
    }
    Track *const t = live->t;
    if (tri.node_count != t->tri.node_count) ported_view_set_light(NULL, NULL);
    drive_shade_track_replaced();
    t->tri = tri;   /* in place: the race and the made light hold its address */
    if (t->tri_plain_file != NULL) t->tri_plain = tri;
    free(live->tri_bytes);
    live->tri_bytes = bytes;
    ported_view_forget_track();    /* the segments cached hold the old track (their address is the same) */
    ported_view_light_changed();
    if (live->free_camera) place_camera(live);
    else chase(live);
    return 1;
}

/* the light was made again: the tunnels' lighter textures too (the file's lines go by the time, and a track sent anew has the painted ones) */
static void shade_again(Live *live)
{
    drive_light_shade_art(&live->t->art, &live->t->tri);
    ported_view_forget_track();
}

/* what is under the pixel (x, y): a frame is drawn with the aim there */
static int pick(Live *live, int x, int y)
{
    view_pick_set(1);   /* on for this frame only: the draw paths work no id out otherwise (and the first frame composed turns the light editor's aim off) */
    view_pick_pointer(x, y, live->width, live->height);
    if (!draw(live)) return 0;
    ViewPickId id;
    view_pick_found_id(&id);
    printf("live:pick %d %d %d %d\n", (int)id.kind, (int)id.node, (int)id.column, (int)id.object);
    fflush(stdout);
    view_pick_pointer(0, 0, 0, 0);
    view_pick_set(0);
    return 1;
}

/* every command in the stream; 1 to go on, 0 to leave (QUIT), -1 on a fault */
static int commands(Live *live, LiveStream *stream)
{
    LiveCommand c;
    int got, moved = 0;
    while ((got = live_stream_next(stream, &c)) == 1) {
        switch (c.type) {
        case LIVE_CHASE:
            live->node = c.v[0] > 0 ? c.v[0] : 0, live->lane = c.v[1];
            chase(live), tell_car(), moved = 1;
            break;
        case LIVE_CAR:
            live->node = c.v[0] > 0 ? c.v[0] : 0, live->lane = c.v[1], live->turn = c.v[2];
            if (live->free_camera) place_camera(live);
            else chase(live);
            tell_car(), moved = 1;
            break;
        case LIVE_LOOK:
            live->view = (int)((uint32_t)c.v[0] % LIVE_VIEWS);
            live->car_shown = c.v[1] != 0;
            car_hidden = !live->car_shown;
            lamps_off = c.v[2] != 0;
            if (live->free_camera) place_camera(live);
            else chase(live);
            moved = 1;
            break;
        case LIVE_CAM:
            memcpy(live->cam, c.v, sizeof live->cam);
            place_camera(live), moved = 1;
            break;
        case LIVE_TRI:
            {
                const int took = take_tri(live, c.data, c.size);
                if (took < 0) return -1;
                moved |= took;
            }
            break;
        case LIVE_SETTLE:
            drive_light_reload(), shade_again(live), moved = 1;
            break;
        case LIVE_LIGHT:
            if (drive_light_set_text(c.data, c.size)) shade_again(live), moved = 1;
            else {
                printf("live:error light\n");
                fflush(stdout);
            }
            break;
        case LIVE_TOD:
            drive_relight(c.v[0] >= LIGHT_TIME_DAY && c.v[0] <= LIGHT_TIME_NIGHT ? c.v[0] : LIGHT_TIME_DAY), shade_again(live), moved = 1;
            break;
        case LIVE_PICK:   /* of the view as the commands before it left it */
            if (!pick(live, c.v[0], c.v[1])) return -1;
            moved = 0;
            break;
        case LIVE_AT:   /* where a node of the road is: Studio's free camera looks at it */
            {
                TriNode at;
                if (c.v[0] >= 0 && tri_node(&live->t->tri, (uint32_t)c.v[0], &at) == TRI_OK) {
                    printf("live:at %d %d %d %d %d\n", (int)c.v[0], (int)at.position.x, (int)at.position.y, (int)at.position.z, (int)at.orientation);
                    fflush(stdout);
                }
            }
            break;
        case LIVE_QUIT:
            return 0;
        default:
            printf("live:unsupported %d\n", (int)c.type);
            fflush(stdout);
        }
    }
    if (got < 0) return -1;
    return !moved || draw(live) ? 1 : -1;   /* one frame for the whole burst */
}

static long read_input(uint8_t *buf, unsigned cap)
{
#ifdef _WIN32
    return _read(0, buf, cap);
#else
    return (long)read(0, buf, cap);
#endif
}

int live_run(Track *t, uint8_t *pixels)
{
    LiveShm shm;
    if (!live_shm_open(&shm, wanted, live_frame_bytes())) {
        port_log("live: no shared frame %s\n", wanted);
        return 0;
    }
#ifdef _WIN32
    _setmode(0, _O_BINARY);
#endif
    car_hidden = 1;
    ported_view_set_full(1);   /* every node has its row and light, whatever the camera is at: what is edited is what is seen */
    Live live = { .t = t, .pixels = pixels, .frame = shm.data, .node = -1 };
    drive_wide_picture_only(LIVE_FRAME_W, LIVE_FRAME_H);   /* the picture is of the track: no HUD over it, the whole frame drawn, at a scale the shared block holds */
    drive_wide_size(port_screen_width(SCREEN_16_9));   /* the picture is 16:9, whatever the player's format */
    start_at_node(&drive_sim.race);
    /* the camera kind that fills the frame down to the road under it, also at the road's first node: others leave a flat strip there, or for the car's dash */
    race_chase_follow(&drive_sim.race, &drive_sim.race.chase, drive_sim.race.cars[0], LIVE_CAMERA_KIND);
    live.follow_camera = drive_sim.race.port_follow_camera, live.follow_ring = drive_sim.race.port_follow_ring;
    live.start = drive_sim.race.chase;
    memcpy(live.rows, drive_sim.race.chase_kinds, sizeof live.rows);
    printf("live:nodes %u\n", (unsigned)drive_sim.race.tri->node_count);
    fflush(stdout);
    LiveStream stream = { 0 };
    if (drive_sim.race.cars[0] != NULL) live.node = drive_sim.race.cars[0]->node, live.lane = 0;
    chase(&live);   /* the first picture is placed as every followed node's: on the road, the camera settled */
    tell_car();
    int state = draw(&live) ? 1 : -1;
    uint8_t buf[65536];
    while (state > 0) {
        const long n = read_input(buf, sizeof buf);
        if (n <= 0) break;   /* Studio is gone */
        state = live_stream_feed(&stream, buf, (size_t)n) ? commands(&live, &stream) : -1;
    }
    live_stream_free(&stream);
    live_shm_close(&shm);
    free(live.tri_bytes);
    ported_view_set_full(0);
    return state >= 0;
}
