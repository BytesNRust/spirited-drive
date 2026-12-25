#include "game/race/tv_camera.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define METRE 65536.0
#define TURN 6.28318530717958647692

/* A post's stretch is POST_EVERY nodes (some 240 m); the car comes into it POST_LEAD nodes before the post. */
enum { POST_EVERY = 40, POST_LEAD = 25 };
enum { TUNNEL_PROPERTY = 4 | 16 };      /* TriNode.property: a tunnel, a roofed hall (light_synth.h) */
/* auto gives one stretch in CLASSIC_EVERY to one of the original's views, never the start's */
enum { CLASSIC_EVERY = 5, START_STRETCH = 1 };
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
    c.walls = 0;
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

/* a stretch's car is looked for at every SAMPLE_EVERY nodes of it; a place that sees it at CLEAR_ENOUGH of them will do */
enum { SAMPLE_EVERY = 4, SAMPLES = TV_SAMPLES, CLEAR_ENOUGH = SAMPLES * 9 / 10 };   /* SAMPLES * SAMPLE_EVERY == POST_EVERY */
#define AUTO_FIXED_LENS 38   /* from the far end of its stretch the car is small at the usual lens */
#define OVER_GROUND 1.0   /* the eye's least height over the ground, metres */

static double middle_up(TriNode n) { return n.position.y / METRE + 0.6; }

static Point over_ground(const TvGround *ground, Point eye, int32_t node)
{
    const double top = tv_sight_ground(ground, eye.x, eye.z, node) + OVER_GROUND;
    if (top > eye.y) eye.y = top;
    return eye;
}

/* a helicopter round a car at `target` heading `heading`: its usual height grows with the distance, so the look down holds */
static Point heli_eye(Point target, double heading, int front, int side, double away, double bob)
{
    const double round = heading + (front ? 0.55 : 1.57) * side + bob;
    const double up = front ? 6.5 * away / 17 : 8 * away / 15;
    return (Point){ target.x + sin(round) * away, target.y + up, target.z + cos(round) * away };
}

typedef struct { int8_t side; uint8_t away, up, seen; } Place;

/* the places a shot may take, the usual first */
static const double FAR_SIDE[] = { 26, 22, 18, 15 }, FAR_FRONT[] = { 32, 24, 17 };
static const double PAN_OUT[] = { 9, 6 }, FIXED_OUT[] = { 6, 9 }, POST_UP[] = { 3, 6 };

static int seen_from_post(TvNodeAt at, const void *road, const TvGround *ground, Point eye, int32_t node, int32_t post)
{
    int seen = 0;
    for (int i = 0; i < SAMPLES; i++) {
        const int32_t n = post - POST_LEAD + i * SAMPLE_EVERY;
        const TriNode t = at(road, n);
        const double from[3] = { eye.x, eye.y, eye.z }, car[3] = { t.position.x / METRE, middle_up(t), t.position.z / METRE };
        seen += tv_sight_clear(ground, from, node, car, n);
    }
    return seen;
}

static int seen_from_heli(TvNodeAt at, const void *road, const TvGround *ground, int front, int side, double away, int32_t post)
{
    int seen = 0;
    for (int i = 0; i < SAMPLES; i++) {
        const int32_t n = post - POST_LEAD + i * SAMPLE_EVERY;
        const TriNode t = at(road, n);
        const Point target = { t.position.x / METRE, middle_up(t), t.position.z / METRE };
        const Point eye = over_ground(ground, heli_eye(target, heading_of(t), front, side, away, 0), n);
        const double from[3] = { eye.x, eye.y, eye.z }, car[3] = { target.x, target.y, target.z };
        seen += tv_sight_clear(ground, from, n, car, n);
    }
    return seen;
}

/* the first of the places that sees the car well enough, else the one that sees it most */
static Place choose(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, int32_t index)
{
    const int32_t post = index * POST_EVERY;
    Place best = { 1, 0, 0, 0 };
    int most = -1;
    if (shot == TV_SHOT_HELI_SIDE || shot == TV_SHOT_HELI_FRONT) {
        const int front = shot == TV_SHOT_HELI_FRONT;
        const int fars = front ? (int)(sizeof FAR_FRONT / sizeof *FAR_FRONT) : (int)(sizeof FAR_SIDE / sizeof *FAR_SIDE);
        for (int d = 0; d < fars; d++)
            for (int side = 1; side >= -1; side -= 2) {
                const int seen = seen_from_heli(at, road, ground, front, side, (front ? FAR_FRONT : FAR_SIDE)[d], post);
                if (seen > most) most = seen, best = (Place){ (int8_t)side, (uint8_t)d, 0, (uint8_t)seen };
                if (most >= CLEAR_ENOUGH) return best;
            }
        return best;
    }
    const int fixed = shot == TV_SHOT_FIXED;
    const int32_t node = fixed ? post + POST_EVERY - POST_LEAD - 1 : post;
    const int usual = post_side(at, road, post, index) > 0 ? 1 : -1;
    for (int side = 0; side < 2; side++)
        for (int out = 0; out < 2; out++)
            for (int up = 0; up < 2; up++) {
                const int s = side ? -usual : usual;
                const Point eye = over_ground(ground, beside(at(road, node), s * (fixed ? FIXED_OUT : PAN_OUT)[out], POST_UP[up]), node);
                const int seen = seen_from_post(at, road, ground, eye, node, post);
                if (seen > most) most = seen, best = (Place){ (int8_t)s, (uint8_t)out, (uint8_t)up, (uint8_t)seen };
                if (most >= CLEAR_ENOUGH) return best;
            }
    return best;
}

