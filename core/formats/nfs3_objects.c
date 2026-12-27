/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/nfs3_objects.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* for every texture, the first that shows its picture: a lane mark's is from another file */
static uint16_t *first_of_each_picture(const Nfs3Frd *frd)
{
    uint16_t *first = malloc(((size_t)frd->texture_count + 1) * sizeof *first);
    for (int i = 0; first != NULL && i < frd->texture_count; ++i) {
        const Nfs3Texture *t = &frd->textures[i];
        int k = 0;
        while (k < i && (frd->textures[k].lane != t->lane || frd->textures[k].bitmap != t->bitmap)) ++k;
        first[i] = (uint16_t)k;
    }
    return first;
}

static int distinct_corners(const uint16_t v[4])
{
    int n = 0;
    for (int k = 0; k < 4; ++k) {
        int said = 0;
        for (int j = 0; j < k; ++j) said |= v[j] == v[k];
        n += !said;
    }
    return n;
}

/* the .FRD's u to the right and v down, per vertex, as the corners of a picture */
static uint8_t corners_of(const float uv[8])
{
    int corner[4];
    for (int k = 0; k < 4; ++k) {
        const int right = uv[2 * k] > 0.5f, down = uv[2 * k + 1] > 0.5f;
        corner[k] = (right ^ down) | down << 1;
    }
    return NFS2_CORNERS(corner[0], corner[1], corner[2], corner[3]);
}

static int shape_of(const Nfs3Frd *frd, const Nfs3Object *o, const uint16_t *first, Nfs2Shape *s)
{
    s->vertices = malloc(((size_t)o->vertex_count + 1) * sizeof *s->vertices);
    s->polygons = malloc(((size_t)o->polygon_count + 1) * sizeof *s->polygons);
    if (s->vertices == NULL || s->polygons == NULL) return 0;
    memcpy(s->vertices, o->vertices, (size_t)o->vertex_count * sizeof *s->vertices);
    s->vertex_count = o->vertex_count;
    for (int i = 0; i < o->polygon_count; ++i) {
        const Nfs3Polygon *p = &o->polygons[i];
        if (distinct_corners(p->vertex) < 3) continue;
        Nfs2Polygon *q = &s->polygons[s->polygon_count++];
        /* the .FRD says no more than one side of a polygon; with that side alone the town's houses and the covered bridge's walls are missing from the road */
        *q = (Nfs2Polygon){ first[p->texture], first[p->texture], { p->vertex[0], p->vertex[1], p->vertex[2], p->vertex[3] }, corners_of(frd->textures[p->texture].uv) };
    }
    return 1;
}

int nfs3_objects(const Nfs3Frd *frd, Nfs2Objects *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    uint16_t *first = first_of_each_picture(frd);
    out->shapes = calloc((size_t)frd->object_count + 1, sizeof *out->shapes);
    out->placements = calloc((size_t)frd->object_count + 1, sizeof *out->placements);
    int ok = first != NULL && out->shapes != NULL && out->placements != NULL;
    for (int i = 0; ok && i < frd->object_count; ++i) {
        const Nfs3Object *o = &frd->objects[i];
        ok = shape_of(frd, o, first, &out->shapes[out->shape_count++]);
        Nfs2Placement *at = &out->placements[out->placement_count++];
        memcpy(at->position, o->position, sizeof at->position);
        at->shape = i;
    }
    free(first);
    if (!ok) {
        nfs2_objects_free(out);
        exchange_fail(err, "out of memory");
    }
    return ok;
}

/* the faces the ground's dressing does not show (nfs3_objects_faces) */
#define ROOF_OVER_M 3.0       /* a lying face this high over the road, */
#define ROOF_WITHIN_M 15.0    /* this near it, is a roof */
#define ROW_FROM_M 10.0       /* nearer stand the fences and the raised ground */
#define ROW_TO_M 40.0
#define ROW_HEIGHT_M 8.0      /* taller are the forests' and the hills' walls, which the raised ground stands for */
#define BEHIND_ROOF_M 6.0     /* a roof face this near the road's middle is over it (a bridge, not a bank); what stands farther out beside it, */
#define BEHIND_ROOF_TO_M 40.0 /* and no farther, is behind its walls */
/* The faces of one stretch of road make one shape, roofs and rows together: a track holds 256 kinds, and shapes of their own would push out the objects
 * that stand beside the road. A stretch with a roof over the road makes two, half as long (place_behind). */
enum { FACE_STRETCH_NODES = 32, FACES_A_SHAPE = 200 };
typedef struct {
    int quad, node;   /* the road's node nearest it */
    int over, part;   /* over: a roof over the road itself; part: faces with the same make one shape */
} Face;

