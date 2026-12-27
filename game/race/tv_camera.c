#include "game/race/tv_camera.h"
#include "game/race/police_lights.h"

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

/* the road under a car between two nodes: the node behind it and how far on to the next it is, 0..1 */
typedef struct { int32_t node; double on; } Along;

static Along along_road(TvNodeAt at, const void *road, int32_t node, Point car)
{
    for (int32_t n = node + 1;; n--) {
        const TriNode a = at(road, n), b = at(road, n + 1);
        const double dx = (b.position.x - a.position.x) / METRE, dz = (b.position.z - a.position.z) / METRE, length = dx * dx + dz * dz;
        const double on = length > 0 ? ((car.x - a.position.x / METRE) * dx + (car.z - a.position.z / METRE) * dz) / length : 0;
        if (on >= 0 || n < node) return (Along){ n, fmin(fmax(on, 0), 1) };
    }
}

/* the road's heading `off` nodes on from there, turning evenly from node to node */
static double heading_along(TvNodeAt at, const void *road, Along a, int32_t off)
{
    const double from = heading_of(at(road, a.node + off));
    return from + remainder(heading_of(at(road, a.node + off + 1)) - from, TURN) * a.on;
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

/* The two helicopters' framings. Close on the car, each stretch at its own distance (`least`..`most`, the lens closing in the
 * farther off); then far off, the car small in a lot of scenery: at `wide` metres or one of the nearer `wides`, the lens open,
 * the look flatter so the horizon is in, and the side one swung round behind the car, over the road. `round` is the angle from
 * the road's heading, `rise` the eye's height for a metre of distance. */
static const struct {
    double least, most, near_fov, far_fov, round, rise, wide_round;
    double wides[3];
} HELI[2] = {
    { 15, 26, 55, 36, 1.57, 8.0 / 15, 2.95, { 48, 40, 34 } },    /* side */
    { 17, 35, 55, 32, 0.55, 6.5 / 17, 0.15, { 52, 44, 38 } },   /* front: along the road the scenery bears more */
};
#define WIDE_RISE 0.36
#define LIFTED 4.0             /* metres */
/* the helicopter's turns on the replay's clock, in race steps: close, going out, wide, coming back */
enum { CLOSE_LASTS = 120, MOVE_LASTS = 180, FRAMINGS = 2 * (CLOSE_LASTS + MOVE_LASTS) };

/* 0 close .. 1 wide, leaving and arriving gently */
static double wideness(double tick)
{
    double t = fmod(tick, FRAMINGS);
    if (t < 0) t += FRAMINGS;
    const int back = t >= CLOSE_LASTS + MOVE_LASTS;
    if (back) t -= CLOSE_LASTS + MOVE_LASTS;
    const double gone = fmin(fmax((t - CLOSE_LASTS) / MOVE_LASTS, 0), 1), eased = gone * gone * (3 - 2 * gone);
    return back ? 1 - eased : eased;
}

static double between_of(double a, double b, double on) { return a + (b - a) * on; }

/* which way from the road's heading it stands: far off it works round the car much less, to stay over the road */
static double round_of(int front, int side, double orbit, double wide)
{
    return between_of(HELI[front].round, HELI[front].wide_round, wide) * side + orbit * (1 - 0.7 * wide);
}

/* a helicopter round a car at `target` heading `heading`: its usual height grows with the distance, so the look down holds */
static Point heli_eye(Point target, double heading, int front, int side, double away, double bob, double wide)
{
    const double round = heading + round_of(front, side, bob, wide);
    const double up = away * between_of(HELI[front].rise, WIDE_RISE, wide);
    return (Point){ target.x + sin(round) * away, target.y + up, target.z + cos(round) * away };
}

/* away: the helicopter's metres, a post's place in its list; wide: the helicopter's metres far off, 0 when the ground hides the car from there */
typedef struct { int8_t side; uint8_t away, up, seen, wide; } Place;

/* the places a shot may take, the usual first */
/* A television news helicopter after a chase: each stretch has its own distance, the lens closing in the farther off it
 * is; it works slowly round the car, its zoom breathes with a pull now and then, the car is never held dead centre (less
 * so in a curve) and the picture trembles a little, more with the long lens. A near car opens the lens to take it in.
 * All of it from the stretch and the clock: seek back and it is the same shot. */
/* where the terrain hides the stretch's own distance, these nearer ones are tried */
static const double NEARER_SIDE[] = { 22, 18, 15 }, NEARER_FRONT[] = { 24, 17 };
enum { TUG_EVERY = 768, TUG_LASTS = 256 };
#define TUG 4.0                /* degrees */
#define FOV_WIDE 55.0
#define COMPANY_NEAR 20.0      /* metres: the whole of it in the frame; none past COMPANY_FAR */
#define COMPANY_FAR 40.0
#define CHASE_REACH 150.0    /* metres: a patrol farther behind is not yet part of the picture */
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

static int seen_from_heli(TvNodeAt at, const void *road, const TvGround *ground, int front, int side, double away, double wide, int32_t post)
{
    int seen = 0;
    for (int i = 0; i < SAMPLES; i++) {
        const int32_t n = post - POST_LEAD + i * SAMPLE_EVERY;
        const TriNode t = at(road, n);
        const Point target = { t.position.x / METRE, middle_up(t), t.position.z / METRE };
        const Point planned = heli_eye(target, heading_of(t), front, side, away, 0, wide), eye = over_ground(ground, planned, n);
        if (wide > 0 && eye.y > planned.y + LIFTED) continue;   /* far off, an eye the ground pushes up looks down on the car */
        const double from[3] = { eye.x, eye.y, eye.z }, car[3] = { target.x, target.y, target.z };
        /* the terrain looked at runs from the eye's stretch of road to the car's; a close eye stands beside the car's */
        const int32_t under_eye = wide > 0 ? n + (int32_t)lround(cos(round_of(front, side, 0, wide)) * away / 6) : n;
        seen += tv_sight_clear(ground, from, under_eye, car, n);
    }
    return seen;
}

/* the farthest off the wide framing sees the car from, on the side the close one took; 0 when none does */
static uint8_t wide_from(TvNodeAt at, const void *road, const TvGround *ground, int front, int side, int32_t post)
{
    for (int i = 0; i < (int)(sizeof HELI[front].wides / sizeof *HELI[front].wides); i++)
        if (seen_from_heli(at, road, ground, front, side, HELI[front].wides[i], 1, post) >= CLEAR_ENOUGH) return (uint8_t)HELI[front].wides[i];
    return 0;
}

/* the first of the places that sees the car well enough, else the one that sees it most */
static Place choose(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, int32_t index)
{
    const int32_t post = index * POST_EVERY;
    Place best = { 1, 0, 0, 0, 0 };
    int most = -1;
    if (shot == TV_SHOT_HELI_SIDE || shot == TV_SHOT_HELI_FRONT) {
        const int front = shot == TV_SHOT_HELI_FRONT;
        const int nearer = front ? (int)(sizeof NEARER_FRONT / sizeof *NEARER_FRONT) : (int)(sizeof NEARER_SIDE / sizeof *NEARER_SIDE);
        const uint32_t hash = ((uint32_t)index * 2654435761u) >> 16;
        const double own = HELI[front].least + (hash & 1023) / 1023.0 * (HELI[front].most - HELI[front].least);
        for (int d = -1; d < nearer && most < CLEAR_ENOUGH; d++) {
            const double away = d < 0 ? floor(own + 0.5) : (front ? NEARER_FRONT : NEARER_SIDE)[d];
            if (d >= 0 && away >= own) continue;
            for (int side = 1; side >= -1 && most < CLEAR_ENOUGH; side -= 2) {
                const int seen = seen_from_heli(at, road, ground, front, side, away, 0, post);
                if (seen > most) most = seen, best = (Place){ (int8_t)side, (uint8_t)away, 0, (uint8_t)seen, 0 };
            }
        }
        best.wide = wide_from(at, road, ground, front, best.side, post);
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
                if (seen > most) most = seen, best = (Place){ (int8_t)s, (uint8_t)out, (uint8_t)up, (uint8_t)seen, 0 };
                if (most >= CLEAR_ENOUGH) return best;
            }
    return best;
}

/* The helicopter climbs where scenery or ground would stand between it and the car, all through its turns. The climb a
 * spot of road asks for is worked out once, for a few widths and orbits either side of the frame's, and eased in from
 * CLIMB_FROM nodes off, so the eye never jumps. */
enum { CLIMB_STEP = 3, CLIMBS = 8, CLIMB_WHOLE = 1, CLIMB_FROM = 6, WIDTHS = 5, ORBITS = 5, CLIMB_NODES = POST_EVERY + 2 * CLIMB_FROM + 1 };
#define ORBIT_MOST 0.6

enum { CLIMB_SLOTS = 4 };
static struct { const void *road; int32_t index; int held; uint8_t of[CLIMB_NODES][WIDTHS][ORBITS]; } climbs[2][CLIMB_SLOTS];

/* a place is worked out once a stretch, not every frame */
enum { REMEMBERED = 64 };
static struct { const void *road; int32_t index; TvShot shot; Place place; int held; } memory[TV_SHOTS][REMEMBERED];

void tv_camera_forget(void)
{
    memset(memory, 0, sizeof memory);
    memset(climbs, 0, sizeof climbs);
    tv_sight_forget();
}

static Place place_of(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, int32_t index)
{
    const uint32_t slot = (uint32_t)index % REMEMBERED;
    if (!memory[shot][slot].held || memory[shot][slot].road != road || memory[shot][slot].index != index) {
        memory[shot][slot].road = road, memory[shot][slot].index = index, memory[shot][slot].held = 1;
        memory[shot][slot].place = choose(at, road, ground, shot, index);
    }
    return memory[shot][slot].place;
}

/* a spot of road asked about: which helicopter, its stretch's place, the node */
typedef struct { TvNodeAt at; const void *road; const TvGround *ground; int front; Place place; int32_t node; } Spot;

static int climb_at(Spot spot, double wide, double orbit)
{
    const double away = between_of(spot.place.away, spot.place.wide, wide);
    const int32_t under_eye = spot.node + (int32_t)lround(cos(round_of(spot.front, spot.place.side, orbit, wide)) * away / 6);
    const TriNode a = spot.at(spot.road, spot.node), b = spot.at(spot.road, spot.node + 1);
    static const double LANES[3] = { -4, 0, 4 };   /* metres off the middle: where a car runs */
    Point car[6], eye[6];   /* at the node and half way to the next, across the road */
    for (int i = 0; i < 6; i++) {
        const int half = i / 3;
        car[i] = beside(a, LANES[i % 3], 0.6);
        car[i].x += half * 0.5 * (b.position.x - a.position.x) / METRE, car[i].z += half * 0.5 * (b.position.z - a.position.z) / METRE;
        eye[i] = over_ground(spot.ground, heli_eye(car[i], heading_of(a), spot.front, spot.place.side, away, orbit, wide), spot.node);
    }
    int best = 0, most = 0;
    for (int k = 0; k <= CLIMBS && most < 6; k++) {
        int seen = 0;
        for (int i = 0; i < 6 && seen + 6 - i > most; i++) {   /* stops when it can no longer beat the best */
            const double from[3] = { eye[i].x, eye[i].y + k * CLIMB_STEP, eye[i].z }, to[3] = { car[i].x, car[i].y, car[i].z };
            seen += tv_sight_clear(spot.ground, from, under_eye, to, spot.node);
        }
        if (seen > most) most = seen, best = k * CLIMB_STEP;
    }
    return best;   /* the least climb that shows the most */
}

static double orbit_at(double tick) { return 0.4 * sin(tick / 600.0) + 0.2 * sin(tick / 230.0); }

/* the cell of the climbs' table a width and an orbit fall in, and how far into it */
typedef struct { int wl, ol; double w, o; } Cell;

static Cell cell_of(double wide, double orbit)
{
    Cell c = { 0, 0, wide * (WIDTHS - 1), (fmin(fmax(orbit / ORBIT_MOST, -1), 1) + 1) / 2 * (ORBITS - 1) };
    c.wl = c.w >= WIDTHS - 1 ? WIDTHS - 2 : (int)c.w, c.ol = c.o >= ORBITS - 1 ? ORBITS - 2 : (int)c.o;
    return c;
}

/* a stretch's table, emptied when it held another */
static uint8_t (*table_of(int front, const void *road, int32_t index))[WIDTHS][ORBITS]
{
    const uint32_t slot = (uint32_t)index % CLIMB_SLOTS;
    if (!climbs[front][slot].held || climbs[front][slot].road != road || climbs[front][slot].index != index) {
        memset(&climbs[front][slot], 0, sizeof climbs[front][slot]);
        climbs[front][slot].road = road, climbs[front][slot].index = index, climbs[front][slot].held = 1;
    }
    return climbs[front][slot].of;
}

/* a kept climb, worked out when it is not there yet; 1 more in *made then */
static int kept_climb(uint8_t *kept, Spot spot, int w, int o, int *made)
{
    if (*kept == 0) {
        *kept = (uint8_t)(1 + climb_at(spot, (double)w / (WIDTHS - 1), ((double)o / (ORBITS - 1) * 2 - 1) * ORBIT_MOST));
        if (made != NULL) ++*made;
    }
    return *kept - 1;
}

/* the climb for a car `on` nodes past `spot.node` */
static double climb(Spot spot, double on, int32_t index, double wide, double orbit)
{
    if (spot.ground == NULL) return 0;
    uint8_t (*table)[WIDTHS][ORBITS] = table_of(spot.front, spot.road, index);
    const Cell at_cell = cell_of(wide, orbit);
    const int wl = at_cell.wl, ol = at_cell.ol;
    const double w = at_cell.w, o = at_cell.o;
    const int32_t car = spot.node, first = index * POST_EVERY - POST_LEAD - CLIMB_FROM;
    double most = 0;
    for (int32_t n = car - CLIMB_FROM; n <= car + CLIMB_FROM; n++) {
        const double off = fabs(n - car - on), weight = fmin((CLIMB_FROM - off) / (CLIMB_FROM - CLIMB_WHOLE), 1);
        if (weight <= 0 || n < first || n >= first + CLIMB_NODES) continue;
        double corner[2][2];
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++) {
                corner[i][j] = 0;
                if ((i == 1 && w == wl) || (j == 1 && o == ol)) continue;   /* it does not count in this frame */
                spot.node = n;
                corner[i][j] = kept_climb(&table[n - first][wl + i][ol + j], spot, wl + i, ol + j, NULL);
            }
        const double need = between_of(between_of(corner[0][0], corner[0][1], o - ol), between_of(corner[1][0], corner[1][1], o - ol), w - wl);
        most = fmax(most, need * weight);
    }
    return most;
}

