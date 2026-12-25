/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/nfs3_objects.h"

#include <stdlib.h>
#include <string.h>

/* for every texture, the first that shows its picture: a lane mark's is from another file */
enum { STRUCTURE_WIDE_M = 30 };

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

/* 1 if the object is no wider than a structure: the .FRD says no more than one side of a polygon, and the wider sheets of far scenery look right from the road */
static int a_structure(const Nfs3Object *o)
{
    for (int axis = 0; axis < 3; axis += 2) {
        float low = 0, high = 0;
        for (int v = 0; v < o->vertex_count; ++v) {
            if (v == 0 || o->vertices[v][axis] < low) low = o->vertices[v][axis];
            if (v == 0 || o->vertices[v][axis] > high) high = o->vertices[v][axis];
        }
        if (high - low > STRUCTURE_WIDE_M) return 0;
    }
    return 1;
}

static int shape_of(const Nfs3Frd *frd, const Nfs3Object *o, const uint16_t *first, Nfs2Shape *s)
{
    s->vertices = malloc(((size_t)o->vertex_count + 1) * sizeof *s->vertices);
    s->polygons = malloc(((size_t)o->polygon_count + 1) * sizeof *s->polygons);
    if (s->vertices == NULL || s->polygons == NULL) return 0;
    memcpy(s->vertices, o->vertices, (size_t)o->vertex_count * sizeof *s->vertices);
    s->vertex_count = o->vertex_count;
    const int both = a_structure(o);
    for (int i = 0; i < o->polygon_count; ++i) {
        const Nfs3Polygon *p = &o->polygons[i];
        if (distinct_corners(p->vertex) < 3) continue;
        Nfs2Polygon *q = &s->polygons[s->polygon_count++];
        *q = (Nfs2Polygon){ first[p->texture], both ? first[p->texture] : NFS2_NO_BACK, { p->vertex[0], p->vertex[1], p->vertex[2], p->vertex[3] }, corners_of(frd->textures[p->texture].uv) };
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