/* 1 and *f when the quad is one of them */
static int shown_apart(const Nfs3Quad *q, const double (*road)[3], int road_count, Face *f)
{
    double mid[3] = { 0, 0, 0 }, low = q->corner[0][1], high = low, a[3], b[3];
    for (int k = 0; k < 3; ++k) {
        for (int v = 0; v < 4; ++v) mid[k] += (double)q->corner[v][k] / 4;
        a[k] = (double)q->corner[2][k] - q->corner[0][k], b[k] = (double)q->corner[3][k] - q->corner[1][k];
    }
    for (int v = 1; v < 4; ++v) low = fmin(low, q->corner[v][1]), high = fmax(high, q->corner[v][1]);
    const double n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    const double area = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    double near = INFINITY, road_y = 0;
    for (int i = 0; i < road_count; ++i) {
        const double d = hypot(mid[0] - road[i][0], mid[2] - road[i][2]);
        if (d < near) near = d, road_y = road[i][1], f->node = i;
    }
    if (!(area > 0 && isfinite(near) && fabs(mid[0]) < 1e6 && fabs(mid[2]) < 1e6)) return 0;
    const int roof = fabs(n[1]) >= area / 2 && mid[1] - road_y > ROOF_OVER_M && near < ROOF_WITHIN_M;
    f->over = roof && near <= BEHIND_ROOF_M;
    return roof || (fabs(n[1]) < area / 2 && near >= ROW_FROM_M && near <= ROW_TO_M && high - low <= ROW_HEIGHT_M);
}

static int same_shape(const Face *a, const Face *b) { return a->part == b->part; }

/* the faces, by node: each one's part, two to a stretch of road and the second only where the stretch has a roof over the road */
static void part_faces(Face *face, int count)
{
    for (int i = 0, end; i < count; i = end) {
        const int stretch = face[i].node / FACE_STRETCH_NODES;
        int roofed = 0;
        for (end = i; end < count && face[end].node / FACE_STRETCH_NODES == stretch; ++end) roofed |= face[end].over;
        for (int k = i; k < end; ++k) face[k].part = 2 * stretch + (roofed && face[k].node % FACE_STRETCH_NODES >= FACE_STRETCH_NODES / 2);
    }
}

static int by_node(const void *x, const void *y)
{
    const Face *a = x, *b = y;
    return a->node != b->node ? (a->node < b->node ? -1 : 1) : a->quad - b->quad;
}

/* the `count` faces as one shape and its placement, at the middle of their foot */
static int add_faces(const Nfs3Frd *frd, const uint16_t *first, const Face *face, int count, Nfs2Objects *io)
{
    Nfs2Shape *s = &io->shapes[io->shape_count];
    Nfs2Placement *at = &io->placements[io->placement_count];
    s->vertices = malloc((size_t)count * 4 * sizeof *s->vertices);
    s->polygons = malloc((size_t)count * sizeof *s->polygons);
    if (s->vertices == NULL || s->polygons == NULL) {
        free(s->vertices), free(s->polygons);
        return 0;
    }
    double low[3] = { INFINITY, INFINITY, INFINITY }, high[3] = { -INFINITY, -INFINITY, -INFINITY };
    for (int i = 0; i < count; ++i)
        for (int v = 0; v < 4; ++v)
            for (int k = 0; k < 3; ++k) {
                low[k] = fmin(low[k], frd->quads[face[i].quad].corner[v][k]);
                high[k] = fmax(high[k], frd->quads[face[i].quad].corner[v][k]);
            }
    /* it stands at its far end, the last face's middle: the race drops a whole model whose own place is behind the car */
    const Nfs3Quad *last = &frd->quads[face[count - 1].quad];
    at->position[0] = (last->corner[0][0] + last->corner[1][0] + last->corner[2][0] + last->corner[3][0]) / 4.0;
    at->position[1] = low[1];
    at->position[2] = (last->corner[0][2] + last->corner[1][2] + last->corner[2][2] + last->corner[3][2]) / 4.0;
    at->shape = io->shape_count;
    at->apart = 0;
    at->anchor = face[count - 1].node + 1;   /* drawn from its node on: the last one, or it would vanish while half of it is ahead */
    s->vertex_count = 4 * count, s->polygon_count = count;
    for (int i = 0; i < count; ++i) {
        const Nfs3Quad *q = &frd->quads[face[i].quad];
        const uint16_t base = (uint16_t)(4 * i);
        for (int v = 0; v < 4; ++v)
            for (int k = 0; k < 3; ++k) s->vertices[base + v][k] = (float)(q->corner[v][k] - at->position[k]);
        s->polygons[i] = (Nfs2Polygon){ first[q->texture], first[q->texture], { base, (uint16_t)(base + 1), (uint16_t)(base + 2), (uint16_t)(base + 3) },
                                        corners_of(frd->textures[q->texture].uv) };
    }
    ++io->shape_count, ++io->placement_count;
    return 1;
}

/* The race paints whole models, the farthest node first, and a shape of faces stands at its far end: the objects standing behind its walls would be
 * painted over them. They take the node past the shape's (`anchor`), so they are painted first. */
static void place_behind(Nfs2Objects *io, int objects, int first_node, int last_node, int anchor, const double (*road)[3], int road_count)
{
    for (int i = 0; i < objects; ++i) {
        Nfs2Placement *p = &io->placements[i];
        double near = INFINITY;
        int node = 0;
        for (int k = 0; k < road_count; ++k) {
            const double d = hypot(p->position[0] - road[k][0], p->position[2] - road[k][2]);
            if (d < near) near = d, node = k;
        }
        if (node >= first_node && node <= last_node && near > BEHIND_ROOF_M && near <= BEHIND_ROOF_TO_M) p->anchor = anchor < road_count ? anchor + 1 : road_count;
    }
}

