#include "formats/nfs2_pick.h"
#include "formats/track_object.h"
#include "formats/track_scenery.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979323846
#define SAME_WITHIN_M 1.0     /* two shapes are one kind when every vertex is this near after turning, */
#define MEETING_WITHIN_M 0.05 /* ... this near for a stretch of wall or roof: off by more, the sky shows between it and the next */
#define UPRIGHT 0.3           /* a normal's height under this share of its length stands up */
#define PLANES_MOST 3         /* a tree's */
#define CROSS_WITHIN 0.2      /* of a plane's width: how far its middle may stand from the trunk */
#define HEIGHTS_WITHIN 1.6    /* trees of one picture up to this ratio of heights are one kind */
#define MODEL_NEAR_M 5.0      /* a model nearer than this weighs as if at it */
#define OVER_TOP_M 4.0        /* what covers the road this high is over it (a bridge, a roof, a banner) */
#define BESIDE_M 15.0         /* ... and what stands this near it */
#define BESIDE_TOP_M 3.0      /* and this high belongs to it (its posts and walls) */
#define THIN_M 1.0            /* ... unless it shows less than this much area for each metre it is long: a wire */
#define LANDMARK 1e4          /* ... so they are all seen before anything else */
#define STRETCH_NODES 4     /* a piece beside the road is cut at these, a segment of the game's */
#define JOIN_M 25.0           /* pieces whose middles are this near on the ground are one building's */
#define FENCE_TALL_M 2.5      /* a fence's stretches are no taller, */
#define FENCE_LONG 2.5        /* and at least this many times longer than tall */
#define FENCE_PIECE_M 10.0    /* a longer fence is cut into pieces of this length at most */

static int same_pictures(const Nfs2Shape *a, const Nfs2Shape *b)
{
    if (a->vertex_count != b->vertex_count || a->polygon_count != b->polygon_count) return 0;
    for (int i = 0; i < a->polygon_count; ++i) {
        const Nfs2Polygon *p = &a->polygons[i], *q = &b->polygons[i];
        if (p->texture != q->texture || p->back != q->back || p->corners != q->corners || memcmp(p->vertex, q->vertex, sizeof p->vertex) != 0) return 0;
    }
    return 1;
}

/* 1 and the turn about y, in radians, that lays `a` on `b`, every vertex `within` metres */
static int turned(const Nfs2Shape *a, const Nfs2Shape *b, double within, double *angle)
{
    if (!same_pictures(a, b)) return 0;
    int far = -1;
    double reach = 0.25;   /* (0.5 m)^2: nearer the axis a vertex tells no direction */
    for (int v = 0; v < a->vertex_count; ++v) {
        const double r = (double)a->vertices[v][0] * a->vertices[v][0] + (double)a->vertices[v][2] * a->vertices[v][2];
        if (r > reach) reach = r, far = v;
    }
    *angle = far < 0 ? 0.0 : atan2(b->vertices[far][0], b->vertices[far][2]) - atan2(a->vertices[far][0], a->vertices[far][2]);
    const double c = cos(*angle), s = sin(*angle);
    for (int v = 0; v < a->vertex_count; ++v) {
        const double x = a->vertices[v][0], y = a->vertices[v][1], z = a->vertices[v][2];
        const double dx = x * c + z * s - b->vertices[v][0], dy = y - b->vertices[v][1], dz = z * c - x * s - b->vertices[v][2];
        if (dx * dx + dy * dy + dz * dz > within * within) return 0;
    }
    return 1;
}

