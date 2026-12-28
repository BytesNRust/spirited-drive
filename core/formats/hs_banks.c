/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/hs_banks.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define REACH_M 40.0   /* from the road; farther the ground does not go */
#define FOREST_REACH_M 50.0 /* a tall wall goes farther: the ground never draws one, the hill behind would be bare */
#define ROOF_M 8       /* from the road's middle: a gentle face farther than this is a ledge or a hill's top, not a roof over the road */
#define WALL_LIE 0.25   /* |y| of the normal of a wall a ledge rests on, at most: a gentler bank holds no ledge */
#define LEDGE_GAP_M 1.5 /* under the ledge the wall may stop */
#define RISE_M 1.5     /* over the road: lower is a kerb or a verge's swell */
#define STEEP 0.7      /* |y| of a standing face's unit normal, at most */
#define RAIL_M 2.5      /* an upright face this low at most is a guard rail or a fence, */
#define RAIL_UP_M 0.5   /* reaching this far over the road, */
#define RAIL_REACH_M 20.0 /* and this near it */
#define JOIN_M 0.1        /* corners this near are one */
#define CARRIED_LIE 0.5   /* what carries a rail on may lean this far */
#define BOARD_LIE 0.36  /* a low face may lean this far, as the boards along a wall do */
#define FOOT_UP_M 2.0   /* a corner this near the road's height, */
#define FOOT_DOWN_M 1.0 /* over or under, is a standing face's foot */
enum { STRETCH_NODES = 8, FACES_A_SHAPE = 200 };

typedef struct {
    int quad, node, group;   /* the road's node nearest it; group: its stretch and side */
    double lie, near, low, high;   /* near: m from the road's middle; low, high: over the road's height there */
} Face;

/* |y| of the face's unit normal; 1 for a face of no area, which is left where it is */
static double lie_of(const Nfs3Quad *q)
{
    double a[3], b[3];
    for (int k = 0; k < 3; ++k) a[k] = (double)q->corner[2][k] - q->corner[0][k], b[k] = (double)q->corner[3][k] - q->corner[1][k];
    const double n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    const double length = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    return length > 0 ? fabs(n[1]) / length : 1;
}

/* the road's place nearest the quad's middle: f's node, near and group, and its heights over the road there; 0 with no road or farther than `reach` */
static int beside(const Nfs3Quad *q, const double (*road)[3], int road_count, double reach, Face *f)
{
    double mid[3] = { 0, 0, 0 }, low = q->corner[0][1], high = low;
    for (int k = 0; k < 3; ++k)
        for (int v = 0; v < 4; ++v) mid[k] += (double)q->corner[v][k] / 4;
    for (int v = 1; v < 4; ++v) low = fmin(low, q->corner[v][1]), high = fmax(high, q->corner[v][1]);
    double near = INFINITY;
    int node = -1;
    for (int i = 0; i < road_count; ++i) {
        const double d = hypot(mid[0] - road[i][0], mid[2] - road[i][2]);
        if (d < near) near = d, node = i;
    }
    if (node < 0 || !(near <= reach)) return 0;
    const int next = node + 1 < road_count ? node + 1 : node, prev = next > node ? node : node - 1;
    const double *a = road[prev < 0 ? 0 : prev], *b = road[next];
    const int side = (b[0] - a[0]) * (mid[2] - road[node][2]) - (b[2] - a[2]) * (mid[0] - road[node][0]) > 0;
    f->node = node;
    f->lie = lie_of(q), f->near = near;
    f->low = low - road[node][1], f->high = high - road[node][1];
    f->group = 2 * (node / STRETCH_NODES) + side;
    return 1;
}

/* 1 and *f when the quad is a cliff's or a bank's: standing and rising over the road, or wholly above it; farther than REACH_M only a tall wall is */
static int rises(const Nfs3Quad *q, const double (*road)[3], int road_count, Face *f)
{
    if (!beside(q, road, road_count, FOREST_REACH_M, f) || !(f->high > RISE_M)) return 0;
    if (f->near > REACH_M && !(f->lie <= WALL_LIE && f->high - f->low > ROOF_M)) return 0;
    return f->lie <= STEEP || f->low > RISE_M;
}

/* a board along a wall: low, leaning back past what a wall does */
static int leans(double lie, double tall) { return lie > WALL_LIE && lie <= BOARD_LIE && tall <= RAIL_M; }
static int board(const Face *f) { return leans(f->lie, f->high - f->low) && f->low <= RISE_M; }

int hs_board(const Nfs3Quad *q)
{
    double low = q->corner[0][1], high = low;
    for (int v = 1; v < 4; ++v) low = fmin(low, q->corner[v][1]), high = fmax(high, q->corner[v][1]);
    return leans(lie_of(q), high - low);
}