static TvCamera helicopter(TvNodeAt at, const void *road, const TvGround *ground, int front, int32_t index, Place place, TvTarget car,
                           double tick)
{
    const double wide = place.wide != 0 ? wideness(tick) : 0;
    const double away = between_of(place.away, place.wide, wide), far = (place.away - HELI[front].least) / (HELI[front].most - HELI[front].least);
    const Point centre = { car.x / METRE, car.y / METRE + 0.6, car.z / METRE };
    const Along under = along_road(at, road, car.node, centre);   /* the car is drawn between nodes: so is the road under it */
    const double road_heading = heading_along(at, road, under, 0);
    const double orbit = orbit_at(tick);
    Point eye = over_ground(ground, heli_eye(centre, road_heading, front, place.side, away, orbit, wide), car.node);
    eye.y += climb((Spot){ at, road, ground, front, place, under.node }, under.on, index, wide, orbit);

    /* the operator trails the car: outward in a curve, and a slow drift of the hand */
    const double bend = remainder(heading_along(at, road, under, 4) - heading_along(at, road, under, -4), TURN);
    const double lag = bend > 0.5 ? -1.2 : bend < -0.5 ? 1.2 : -2.4 * bend;
    const Point aim = { centre.x + cos(road_heading) * lag + 0.6 * sin(tick / 170.0), centre.y,
                        centre.z - sin(road_heading) * lag + 0.6 * sin(tick / 290.0) };

    double fov = between_of(HELI[front].near_fov + far * (HELI[front].far_fov - HELI[front].near_fov), FOV_WIDE, wide) + 2 * sin(tick / 200.0);
    const double tug = fmod(tick, TUG_EVERY);
    if (tug >= 0 && tug < TUG_LASTS) {
        const double half = sin(tug * TURN / 2 / TUG_LASTS);
        fov -= TUG * half * half;
    }
    const int32_t with[2] = { car.company, car.patrol };   /* the nearest car and the patrol after it: the wider opening wins */
    double open = fov;
    for (int i = 0; i < 2; i++) {
        if (with[i] <= 0) continue;
        const double gap = with[i] / METRE;
        const double weight = gap <= COMPANY_NEAR ? 1 : gap >= COMPANY_FAR ? 0 : (COMPANY_FAR - gap) / (COMPANY_FAR - COMPANY_NEAR);
        const double dx = eye.x - centre.x, dy = eye.y - centre.y, dz = eye.z - centre.z;
        const double need = fmin(2 * atan((gap + 3) / sqrt(dx * dx + dy * dy + dz * dz)) * 360 / TURN, FOV_WIDE);
        if (need > fov) open = fmax(open, fov + weight * (need - fov));
    }
    fov = open;

    const double round = round_of(front, place.side, orbit, wide);
    const double ahead = cos(round) * away / 6 * (front ? 1 : wide);   /* the track is drawn from under the eye */
    TvCamera c = looking(eye, aim, car.node + (int32_t)lround(ahead), fov);
    const double units = 16777216.0 / 360 * FOV_WIDE / fov;   /* a degree of tremble, seen through the lens */
    c.yaw = (int32_t)((uint32_t)(c.yaw + (int32_t)lround((0.08 * sin(tick / 7.0) + 0.05 * sin(tick / 4.3)) * units)) & 0xffffffu);
    c.pitch = (int32_t)((uint32_t)(c.pitch + (int32_t)lround((0.05 * sin(tick / 5.7) + 0.04 * sin(tick / 9.1)) * units)) & 0xffffffu);
    return c;
}