/* 1 when the polygon stands up; its middle and width on the ground */
static int upright(const Nfs2Shape *s, const Nfs2Polygon *p, double middle[2], double *width)
{
    const uint16_t *q = p->vertex;
    double u[3], w[3];
    for (int k = 0; k < 3; ++k) {   /* the diagonals: the normal of a quadrilateral, or of a triangle said as one */
        u[k] = (double)s->vertices[q[2]][k] - s->vertices[q[0]][k];
        w[k] = (double)s->vertices[q[3]][k] - s->vertices[q[1]][k];
    }
    const double n[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] };
    const double length = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    middle[0] = middle[1] = *width = 0;
    for (int i = 0; i < 4; ++i) {
        middle[0] += s->vertices[q[i]][0] / 4.0, middle[1] += s->vertices[q[i]][2] / 4.0;
        for (int k = i + 1; k < 4; ++k) {
            const double across = hypot(s->vertices[q[i]][0] - s->vertices[q[k]][0], s->vertices[q[i]][2] - s->vertices[q[k]][2]);
            if (across > *width) *width = across;
        }
    }
    return length > 0 && fabs(n[1]) < UPRIGHT * length;
}

int nfs2_trunk(const Nfs2Shape *s)
{
    if (s->polygon_count != PLANES_MOST) return -1;
    double middle[2], width;
    for (int i = 0; i < PLANES_MOST; ++i)
        if (!upright(s, &s->polygons[i], middle, &width) || s->polygons[i].texture != s->polygons[0].texture) return -1;
    int shared[4], count = 0;   /* the first plane's vertices the others have too */
    for (int k = 0; k < 4; ++k) {
        const uint16_t v = s->polygons[0].vertex[k];
        int all = 1;
        for (int i = 1; i < PLANES_MOST; ++i) {
            const uint16_t *q = s->polygons[i].vertex;
            all &= q[0] == v || q[1] == v || q[2] == v || q[3] == v;
        }
        if (all) shared[count++] = v;
    }
    for (int i = 1; i < count; ++i)   /* an edge that stands up, not a corner said twice */
        if (fabs((double)s->vertices[shared[i]][1] - s->vertices[shared[0]][1]) > 0.5) return shared[0];
    return -1;
}

/* a low run of upright quadrilaterals in one picture: a fence or a guardrail */
static int is_fence(const Nfs2Shape *s)
{
    for (int i = 0; i < s->polygon_count; ++i) {
        double middle[2], width;
        const Nfs2Polygon *p = &s->polygons[i];
        if (p->texture != s->polygons[0].texture || !upright(s, p, middle, &width)) return 0;
        const float *a = s->vertices[p->vertex[0]], *b = s->vertices[p->vertex[1]], *c = s->vertices[p->vertex[2]], *d = s->vertices[p->vertex[3]];
        const double u[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] }, v[3] = { d[0] - b[0], d[1] - b[1], d[2] - b[2] };
        const double nx = u[1] * v[2] - u[2] * v[1], ny = u[2] * v[0] - u[0] * v[2], nz = u[0] * v[1] - u[1] * v[0];
        const double tall = sqrt(nx * nx + ny * ny + nz * nz) / 2 / width;   /* its area for each metre, whatever the road climbs */
        if (width <= 0 || tall > FENCE_TALL_M || width < FENCE_LONG * tall) return 0;
    }
    return s->polygon_count > 0;
}

int nfs2_is_billboard(const Nfs2Shape *s)
{
    if (nfs2_trunk(s) >= 0) return 1;
    if (is_fence(s)) return 0;
    if (s->polygon_count < 1 || s->polygon_count > PLANES_MOST) return 0;
    double middle[PLANES_MOST][2], width[PLANES_MOST], centre[2] = { 0, 0 };
    for (int i = 0; i < s->polygon_count; ++i) {
        if (!upright(s, &s->polygons[i], middle[i], &width[i]) || s->polygons[i].texture != s->polygons[0].texture) return 0;
        centre[0] += middle[i][0] / s->polygon_count, centre[1] += middle[i][1] / s->polygon_count;
    }
    for (int i = 0; i < s->polygon_count; ++i)   /* planes that cross, not walls that meet at their edges */
        if (hypot(middle[i][0] - centre[0], middle[i][1] - centre[1]) > CROSS_WITHIN * width[i]) return 0;
    return 1;
}