/* a standing face's foot corners narrow the room beside the road places they are nearest to */
static void stand_at(const Nfs3Quad *q, const double (*road)[3], int road_count, double (*feet)[2])
{
    for (int v = 0; v < 4; ++v) {
        double near = INFINITY;
        int node = 0;
        for (int i = 0; i < road_count; ++i) {
            const double d = hypot(q->corner[v][0] - road[i][0], q->corner[v][2] - road[i][2]);
            if (d < near) near = d, node = i;
        }
        const double up = q->corner[v][1] - road[node][1];
        if (up > FOOT_UP_M || up < -FOOT_DOWN_M) continue;
        const int next = node + 1 < road_count ? node + 1 : node, prev = next > node ? node : node - 1;
        const double *a = road[prev < 0 ? 0 : prev], *b = road[next];
        const int right = !((b[0] - a[0]) * (q->corner[v][2] - road[node][2]) - (b[2] - a[2]) * (q->corner[v][0] - road[node][0]) > 0);
        feet[node][right] = fmin(feet[node][right], near);
    }
}

static int by_group(const void *x, const void *y)
{
    const Face *a = x, *b = y;
    if (a->group != b->group) return a->group < b->group ? -1 : 1;
    return a->node != b->node ? (a->node < b->node ? -1 : 1) : a->quad - b->quad;
}

/* the `count` faces as one object */
enum { HALF_TURN = 0x30 };

static int add_faces(Nfs3Frd *frd, const Nfs3Quad *quads, const Face *face, int count)
{
    Nfs3Object *o = nfs3_frd_add_object(frd, 4 * count, count);
    if (o == NULL) return 0;
    /* it stands at its far end, the last face's middle: the race drops a whole model whose own place is behind the car */
    const Nfs3Quad *last = &quads[face[count - 1].quad];
    o->position[0] = o->position[2] = 0, o->position[1] = INFINITY;
    for (int v = 0; v < 4; ++v) o->position[0] += (double)last->corner[v][0] / 4, o->position[2] += (double)last->corner[v][2] / 4;
    for (int i = 0; i < count; ++i)
        for (int v = 0; v < 4; ++v) o->position[1] = fmin(o->position[1], quads[face[i].quad].corner[v][1]);
    for (int i = 0; i < count; ++i) {
        const Nfs3Quad *q = &quads[face[i].quad];
        for (int v = 0; v < 4; ++v) {
            for (int k = 0; k < 3; ++k) o->vertices[4 * i + v][k] = (float)(q->corner[v][k] - o->position[k]);
            o->polygons[i].vertex[v] = (uint16_t)(4 * i + v);
        }
        /* a ground quad's vertices come in its picture's order (its cliffs and banks are drawn that way on disc), except where both of these bits say the
         * picture is half a turn round: boards whose vertices start at their foot. One bit alone would be a mirror, which a turn cannot say: left as it is */
        const int turned = (q->texture_flags & HALF_TURN) == HALF_TURN;
        o->polygons[i].texture = (uint16_t)(4 * (q->texture % (UINT16_MAX / 4)) + (turned ? 2 : 0));
    }
    return 1;
}

/* `face` in the order of by_group: the end of the shape that starts at i */
static int shape_end(const Face *face, int i, int count)
{
    int end = i + 1;
    while (end < count && end - i < FACES_A_SHAPE && face[end].group == face[i].group) ++end;
    return end;
}

static int by_nearness(const void *x, const void *y)
{
    const Face *a = x, *b = y;
    return a->near != b->near ? (a->near < b->near ? -1 : 1) : a->quad - b->quad;
}

/* 1 when a support of face i's side, at most two nodes along, stands in front of it and reaches it */
static int rests(const Face *face, const uint8_t *support, int i)
{
    const Face *f = &face[i];
    for (int j = 0; j < i; ++j) {
        const Face *under = &face[j];
        if (support[j] && under->group % 2 == f->group % 2 && abs(under->node - f->node) <= 2 && under->near < f->near && under->high >= f->low - LEDGE_GAP_M) return 1;
    }
    return 0;
}

/* a far gentle face leaves the ground only as a cliff's ledge: it rests on a wall, or on a leaning bank that rests on one in turn. A hill's top with none
 * stays: without it the ground beside the road folds into slabs (PARK's start). `face` in the order of by_nearness: what holds a face comes before it */
static void backed(const Face *face, int count, uint8_t *support, uint8_t *keep)
{
    for (int i = 0; i < count; ++i) {
        const Face *f = &face[i];
        support[i] = (uint8_t)(f->lie <= WALL_LIE || (f->lie <= STEEP && rests(face, support, i)));
        keep[i] = (uint8_t)(f->lie <= STEEP || f->near <= ROOF_M || rests(face, support, i));
    }
}