enum { PREPARE_A_FRAME = 2, PREPARE_TICKS = 45 };

void tv_camera_prepare(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, TvTarget car, double tick)
{
    if (ground == NULL || (shot != TV_SHOT_HELI_SIDE && shot != TV_SHOT_HELI_FRONT)) return;
    const int front = shot == TV_SHOT_HELI_FRONT;
    int made = 0;
    /* this stretch's spots ahead first, then the next one's from where the car is */
    const int32_t here = post_index(car.node), next = post_index(car.node + TV_PREPARE_NODES);
    for (int32_t index = here; index <= next; index++) {
        const Place place = place_of(at, road, ground, shot, index);
        const double soon = tick + PREPARE_TICKS;
        const Cell cell = cell_of(place.wide != 0 ? wideness(soon) : 0, orbit_at(soon));
        uint8_t (*table)[WIDTHS][ORBITS] = table_of(front, road, index);
        const int32_t first = index * POST_EVERY - POST_LEAD - CLIMB_FROM;
        for (int32_t n = car.node - CLIMB_FROM; n <= car.node + TV_PREPARE_NODES + CLIMB_FROM; n++) {
            if (n < first || n >= first + CLIMB_NODES) continue;
            for (int i = 0; i < 4; i++) {
                const int w = cell.wl + i / 2, o = cell.ol + i % 2;
                kept_climb(&table[n - first][w][o], (Spot){ at, road, ground, front, place, n }, w, o, &made);
                if (made >= PREPARE_A_FRAME) return;
            }
        }
    }
}

