#include "viewer/live_run.h"

#include "game/race/ai_lanes.h"
#include "game/race/race_chase.h"
#include "game/race/race_sound.h"
#include "live/live_frame.h"
#include "live/live_shm.h"
#include "live/live_wire.h"
#include "sys/port_log.h"
#include "viewer/drive_light.h"
#include "viewer/drive_session.h"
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

typedef struct {
    Track *t;
    uint8_t *pixels;
    uint8_t *tri_bytes;   /* the last LIVE_TRI's, which t->tri reads */
    int32_t node, lane;   /* the node followed (LIVE_CHASE), < 0 none yet */
    RaceChase start;                  /* the camera as the race set it up, and its views' rows: each placing starts from them, */
    ChaseKind rows[CHASE_KINDS];      /* the views move their own rows as they glide */
    void *frame;
    uint32_t frames;
    int width, height;   /* the last frame's */
} Live;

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

/* the car and its camera at the followed node of the road, `lane` (16.16 metres, right positive) off its middle */
static void chase(const Live *live)
{
    RaceState *const race = &drive_sim.race;
    if (live->node < 0 || race->cars[0] == NULL || race->tri == NULL || race->tri->node_count == 0) return;
    Car *const car = race->cars[0];
    const uint32_t seed = race->random_seed, last = race->random_last, mul = race->random_mul;
    race_random_seed(race, 1);   /* the placing jitters the car by the race's random: the same draw every time, so a node is always the same picture */
    place_car(car, race, (double)(live->node < (int32_t)race->tri->node_count ? live->node : (int32_t)race->tri->node_count - 1));
    car->ai_target_lateral = live->lane;
    race_random_seed(race, 1);
    ai_snap_to_road(car, race);
    race->random_seed = seed, race->random_last = last, race->random_mul = mul;
    race->chase = live->start;
    memcpy(race->chase_kinds, live->rows, sizeof race->chase_kinds);
    race->chase.car = NULL;
    race_chase_follow(race, &race->chase, car, race->chase.kind);
    ported_view_stream(&live->t->tri, &live->t->art, chase_camera(&race->chase, live->t->tri.ring_nodes).node);
}

/* the track Studio is editing, over the one loaded; the light keeps its rows until LIVE_SETTLE, and is off when the nodes are not those it was made for. 0 without
 * memory; a file that is no track is answered and ignored */
static int take_tri(Live *live, const uint8_t *data, size_t size)
{
    uint8_t *const bytes = malloc(size > 0 ? size : 1);
    if (bytes == NULL) return 0;
    memcpy(bytes, data, size);
    Tri tri;
    if (tri_open(&tri, bytes, size) != TRI_OK) {
        free(bytes);
        printf("live:error tri\n");
        fflush(stdout);
        return 1;
    }
    Track *const t = live->t;
    if (tri.node_count != t->tri.node_count) ported_view_set_light(NULL, NULL);
    t->tri = tri;   /* in place: the race and the made light hold its address */
    if (t->tri_plain_file != NULL) t->tri_plain = tri;
    free(live->tri_bytes);
    live->tri_bytes = bytes;
    ported_view_forget_track();    /* the segments cached hold the old track (their address is the same) */
    ported_view_light_changed();
    chase(live);
    return 1;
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
            chase(live), moved = 1;
            break;
        case LIVE_TRI:
            if (!take_tri(live, c.data, c.size)) return -1;
            moved = 1;
            break;
        case LIVE_SETTLE:
            drive_light_reload(), moved = 1;
            break;
        case LIVE_PICK:   /* of the view as the commands before it left it */
            if (!pick(live, c.v[0], c.v[1])) return -1;
            moved = 0;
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
    Live live = { .t = t, .pixels = pixels, .frame = shm.data, .node = -1 };
    drive_wide_size(drive_headless_width());
    start_at_node(&drive_sim.race);
    live.start = drive_sim.race.chase;
    memcpy(live.rows, drive_sim.race.chase_kinds, sizeof live.rows);
    LiveStream stream = { 0 };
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
    return state >= 0;
}