static double height_of(const Nfs2Shape *s)
{
    double low = 0, high = 0;
    for (int v = 0; v < s->vertex_count; ++v) {
        if (v == 0 || s->vertices[v][1] < low) low = s->vertices[v][1];
        if (v == 0 || s->vertices[v][1] > high) high = s->vertices[v][1];
    }
    return high - low;
}

/* 1 when both are trees of one picture, near enough in height to be drawn as one */
static int same_tree(const Nfs2Shape *a, const Nfs2Shape *b)
{
    if (a->polygon_count < 2 || b->polygon_count < 2 || !nfs2_is_billboard(a) || !nfs2_is_billboard(b) || a->polygons[0].texture != b->polygons[0].texture) return 0;
    const double x = height_of(a), y = height_of(b);
    return x <= HEIGHTS_WITHIN * y && y <= HEIGHTS_WITHIN * x;
}

/* the largest of the shape's three extents */
static double size_of(const Nfs2Shape *s)
{
    double most = 0;
    for (int k = 0; k < 3 && s->vertex_count > 0; ++k) {
        double low = s->vertices[0][k], high = low;
        for (int v = 1; v < s->vertex_count; ++v) {
            if (s->vertices[v][k] < low) low = s->vertices[v][k];
            if (s->vertices[v][k] > high) high = s->vertices[v][k];
        }
        if (high - low > most) most = high - low;
    }
    return most;
}

static int nearest(const double (*road)[3], int count, const double *at, double *distance)
{
    int best = 0;
    double least = -1;
    for (int i = 0; i < count; ++i) {
        const double dx = road[i][0] - at[0], dz = road[i][2] - at[2], d = dx * dx + dz * dz;
        if (least < 0 || d < least) least = d, best = i;
    }
    *distance = sqrt(least);
    return best;
}

/* the road point a thing at `at` is painted with: the nearest one, or the one before it when the thing stands short of the nearest, on the stretch
 * behind it, whose ground would else be painted over its foot */
static int stands_on(const double (*road)[3], int closest, const double *at)
{
    if (closest == 0) return 0;
    const double *const p = road[closest], *const q = road[closest - 1];
    return (at[0] - p[0]) * (p[0] - q[0]) + (at[2] - p[2]) * (p[2] - q[2]) < 0 ? closest - 1 : closest;
}

/* the area of the shape's polygons, in m2 */
static double area_of(const Nfs2Shape *s)
{
    double area = 0;
    for (int i = 0; i < s->polygon_count; ++i) {
        const uint16_t *q = s->polygons[i].vertex;
        double u[3], w[3];
        for (int k = 0; k < 3; ++k) {   /* the diagonals, as upright() */
            u[k] = (double)s->vertices[q[2]][k] - s->vertices[q[0]][k];
            w[k] = (double)s->vertices[q[3]][k] - s->vertices[q[1]][k];
        }
        const double n[3] = { u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0] };
        area += sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) / 2;
    }
    return area;
}

/* the middle of an object on the ground, how far it reaches from there, and how high its top is over the road nearest to it */
typedef struct { double x, z, reach, top, off; } Stand;

static Stand stands(const Nfs2Shape *s, const double *position, const double (*road)[3], int count)
{
    double low[3] = { 0, 0, 0 }, high[3] = { 0, 0, 0 };
    for (int v = 0; v < s->vertex_count; ++v)
        for (int k = 0; k < 3; ++k) {
            if (v == 0 || s->vertices[v][k] < low[k]) low[k] = s->vertices[v][k];
            if (v == 0 || s->vertices[v][k] > high[k]) high[k] = s->vertices[v][k];
        }
    Stand at = { position[0] + (low[0] + high[0]) / 2, position[2] + (low[2] + high[2]) / 2, fmax(high[0] - low[0], high[2] - low[2]) / 2, 0, 0 };
    const double middle[3] = { at.x, 0, at.z };
    const int node = nearest(road, count, middle, &at.off);
    at.top = position[1] + high[1] - road[node][1];
    return at;
}

