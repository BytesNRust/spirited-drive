#include "game/race/tv_camera.h"

#include <math.h>
#include <stddef.h>

#define METRE 65536.0
#define TURN 6.28318530717958647692

/* A post's stretch is POST_EVERY nodes (some 240 m); the car comes into it POST_LEAD nodes before the post. */
enum { POST_EVERY = 40, POST_LEAD = 25 };
enum { TUNNEL_PROPERTY = 4 | 16 };      /* TriNode.property: a tunnel, a roofed hall (light_synth.h) */
/* The original's five views (its chase rows 1..5, race_chase.c): the eye's height over the car and its distance behind. */
static const struct { double up, back; } CLASSIC[TV_SHOTS_ALL - TV_SHOTS] = { { 0.9, 0 }, { 1.7, 4 }, { 2.8, 6.2 }, { 4, 16 }, { 3.8, 8 } };
/* auto gives one stretch in CLASSIC_EVERY to one of them */
enum { CLASSIC_EVERY = 5 };
enum { CURVE_REACH = 8, CURVE_TURN = 200 };   /* the heading's change (14-bit) over 2 * CURVE_REACH nodes that makes a curve */

static int32_t post_index(int32_t node)
{
    const int32_t at = node + POST_LEAD;
    return at >= 0 ? at / POST_EVERY : -((-at + POST_EVERY - 1) / POST_EVERY);
}

static double heading_of(TriNode n) { return n.orientation / 16384.0 * TURN; }

typedef struct { double x, y, z; } Point;

/* `side` metres to the right of the road at `n`, `up` above it */
static Point beside(TriNode n, double side, double up)
{
    const double h = heading_of(n);
    return (Point){ n.position.x / METRE + cos(h) * side, n.position.y / METRE + up, n.position.z / METRE - sin(h) * side };
}

static TvCamera looking(Point eye, Point at, int32_t node, double fov)
{
    const double dx = at.x - eye.x, dy = at.y - eye.y, dz = at.z - eye.z;
    TvCamera c;
    c.position[0] = (int32_t)(eye.x * METRE), c.position[1] = (int32_t)(eye.y * METRE), c.position[2] = (int32_t)(eye.z * METRE);
    c.yaw = (int32_t)((int64_t)llround(atan2(dx, dz) / TURN * 16777216.0) & 0xffffff);
    c.pitch = (int32_t)((int64_t)llround(-atan2(dy, sqrt(dx * dx + dz * dz)) / TURN * 16777216.0) & 0xffffff);
    c.node = node;
    c.fov = (int32_t)lround(fov);
    return c;
}

/* about 14 m across at the car, no narrower than the textures bear */
static double zoom_on(Point eye, Point car)
{
    const double dx = car.x - eye.x, dy = car.y - eye.y, dz = car.z - eye.z;
    const double fov = 2 * atan(7.0 / sqrt(dx * dx + dy * dy + dz * dz)) * 360 / TURN;
    return fov < 25 ? 25 : fov > 60 ? 60 : fov;
}

/* the side of the road a post stands on: outside a curve, else every other post on the other side */
static double post_side(TvNodeAt at, const void *road, int32_t node, int32_t index)
{
    const uint16_t change = (uint16_t)(at(road, node + CURVE_REACH).orientation - at(road, node - CURVE_REACH).orientation);
    const int turn = (int16_t)(uint16_t)(change << 2) / 4;
    if (turn > CURVE_TURN) return -1;
    if (turn < -CURVE_TURN) return 1;
    return index & 1 ? -1 : 1;
}

