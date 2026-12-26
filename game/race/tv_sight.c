#include "game/race/tv_sight.h"

#include <math.h>
#include <stddef.h>

#define METRE 65536.0

/* the ray starts a little off the eye and stops short of the car, which sits on the road it would otherwise touch */
#define FROM 0.001
#define SHORT 0.98
/* a billboard's picture is see-through towards its sides (a tree, a sign on posts): this much of each does not hide */
#define EDGE 0.2

/* a quad: two rows' points i and j */
enum { STRIPS = 10 };
static const uint8_t STRIP[STRIPS][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 0, 6 }, { 6, 7 }, { 7, 8 }, { 8, 9 }, { 9, 10 } };

typedef struct { double x, y, z; } V;

static V of(TrackPoint p) { return (V){ p.x / METRE, p.y / METRE, p.z / METRE }; }
static V less(V a, V b) { return (V){ a.x - b.x, a.y - b.y, a.z - b.z }; }
static V cross(V a, V b) { return (V){ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

/* where along from + t * way the triangle is crossed; -HUGE_VAL when it is not */
static double crossed(V from, V way, V a, V b, V c)
{
    const V ab = less(b, a), ac = less(c, a), p = cross(way, ac);
    const double det = dot(ab, p);
    if (fabs(det) < 1e-9) return -HUGE_VAL;
    const V s = less(from, a), q = cross(s, ab);
    const double u = dot(s, p) / det, v = dot(way, q) / det;
    if (u < -1e-9 || v < -1e-9 || u + v > 1 + 1e-9) return -HUGE_VAL;
    return dot(ac, q) / det;
}

static int32_t segment_of(int32_t node)
{
    return node >= 0 ? node / TRACK_SEGMENT_ROWS : -((-node + TRACK_SEGMENT_ROWS - 1) / TRACK_SEGMENT_ROWS);
}

typedef void (*Triangle)(void *user, V a, V b, V c);

/* every triangle of the ground of segments first..last, with the quads between each segment and the next; a segment the
 * road does not have (behind an open stage's start, past its end) is passed over */
static void ground_of(const TvGround *g, int32_t first, int32_t last, Triangle see, void *user)
{
    TrackSegment here, next;
    int have = g->segment(g->ctx, first, &here);
    for (int32_t s = first; s <= last; s++) {
        const int more = g->segment(g->ctx, s + 1, &next);
        const int rows = !have ? 0 : TRACK_SEGMENT_ROWS - 1 + (more ? 1 : 0);
        for (int r = 0; r < rows; r++) {
            const TrackPoint *low = here.rows[r], *high = r + 1 < TRACK_SEGMENT_ROWS ? here.rows[r + 1] : next.rows[0];
            for (int k = 0; k < STRIPS; k++) {
                const V a = of(low[STRIP[k][0]]), b = of(low[STRIP[k][1]]), c = of(high[STRIP[k][1]]), d = of(high[STRIP[k][0]]);
                see(user, a, b, c);
                see(user, a, c, d);
            }
        }
        here = next;
        have = more;
    }
}

typedef struct { V from, way; int clear; } Ray;

static void block(void *user, V a, V b, V c)
{
    Ray *ray = user;
    if (!ray->clear) return;
    const double t = crossed(ray->from, ray->way, a, b, c);
    if (t > FROM && t < SHORT) ray->clear = 0;
}

static V part(V a, V b, double t) { return (V){ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t }; }

/* 1 when both of a face's top corners lie to one side of the whole ray, as most of the track's scenery does */
static int beside(double a, double b, double from, double way)
{
    const double low = way < 0 ? from + way : from, high = way < 0 ? from : from + way;
    return (a < low && b < low) || (a > high && b > high);
}

/* the scenery's standing faces: corners top-left, top-right, bottom-right, bottom-left, and a two-sided one's second
 * face from the first one's right edge (track_objects.h) */
static void faces_of(const TvGround *g, Ray *ray)
{
    static const uint8_t FACE[2][4] = { { 0, 1, 2, 3 }, { 1, 4, 5, 2 } };
    TrackObject o;
    for (uint32_t i = 0; ray->clear && g->object(g->ctx, i, &o); i++) {
        for (int f = 0; f < (o.corner_count == TRACK_OBJECT_TWO_SIDED ? 2 : o.corner_count == TRACK_OBJECT_BILLBOARD ? 1 : 0); f++) {
            const V tl = of(o.corners[FACE[f][0]]), tr = of(o.corners[FACE[f][1]]), br = of(o.corners[FACE[f][2]]), bl = of(o.corners[FACE[f][3]]);
            if (beside(tl.x, tr.x, ray->from.x, ray->way.x) || beside(tl.z, tr.z, ray->from.z, ray->way.z)) continue;
            const V a = part(tl, tr, EDGE), b = part(tl, tr, 1 - EDGE), c = part(bl, br, 1 - EDGE), d = part(bl, br, EDGE);
            block(ray, a, b, c);
            block(ray, a, c, d);
        }
    }
}

int tv_sight_clear(const TvGround *g, const double eye[3], int32_t eye_node, const double at[3], int32_t at_node)
{
    if (g == NULL) return 1;
    Ray ray = { { eye[0], eye[1], eye[2] }, { at[0] - eye[0], at[1] - eye[1], at[2] - eye[2] }, 1 };
    const int32_t a = segment_of(eye_node), b = segment_of(at_node);
    ground_of(g, (a < b ? a : b) - 1, (a < b ? b : a) + 1, block, &ray);
    if (g->object != NULL) faces_of(g, &ray);
    return ray.clear;
}

typedef struct { double x, z, top; } Plumb;

static void under(void *user, V a, V b, V c)
{
    Plumb *p = user;
    const V from = { p->x, 0, p->z }, up = { 0, 1, 0 };
    const double t = crossed(from, up, a, b, c);
    if (t > p->top) p->top = t;
}

double tv_sight_ground(const TvGround *g, double x, double z, int32_t node)
{
    Plumb p = { x, z, -HUGE_VAL };
    if (g != NULL) ground_of(g, segment_of(node) - 2, segment_of(node) + 2, under, &p);
    return p.top;
}