/* 1 for every object that stands over the road, or beside one that does: a bridge, a gateway, the houses under a banner. A tree's leaves are not it.
 * NULL: out of memory */
static uint8_t *landmarks(const Nfs2Objects *objects, const double (*road)[3], int count)
{
    const int n = objects->placement_count;
    uint8_t *is = calloc((size_t)n + 1, 1);
    Stand *at = malloc(((size_t)n + 1) * sizeof *at);
    if (is == NULL || at == NULL) return free(is), free(at), NULL;
    for (int i = 0; i < n; ++i) {
        const Nfs2Shape *s = &objects->shapes[objects->placements[i].shape];
        at[i] = stands(s, objects->placements[i].position, road, count);
        is[i] = at[i].off <= at[i].reach && at[i].top >= OVER_TOP_M && area_of(s) >= THIN_M * size_of(s) && !(s->polygon_count > 1 && nfs2_is_billboard(s));
    }
    for (int i = 0; i < n; ++i)
        for (int k = 0; is[i] == 1 && k < n; ++k)
            if (!is[k] && at[k].top >= BESIDE_TOP_M && hypot(at[k].x - at[i].x, at[k].z - at[i].z) <= BESIDE_M) is[k] = 2;
    free(at);
    return is;
}

typedef struct {
    Nfs2Kind kind;
    int found;   /* its place among the kinds as met: the tie's order */
} Met;

static int more_seen(const void *a, const void *b)
{
    const Met *x = a, *y = b;
    if (x->kind.weight != y->kind.weight) return x->kind.weight < y->kind.weight ? 1 : -1;
    return x->found - y->found;
}

int nfs2_pick(const Nfs2Objects *objects, const double (*road)[3], int road_count, int max_models, int max_billboards, Nfs2Pick *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    if (road_count <= 0) return exchange_fail(err, "no road to place the objects by"), 0;
    const size_t n = (size_t)objects->placement_count + 1;
    Met *met = malloc(n * sizeof *met);
    Nfs2Chosen *chosen = malloc(n * sizeof *chosen);
    int *place = malloc(n * sizeof *place);   /* a met kind's place among the kept, -1 dropped */
    out->kinds = malloc(n * sizeof *out->kinds);
    uint8_t *landmark = landmarks(objects, road, road_count);
    if (met == NULL || chosen == NULL || place == NULL || out->kinds == NULL || landmark == NULL) {
        free(met), free(chosen), free(place), free(landmark);
        nfs2_pick_free(out);
        return exchange_fail(err, "out of memory"), 0;
    }
    int kinds = 0, count = 0;
    for (int i = 0; i < objects->placement_count; ++i) {
        const Nfs2Placement *at = &objects->placements[i];
        const Nfs2Shape *shape = &objects->shapes[at->shape];
        if (shape->polygon_count == 0) continue;
        int k = 0;
        double angle = 0;
        const int billboard = at->anchor == 0 && nfs2_is_billboard(shape);   /* a stretch of a wall does not turn to the road */
        while (k < kinds && (met[k].kind.billboard != billboard
                             || (!turned(&objects->shapes[met[k].kind.shape], shape, at->anchor > 0 ? MEETING_WITHIN_M : SAME_WITHIN_M, &angle) && !same_tree(&objects->shapes[met[k].kind.shape], shape))))
            ++k;
        if (k == kinds) {
            met[kinds] = (Met){ { at->shape, billboard, 0 }, kinds };
            ++kinds, angle = 0;
        }
        double distance;
        const int closest = nearest(road, road_count, at->position, &distance);
        const int node = at->anchor > 0 && at->anchor <= road_count ? at->anchor - 1 : stands_on(road, closest, at->position);
        const double size = size_of(shape);
        /* a model by the area it shows, so a big thing seen once outranks a small thing repeated, and a long thin one does not count for its length */
        met[k].kind.weight += (landmark[i] ? LANDMARK : 1)
                              * (met[k].kind.billboard ? size / (distance > 1 ? distance : 1) : area_of(shape) / (distance > MODEL_NEAR_M ? distance : MODEL_NEAR_M));
        chosen[count++] = (Nfs2Chosen){ i, k, node, (int)lround(angle / (2 * PI) * 256) & 255 };
    }
    qsort(met, (size_t)kinds, sizeof *met, more_seen);
    int billboards = 0, models = 0;
    for (int i = 0; i < kinds; ++i) place[i] = -1;
    for (int i = 0; i < kinds; ++i)   /* the flat pictures first: cheap, and there are many of them */
        if (met[i].kind.billboard && billboards < max_billboards && billboards < TRACK_SCENERY_PICTURES_MAX) place[met[i].found] = 0, ++billboards;
    for (int i = 0; i < kinds; ++i)   /* a picture past its limit is a model too: better than not there */
        if (place[met[i].found] < 0 && models < max_models && billboards + models < TRACK_SCENERY_PICTURES_MAX)
            place[met[i].found] = 0, met[i].kind.billboard = 0, ++models;
    for (int i = 0; i < kinds; ++i)
        if (place[met[i].found] == 0) place[met[i].found] = out->kind_count, out->kinds[out->kind_count++] = met[i].kind;
    for (int i = 0; i < count; ++i)
        if (place[chosen[i].kind] >= 0) {
            Nfs2Chosen c = chosen[i];
            c.kind = place[c.kind];
            if (out->kinds[c.kind].billboard && objects->shapes[objects->placements[c.placement].shape].polygon_count > 1) c.turn = 0;
            chosen[out->chosen_count++] = c;
        }
    out->left_out = count - out->chosen_count;
    out->chosen = chosen;
    free(met), free(place), free(landmark);
    return 1;
}