TvCamera tv_camera_at(TvNodeAt at, const void *road, const TvGround *ground, TvShot shot, TvTarget car, double tick)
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
    if (shot == TV_SHOT_HELI_SIDE || shot == TV_SHOT_HELI_FRONT)
        return helicopter(at, road, ground, shot == TV_SHOT_HELI_FRONT, index, place, car, tick);
    if (shot == TV_SHOT_FIXED) {   /* at the far end of its stretch, looking back down it */
        const int32_t here = post + POST_EVERY - POST_LEAD - 1;
        const Point eye = over_ground(ground, beside(at(road, here), place.side * FIXED_OUT[place.away], POST_UP[place.up]), here);
        return looking(eye, beside(at(road, post - 6), 0, 0.6), here, 55);
    }
    const Point eye = over_ground(ground, beside(at(road, post), place.side * PAN_OUT[place.away], POST_UP[place.up]), post);
    return looking(eye, target, post, zoom_on(eye, target));
}

int32_t tv_company_of(const Car *const *cars, int count, const Car *self)
{
    double best = 0;
    for (int i = 0; i < count; i++) {
        const Car *other = cars[i];
        if (other == NULL || other == self) continue;
        const double dx = (double)other->x - self->x, dz = (double)other->z - self->z;
        const double gap = sqrt(dx * dx + dz * dz);
        if (best == 0 || gap < best) best = gap;
    }
    return best > INT32_MAX ? 0 : (int32_t)best;
}