TvCamera tv_camera_at(TvNodeAt at, const void *road, TvShot shot, TvTarget car, int32_t tick)
{
    const Point target = { car.x / METRE, car.y / METRE + 0.6, car.z / METRE };
    const int32_t index = post_index(car.node), post = index * POST_EVERY;
    const int tunnel = (at(road, car.node).property & TUNNEL_PROPERTY) != 0;
    if (shot >= TV_SHOTS) {   /* one of the original's: behind the car, level, down the road, in a tunnel as outside */
        const double h = heading_of(at(road, car.node)), back = CLASSIC[shot - TV_SHOTS].back;
        const Point eye = { car.x / METRE - sin(h) * back, car.y / METRE + CLASSIC[shot - TV_SHOTS].up, car.z / METRE - cos(h) * back };
        return looking(eye, (Point){ eye.x + sin(h), eye.y, eye.z + cos(h) }, car.node, 0);
    }
    if (tunnel) {   /* no room for a helicopter or a post outside: low, inside the walls, turning after the car */
        const Point eye = beside(at(road, post), 2.5, 2.5);
        return looking(eye, target, post, zoom_on(eye, target));
    }
    if (shot == TV_SHOT_HELI_SIDE || shot == TV_SHOT_HELI_FRONT) {
        const int front = shot == TV_SHOT_HELI_FRONT;
        const double round = heading_of(at(road, car.node)) + (front ? 0.55 : 1.57) + sin(tick / 250.0) * 0.25;
        const double away = front ? 17 : 15;
        const Point eye = { target.x + sin(round) * away, target.y + (front ? 6.5 : 8), target.z + cos(round) * away };
        return looking(eye, target, car.node + (front ? 2 : 0), 55);
    }
    const double side = post_side(at, road, post, index);
    if (shot == TV_SHOT_FIXED) {   /* at the far end of its stretch, looking back down it */
        const int32_t here = post + POST_EVERY - POST_LEAD - 1;
        const Point eye = beside(at(road, here), side * 6, 3);
        return looking(eye, beside(at(road, post - 6), 0, 0.6), here, 55);
    }
    const Point eye = beside(at(road, post), side * 9, 3);
    return looking(eye, target, post, zoom_on(eye, target));
}

TvShot tv_camera_auto(int circuit, int32_t node)
{
    static const TvShot on_circuit[8] = { TV_SHOT_PAN, TV_SHOT_PAN, TV_SHOT_PAN, TV_SHOT_HELI_SIDE, TV_SHOT_PAN, TV_SHOT_FIXED, TV_SHOT_PAN, TV_SHOT_HELI_FRONT };
    static const TvShot on_stage[8] = { TV_SHOT_HELI_SIDE, TV_SHOT_HELI_FRONT, TV_SHOT_HELI_SIDE, TV_SHOT_PAN, TV_SHOT_HELI_SIDE, TV_SHOT_FIXED, TV_SHOT_HELI_FRONT, TV_SHOT_HELI_SIDE };
    /* one of every CLASSIC_EVERY stretches is the original's, never the first of its block, so never two running; the
     * views take their turns block by block */
    const uint32_t stretch = (uint32_t)post_index(node), block = stretch / CLASSIC_EVERY;
    if (stretch % CLASSIC_EVERY == 1 + ((block * 2654435761u) >> 16) % (CLASSIC_EVERY - 1))
        return (TvShot)(TV_SHOTS + block % (TV_SHOTS_ALL - TV_SHOTS));
    return (circuit ? on_circuit : on_stage)[stretch & 7u];
}

const char *tv_choice_label(TvChoice choice)
{
    static const char *const LABELS[TV_CHOICE_CLASSIC] = { "AUTO", "TV PAN", "TV FIXED", "HELI SIDE", "HELI FRONT" };
    return choice >= 0 && choice < TV_CHOICE_CLASSIC ? LABELS[choice] : NULL;
}

int tv_button_press(TvButton *b)
{
    if (b->choice == TV_CHOICE_CLASSIC && b->classic < TV_CLASSIC_VIEWS) {
        b->classic++;
        return 0;
    }
    b->choice = b->choice == TV_CHOICE_CLASSIC ? TV_CHOICE_AUTO : (TvChoice)(b->choice + 1);
    b->classic = b->choice == TV_CHOICE_CLASSIC;
    return b->choice != TV_CHOICE_CLASSIC;
}