/* a piece that may be part of a bigger model: where its middle stands, what it shows, and whether it is taken */
typedef struct {
    double x, z, area;
    int placement, faces, vertices, taken;
} Piece;

static int bigger(const void *a, const void *b)
{
    const Piece *x = a, *y = b;
    if (x->area != y->area) return x->area < y->area ? 1 : -1;
    return x->placement - y->placement;
}

/* the placements that may join: a model, no other of its kind, and no wire */
static int pieces_of(const Nfs2Objects *o, Piece *out)
{
    int count = 0;
    for (int i = 0; i < o->placement_count; ++i) {
        const Nfs2Shape *s = &o->shapes[o->placements[i].shape];
        const double area = area_of(s);
        if (o->placements[i].apart || o->placements[i].anchor > 0 || s->polygon_count == 0 || nfs2_is_billboard(s) || is_fence(s) || area < THIN_M * size_of(s)) continue;
        int again = 0;
        double angle;
        for (int k = 0; !again && k < o->placement_count; ++k) again = k != i && turned(&o->shapes[o->placements[k].shape], s, SAME_WITHIN_M, &angle);
        if (again) continue;
        double low[3] = { 0, 0, 0 }, high[3] = { 0, 0, 0 };
        for (int v = 0; v < s->vertex_count; ++v)
            for (int k = 0; k < 3; ++k) {
                if (v == 0 || s->vertices[v][k] < low[k]) low[k] = s->vertices[v][k];
                if (v == 0 || s->vertices[v][k] > high[k]) high[k] = s->vertices[v][k];
            }
        int faces = s->polygon_count;   /* a back is a face of its own in the model */
        for (int i = 0; i < s->polygon_count; ++i) faces += s->polygons[i].back != NFS2_NO_BACK;
        out[count++] = (Piece){ o->placements[i].position[0] + (low[0] + high[0]) / 2, o->placements[i].position[2] + (low[2] + high[2]) / 2, area,
                                i, faces, s->vertex_count, 0 };
    }
    return count;
}