int hs_banks(Nfs3Frd *frd, const double (*road)[3], int road_count, int (*solid)(void *context, unsigned texture), void *context, double (*feet)[2])
{
    for (int i = 0; feet != NULL && i < road_count; ++i) feet[i][0] = feet[i][1] = INFINITY;
    Face *face = malloc(((size_t)frd->quad_count + 1) * sizeof *face);
    uint8_t *taken = calloc((size_t)frd->quad_count + 1, 1);
    int ok = face != NULL && taken != NULL, count = 0;
    for (int i = 0; ok && i < frd->quad_count; ++i) {
        Face *f = &face[count];
        if (!rises(&frd->quads[i], road, road_count, f) || board(f)) continue;
        /* a forest's wall is see-through and tall: the ground's dressing raises only a fence's height of it */
        if (solid(context, frd->quads[i].texture) || (f->lie <= WALL_LIE && f->high - f->low > ROOF_M)) face[count++].quad = i;
        else if (f->lie <= WALL_LIE && f->low > ROOF_M) taken[i] = 1;   /* a forest's wall up a hill: left in, the ground climbs to its top */
    }
    /* judged against every face found, then dropped in one pass */
    uint8_t *keep = ok ? malloc(2 * (size_t)count + 1) : NULL;   /* and after them, the faces that hold others */
    ok = ok && keep != NULL;
    if (ok) qsort(face, (size_t)count, sizeof *face, by_nearness), backed(face, count, keep + count, keep);
    int kept = 0;
    for (int i = 0; ok && i < count; ++i)
        if (keep[i]) face[kept++] = face[i];
    count = ok ? kept : 0;
    free(keep);
    if (ok) qsort(face, (size_t)count, sizeof *face, by_group);
    for (int i = 0, end; ok && i < count; i = end) {
        end = shape_end(face, i, count);
        if (end - i < 2) continue;   /* a face alone would be a flat picture, which turns to face the road */
        ok = add_faces(frd, frd->quads, &face[i], end - i);
        for (int k = i; ok && k < end; ++k) {
            const Nfs3Quad *q = &frd->quads[face[k].quad];
            taken[face[k].quad] = 1;
            if (feet != NULL && lie_of(q) <= STEEP) stand_at(q, road, road_count, feet);
        }
    }
    if (ok) {
        int kept = 0;
        for (int i = 0; i < frd->quad_count; ++i)
            if (!taken[i]) frd->quads[kept++] = frd->quads[i];
        frd->quad_count = kept;
    }
    free(face), free(taken);
    return ok;
}

/* two faces of one picture that share an edge: one goes on into the other */
static int carries_on(const Nfs3Quad *a, const Nfs3Quad *b)
{
    int shared = 0;
    for (int v = 0; a->texture == b->texture && v < 4; ++v)
        for (int w = 0; w < 4; ++w)
            if (hypot(a->corner[v][0] - b->corner[w][0], a->corner[v][2] - b->corner[w][2]) < JOIN_M && fabs(a->corner[v][1] - b->corner[w][1]) < JOIN_M) {
                ++shared;
                break;
            }
    return shared >= 2;
}

/* on a banked road a barrier goes down (or up) with the road's side, past the heights a rail is known by: what carries a rail on is rail too */
static void carry_on(const Nfs3Frd *quads, Face *face, int *count, Face *past, int past_count)
{
    for (int i = 0; i < *count; ++i)   /* the list grows as it is walked: each new face is looked from too */
        for (int k = 0; k < past_count; ++k)
            if (past[k].quad >= 0 && carries_on(&quads->quads[face[i].quad], &quads->quads[past[k].quad])) {
                face[(*count)++] = past[k];
                past[k].quad = -1;
            }
}

int hs_rails(Nfs3Frd *out, const Nfs3Frd *quads, const uint8_t *shown, const double (*road)[3], int road_count)
{
    Face *face = malloc(((size_t)quads->quad_count + 1) * sizeof *face);
    Face *dressed = malloc(((size_t)quads->quad_count + 1) * sizeof *dressed);
    Face *past = malloc(((size_t)quads->quad_count + 1) * sizeof *past);
    int ok = face != NULL && dressed != NULL && past != NULL, count = 0, dressed_count = 0, past_count = 0;
    for (int i = 0; ok && i < quads->quad_count; ++i) {
        Face f;
        if (!beside(&quads->quads[i], road, road_count, RAIL_REACH_M, &f)) continue;
        f.quad = i;
        if (shown[i]) dressed[dressed_count++] = f;
        else if (f.lie <= CARRIED_LIE && f.high - f.low <= RAIL_M) {
            if (f.lie <= BOARD_LIE && f.high > RAIL_UP_M && f.low <= RISE_M) face[count++] = f;
            else past[past_count++] = f;
        }
    }
    if (ok) carry_on(quads, face, &count, past, past_count);
    int kept = 0;
    for (int i = 0; ok && i < count; ++i) {
        int theirs = 0;
        for (int k = 0; !theirs && !board(&face[i]) && k < dressed_count; ++k)
            theirs = dressed[k].group == face[i].group && quads->quads[dressed[k].quad].texture == quads->quads[face[i].quad].texture;
        if (!theirs) face[kept++] = face[i];
    }
    count = kept;
    if (ok) qsort(face, (size_t)count, sizeof *face, by_group);
    for (int i = 0, end; ok && i < count; i = end) {
        end = shape_end(face, i, count);
        if (end - i >= 2) ok = add_faces(out, quads->quads, &face[i], end - i);
    }
    free(face), free(dressed), free(past);
    return ok;
}