int32_t tv_patrol_of(const RaceState *race, const Car *self)
{
    const Car *lit[RACE_CARS];
    int count = 0;
    for (int i = 0; i < RACE_CARS; i++)
        if (race->cars[i] != self && police_lights_on(race, race->cars[i])) lit[count++] = race->cars[i];
    const int32_t gap = tv_company_of(lit, count, self);
    return gap <= (int32_t)(CHASE_REACH * METRE) ? gap : 0;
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

/* every other stretch of a chase looks back from ahead, past the car to what follows it; never beside a stretch that does so anyway, and the
 * original's views keep their turns */
static int shows_the_chase(TvShot planned, int circuit, int32_t node)
{
    return planned < TV_SHOTS && (post_index(node) & 1) != 0 && post_index(node) > START_STRETCH &&
           tv_camera_auto(circuit, node - POST_EVERY) != TV_SHOT_HELI_FRONT && tv_camera_auto(circuit, node + POST_EVERY) != TV_SHOT_HELI_FRONT;
}

TvShot tv_camera_director(TvNodeAt at, const void *road, const TvGround *ground, int circuit, int32_t node, int chased)
{
    TvShot planned = tv_camera_auto(circuit, node);
    if (chased && shows_the_chase(planned, circuit, node)) planned = TV_SHOT_HELI_FRONT;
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