/* the shape of placement `add` put at the end of `to`, which stands at `origin` */
static void append(Nfs2Shape *to, const double *origin, const Nfs2Objects *o, int add)
{
    const Nfs2Placement *at = &o->placements[add];
    const Nfs2Shape *s = &o->shapes[at->shape];
    for (int v = 0; v < s->vertex_count; ++v)
        for (int k = 0; k < 3; ++k) to->vertices[to->vertex_count + v][k] = (float)(at->position[k] - origin[k] + s->vertices[v][k]);
    for (int i = 0; i < s->polygon_count; ++i) {
        Nfs2Polygon p = s->polygons[i];
        for (int k = 0; k < 4; ++k) p.vertex[k] = (uint16_t)(p.vertex[k] + to->vertex_count);
        to->polygons[to->polygon_count++] = p;
    }
    to->vertex_count += s->vertex_count;
}

int nfs2_join(Nfs2Objects *objects, ExchangeError *err)
{
    const size_t n = (size_t)objects->placement_count + 1;
    Piece *piece = malloc(n * sizeof *piece);
    int *with = malloc(n * sizeof *with);
    uint8_t *gone = calloc(n, 1);
    Nfs2Shape *shapes = realloc(objects->shapes, ((size_t)objects->shape_count + n) * sizeof *shapes);
    if (shapes != NULL) objects->shapes = shapes;
    int ok = piece != NULL && with != NULL && gone != NULL && shapes != NULL;
    const int count = ok ? pieces_of(objects, piece) : 0;
    if (ok) qsort(piece, (size_t)count, sizeof *piece, bigger);
    for (int i = 0; ok && i < count; ++i) {
        if (piece[i].taken) continue;
        int taken = 0, faces = piece[i].faces, vertices = piece[i].vertices;
        for (int k = i + 1; k < count; ++k) {
            if (piece[k].taken || faces + piece[k].faces > TRACK_OBJECT_MAX_POLYGONS || vertices + piece[k].vertices > UINT16_MAX
                || hypot(piece[k].x - piece[i].x, piece[k].z - piece[i].z) > JOIN_M)
                continue;
            piece[k].taken = 1;
            faces += piece[k].faces, vertices += piece[k].vertices;
            with[taken++] = piece[k].placement;
        }
        if (taken == 0) continue;
        Nfs2Shape joined = { malloc((size_t)vertices * sizeof *joined.vertices), malloc((size_t)faces * sizeof *joined.polygons), 0, 0 };
        if (joined.vertices == NULL || joined.polygons == NULL) {
            free(joined.vertices), free(joined.polygons);
            ok = 0;
            break;
        }
        const double *origin = objects->placements[piece[i].placement].position;
        append(&joined, origin, objects, piece[i].placement);
        for (int k = 0; k < taken; ++k) append(&joined, origin, objects, with[k]), gone[with[k]] = 1;
        objects->shapes[objects->shape_count] = joined;
        objects->placements[piece[i].placement].shape = objects->shape_count++;
    }
    int kept = 0;
    for (int i = 0; ok && i < objects->placement_count; ++i)
        if (!gone[i]) objects->placements[kept++] = objects->placements[i];
    if (ok) objects->placement_count = kept;
    free(piece), free(with), free(gone);
    if (!ok) exchange_fail(err, "out of memory");
    return ok;
}

/* the extent on the ground of the corners of polygons [from, to): its lowest and highest x and z */
static void ground_of(const Nfs2Shape *s, int from, int to, double low[2], double high[2])
{
    low[0] = low[1] = 1e30, high[0] = high[1] = -1e30;
    for (int i = from; i < to; ++i)
        for (int k = 0; k < 4; ++k) {
            const float *v = s->vertices[s->polygons[i].vertex[k]];
            for (int a = 0; a < 2; ++a) {
                if (v[2 * a] < low[a]) low[a] = v[2 * a];
                if (v[2 * a] > high[a]) high[a] = v[2 * a];
            }
        }
}