int nfs3_objects_numbered(const Nfs3Frd *frd, int pictures, Nfs2Objects *out, ExchangeError *err)
{
    /* top right, top left, bottom left, bottom right */
    static const float CORNER[4][2] = { { 1, 0 }, { 0, 0 }, { 0, 1 }, { 1, 1 } };
    Nfs3Frd scenery = *frd;
    scenery.texture_count = 4 * pictures;
    scenery.textures = calloc((size_t)scenery.texture_count + 1, sizeof *scenery.textures);
    if (scenery.textures == NULL) {
        memset(out, 0, sizeof *out);
        return exchange_fail(err, "out of memory"), 0;
    }
    for (int i = 0; i < scenery.texture_count; ++i) {
        scenery.textures[i].bitmap = (uint16_t)(i / 4);
        for (int k = 0; k < 4; ++k) memcpy(&scenery.textures[i].uv[2 * ((i % 4 + k) % 4)], CORNER[k], sizeof CORNER[k]);
    }
    const int ok = nfs3_objects(&scenery, out, err);
    free(scenery.textures);
    for (int i = 0; ok && i < out->shape_count; ++i)
        for (int p = 0; p < out->shapes[i].polygon_count; ++p) {
            Nfs2Polygon *q = &out->shapes[i].polygons[p];
            q->texture /= 4, q->back /= 4;
        }
    return ok;
}

int nfs3_objects_faces(const Nfs3Frd *frd, const uint8_t *taken, const double (*road)[3], int road_count, Nfs2Objects *io, ExchangeError *err)
{
    Face *face = malloc(((size_t)frd->quad_count + 1) * sizeof *face);
    uint16_t *first = first_of_each_picture(frd);
    int count = 0, ok = face != NULL && first != NULL;
    for (int i = 0; ok && i < frd->quad_count; ++i)
        if (!taken[i] && frd->quads[i].texture < frd->texture_count && shown_apart(&frd->quads[i], road, road_count, &face[count])) face[count++].quad = i;
    if (ok) {
        qsort(face, (size_t)count, sizeof *face, by_node);
        Nfs2Shape *shapes = realloc(io->shapes, ((size_t)io->shape_count + count + 1) * sizeof *shapes);
        if (shapes != NULL) io->shapes = shapes;
        Nfs2Placement *placements = realloc(io->placements, ((size_t)io->placement_count + count + 1) * sizeof *placements);
        if (placements != NULL) io->placements = placements;
        ok = shapes != NULL && placements != NULL;
        if (ok) part_faces(face, count);
    }
    const int objects = io->placement_count;
    for (int i = 0, end; ok && i < count; i = end) {
        for (end = i + 1; end < count && end - i < FACES_A_SHAPE && same_shape(&face[i], &face[end]); ++end) {}
        /* a face alone would be a flat picture, which turns to face the road */
        if (end - i <= 1) continue;
        ok = add_faces(frd, first, &face[i], end - i, io);
        int low = INT_MAX, high = -1;   /* the nodes the roof over the road runs */
        for (int k = i; k < end; ++k)
            if (face[k].over) low = face[k].node < low ? face[k].node : low, high = face[k].node;
        if (ok && high >= 0) place_behind(io, objects, low, high, io->placements[io->placement_count - 1].anchor, road, road_count);
    }
    free(face), free(first);
    if (!ok) {
        nfs2_objects_free(io);
        exchange_fail(err, "out of memory");
    }
    return ok;
}

/* 1 when the quad is seen from below: the ground's corners go round the other way */
static int faces_down(const Nfs3Quad *q)
{
    const float (*c)[3] = q->corner;
    return (double)(c[2][2] - c[0][2]) * (c[3][0] - c[1][0]) - (double)(c[2][0] - c[0][0]) * (c[3][2] - c[1][2]) > 0;
}

int nfs3_objects_ceilings(const Nfs3Frd *frd, int pictures, const double (*road)[3], int road_count, Nfs2Objects *io, ExchangeError *err)
{
    static const float UV[8] = { 0, 0, 1, 0, 1, 1, 0, 1 };
    Nfs3Frd faces = *frd;
    faces.texture_count = pictures;
    faces.textures = calloc((size_t)pictures + 1, sizeof *faces.textures);
    uint8_t *taken = calloc((size_t)frd->quad_count + 1, 1);
    const int ok = faces.textures != NULL && taken != NULL;
    for (int i = 0; ok && i < pictures; ++i) {
        faces.textures[i].bitmap = (uint16_t)i;
        memcpy(faces.textures[i].uv, UV, sizeof UV);
    }
    for (int i = 0; ok && i < frd->quad_count; ++i) taken[i] = !faces_down(&frd->quads[i]);
    const int done = ok && nfs3_objects_faces(&faces, taken, road, road_count, io, err);
    if (!ok) nfs2_objects_free(io), exchange_fail(err, "out of memory");
    free(faces.textures), free(taken);
    return done;
}