/* a place is worked out once a stretch, not every frame */
enum { REMEMBERED = 64 };
static struct { const void *road; int32_t index; TvShot shot; Place place; int held; } memory[TV_SHOTS][REMEMBERED];

void tv_camera_forget(void) { memset(memory, 0, sizeof memory); }

static Place place_of(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, int32_t index)
{
    const uint32_t slot = (uint32_t)index % REMEMBERED;
    if (!memory[shot][slot].held || memory[shot][slot].road != road || memory[shot][slot].index != index) {
        memory[shot][slot].road = road, memory[shot][slot].index = index, memory[shot][slot].held = 1;
        memory[shot][slot].place = choose(at, road, ground, shot, index);
    }
    return memory[shot][slot].place;
}

TvCamera tv_camera_at(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, TvTarget car, int32_t tick)
{
    const Point target = { car.x / METRE, car.y / METRE + 0.6, car.z / METRE };
    const int32_t index = post_index(car.node), post = index * POST_EVERY;
    if ((at(road, car.node).property & TUNNEL_PROPERTY) != 0) {   /* no room for a helicopter or a post outside: low, inside the walls, turning after the car */
        const Point eye = beside(at(road, post), 2.5, 2.5);
        TvCamera c = looking(eye, target, post, zoom_on(eye, target));
        c.walls = 1;
        return c;
    }
    const Place place = place_of(at, road, ground, shot, index);
    if (shot == TV_SHOT_HELI_SIDE || shot == TV_SHOT_HELI_FRONT) {
        const int front = shot == TV_SHOT_HELI_FRONT;
        const double away = (front ? FAR_FRONT : FAR_SIDE)[place.away];
        const Point eye = over_ground(ground, heli_eye(target, heading_of(at(road, car.node)), front, place.side, away, sin(tick / 250.0) * 0.25),
                                      car.node);
        return looking(eye, target, car.node + (front ? 2 : 0), 55);
    }
    if (shot == TV_SHOT_FIXED) {   /* at the far end of its stretch, looking back down it */
        const int32_t here = post + POST_EVERY - POST_LEAD - 1;
        const Point eye = over_ground(ground, beside(at(road, here), place.side * FIXED_OUT[place.away], POST_UP[place.up]), here);
        return looking(eye, beside(at(road, post - 6), 0, 0.6), here, 55);
    }
    const Point eye = over_ground(ground, beside(at(road, post), place.side * PAN_OUT[place.away], POST_UP[place.up]), post);
    return looking(eye, target, post, zoom_on(eye, target));
}

TvShot tv_camera_auto(int circuit, int32_t node)
{
    static const TvShot on_circuit[8] = { TV_SHOT_PAN, TV_SHOT_PAN, TV_SHOT_PAN, TV_SHOT_HELI_SIDE, TV_SHOT_PAN, TV_SHOT_FIXED, TV_SHOT_PAN, TV_SHOT_HELI_FRONT };
    static const TvShot on_stage[8] = { TV_SHOT_HELI_SIDE, TV_SHOT_HELI_FRONT, TV_SHOT_HELI_SIDE, TV_SHOT_PAN, TV_SHOT_HELI_SIDE, TV_SHOT_FIXED, TV_SHOT_HELI_SIDE, TV_SHOT_HELI_FRONT };
    /* one of every CLASSIC_EVERY stretches is the original's, never the first of its block, so never two running; the
     * views take their turns block by block */
    const uint32_t stretch = (uint32_t)post_index(node), block = stretch / CLASSIC_EVERY;
    if (post_index(node) <= START_STRETCH) return TV_SHOT_HELI_FRONT;
    if (stretch % CLASSIC_EVERY == 1 + ((block * 2654435761u) >> 16) % (CLASSIC_EVERY - 1))
        return (TvShot)(TV_SHOTS + block % (TV_SHOTS_ALL - TV_SHOTS));
    return (circuit ? on_circuit : on_stage)[stretch & 7u];
}

/* a shot hidden for more than a quarter of its stretch is not taken */
static int hides(int seen) { return seen * 4 < TV_SAMPLES * 3; }

/* how many of its stretch's places one of the television's own shots sees the car at; a tunnel's is inside the walls */
static int seen_of(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, int32_t node)
{
    if ((at(road, node).property & TUNNEL_PROPERTY) != 0) return TV_SAMPLES;
    return place_of(at, road, ground, shot, post_index(node)).seen;
}

TvShot tv_camera_instead(TvShot shot, int seen, int heli_seen, TvShot before, TvShot after)
{
    if (!hides(seen)) return shot;
    if (hides(heli_seen) || before == TV_SHOT_HELI_FRONT || after == TV_SHOT_HELI_FRONT) return TV_SHOT_CHASE;
    return TV_SHOT_HELI_FRONT;
}

TvShot tv_camera_director(TvNodeAt at, const void *road, const TvGround *ground, int circuit, int32_t node)
{
    const TvShot planned = tv_camera_auto(circuit, node);
    if (planned >= TV_SHOTS) return planned;
    const int seen = seen_of(at, road, ground, planned, node);
    if (!hides(seen)) return planned;
    return tv_camera_instead(planned, seen, seen_of(at, road, ground, TV_SHOT_HELI_FRONT, node), tv_camera_auto(circuit, node - POST_EVERY),
                             tv_camera_auto(circuit, node + POST_EVERY));
}

int tv_camera_auto_lens(TvShot shot, const TvCamera *camera)
{
    return shot == TV_SHOT_FIXED && !camera->walls ? AUTO_FIXED_LENS : camera->fov;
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