/* polygons [from, to) of a shape as a shape of its own, about the middle of its ground (*x, *z) */
static int cut(const Nfs2Shape *s, int from, int to, Nfs2Shape *out, double *x, double *z)
{
    const int count = to - from;
    *out = (Nfs2Shape){ malloc(4 * (size_t)count * sizeof *out->vertices), malloc((size_t)count * sizeof *out->polygons), 0, count };
    if (out->vertices == NULL || out->polygons == NULL) return free(out->vertices), free(out->polygons), 0;
    double low[2], high[2];
    ground_of(s, from, to, low, high);
    *x = (low[0] + high[0]) / 2, *z = (low[1] + high[1]) / 2;
    for (int i = 0; i < count; ++i) {
        out->polygons[i] = s->polygons[from + i];
        for (int k = 0; k < 4; ++k) {
            float v[3];
            memcpy(v, s->vertices[s->polygons[from + i].vertex[k]], sizeof v);
            v[0] -= (float)*x, v[2] -= (float)*z;
            int at = 0;
            while (at < out->vertex_count && memcmp(out->vertices[at], v, sizeof v) != 0) ++at;
            if (at == out->vertex_count) memcpy(out->vertices[out->vertex_count++], v, sizeof v);
            out->polygons[i].vertex[k] = (uint16_t)at;
        }
    }
    return 1;
}

/* where the piece starting at polygon `from` of a fence ends */
static int piece_end(const Nfs2Shape *s, int from)
{
    int to = from + 1;
    for (; to < s->polygon_count; ++to) {
        double low[2], high[2];
        ground_of(s, from, to + 1, low, high);
        if (hypot(high[0] - low[0], high[1] - low[1]) > FENCE_PIECE_M) break;
    }
    return to;
}

int nfs2_split_fences(Nfs2Objects *o, ExchangeError *err)
{
    const int placements = o->placement_count;
    for (int i = 0; i < placements; ++i) {
        const Nfs2Placement at = o->placements[i];
        const Nfs2Shape long_one = o->shapes[at.shape];
        if (at.anchor > 0 || !is_fence(&long_one) || piece_end(&long_one, 0) == long_one.polygon_count) continue;
        for (int from = 0, to; from < long_one.polygon_count; from = to) {
            to = piece_end(&long_one, from);
            Nfs2Shape *shapes = realloc(o->shapes, ((size_t)o->shape_count + 1) * sizeof *shapes);
            if (shapes != NULL) o->shapes = shapes;
            Nfs2Placement *all = realloc(o->placements, ((size_t)o->placement_count + 1) * sizeof *all);
            if (all != NULL) o->placements = all;
            double x, z;
            if (shapes == NULL || all == NULL || !cut(&long_one, from, to, &o->shapes[o->shape_count], &x, &z))
                return exchange_fail(err, "out of memory"), 0;
            Nfs2Placement *out = from == 0 ? &o->placements[i] : &o->placements[o->placement_count++];
            *out = at;
            out->shape = o->shape_count++;
            out->position[0] += x, out->position[2] += z;
        }
    }
    return 1;
}

/* the road points each of the shape's polygons starts (`near`) and is last seen from (`far`); 0 when no vertex stands beside the road. A polygon over
 * a circuit's line counts as starting where it ends. */
static int span_nodes(const Nfs2Shape *s, const double *position, const double (*road)[3], int road_count, int *near, int *far)
{
    int beside = 0;
    for (int i = 0; i < s->polygon_count; ++i) {
        near[i] = road_count, far[i] = 0;
        for (int k = 0; k < 4; ++k) {
            const float *v = s->vertices[s->polygons[i].vertex[k]];
            const double at[3] = { position[0] + v[0], position[1] + v[1], position[2] + v[2] };
            double distance;
            const int closest = nearest(road, road_count, at, &distance), node = stands_on(road, closest, at);
            beside |= distance <= BESIDE_M;
            if (node < near[i]) near[i] = node;
            if (node > far[i]) far[i] = node;
        }
        if (far[i] - near[i] > road_count / 2) near[i] = far[i];
    }
    return beside;
}

/* the polygons of `whole` starting in the stretch from `from`, as a shape of their own, and the far end they are placed at. They are told apart by
 * where they start: a piece is filed behind its rearmost polygon (formats/track_scenery.h), and one a little short of the stretch would file it all
 * in the segment before, which the race no longer draws once the camera is past it. */
static int cut_stretch(const Nfs2Shape *whole, const Nfs2Placement *at, const int *near, const int *far, int from, const double (*road)[3], Nfs2Shape *out, Nfs2Placement *place)
{
    int polygons = 0, end = from;
    for (int i = 0; i < whole->polygon_count; ++i)
        if (near[i] >= from && near[i] < from + STRETCH_NODES) {
            ++polygons;
            if (far[i] > end) end = far[i];
        }
    if (polygons == 0) return 0;
    int *moved = malloc(((size_t)whole->vertex_count + 1) * sizeof *moved);
    *out = (Nfs2Shape){ malloc(((size_t)whole->vertex_count + 1) * sizeof *out->vertices), malloc((size_t)polygons * sizeof *out->polygons), 0, 0 };
    if (moved == NULL || out->vertices == NULL || out->polygons == NULL) {
        free(moved), free(out->vertices), free(out->polygons);
        return -1;
    }
    *place = (Nfs2Placement){ { road[end][0], at->position[1], road[end][2] }, 0, end + 1, at->apart };
    memset(moved, -1, (size_t)whole->vertex_count * sizeof *moved);
    for (int i = 0; i < whole->polygon_count; ++i) {
        if (near[i] < from || near[i] >= from + STRETCH_NODES) continue;
        Nfs2Polygon p = whole->polygons[i];
        for (int k = 0; k < 4; ++k) {
            const int v = p.vertex[k];
            if (moved[v] < 0) {   /* the vertices stay shared: the game tells a closed board by its edges */
                for (int j = 0; j < 3; ++j) out->vertices[out->vertex_count][j] = (float)(at->position[j] - place->position[j] + whole->vertices[v][j]);
                moved[v] = out->vertex_count++;
            }
            p.vertex[k] = (uint16_t)moved[v];
        }
        out->polygons[out->polygon_count++] = p;
    }
    free(moved);
    return 1;
}

int nfs2_stretch(Nfs2Objects *objects, const double (*road)[3], int road_count, ExchangeError *err)
{
    const int count = objects->placement_count;
    size_t most = 1;   /* stretches there can be: one a polygon */
    for (int i = 0; i < count; ++i) most += (size_t)objects->shapes[objects->placements[i].shape].polygon_count;
    Nfs2Shape *shapes = realloc(objects->shapes, ((size_t)objects->shape_count + most) * sizeof *shapes);
    if (shapes != NULL) objects->shapes = shapes;
    Nfs2Placement *placements = realloc(objects->placements, ((size_t)count + most) * sizeof *placements);
    if (placements != NULL) objects->placements = placements;
    int *far = malloc(2 * most * sizeof *far), *near = far == NULL ? NULL : far + most;
    int ok = shapes != NULL && placements != NULL && far != NULL;
    for (int i = 0; ok && road_count > 0 && i < count; ++i) {
        const Nfs2Placement at = objects->placements[i];
        const Nfs2Shape whole = objects->shapes[at.shape];
        if (at.anchor != 0 || whole.polygon_count == 0 || nfs2_is_billboard(&whole) || !span_nodes(&whole, at.position, road, road_count, near, far)) continue;
        int first = 1;
        for (int from = 0; ok && from < road_count; from += STRETCH_NODES) {
            Nfs2Placement place;
            const int made = cut_stretch(&whole, &at, near, far, from, road, &objects->shapes[objects->shape_count], &place);
            if (made == 0) continue;
            if (made < 0) { ok = 0; break; }
            place.shape = objects->shape_count++;
            objects->placements[first ? i : objects->placement_count++] = place;
            first = 0;
        }
    }
    free(far);
    if (!ok) exchange_fail(err, "out of memory");
    return ok;
}

void nfs2_pick_free(Nfs2Pick *p)
{
    free(p->kinds);
    free(p->chosen);
    memset(p, 0, sizeof *p);
}
