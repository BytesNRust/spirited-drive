/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See car_box.h. */
#include "formats/car_box.h"

#include "formats/chunk.h"
#include "formats/qfs.h"

#include <stdlib.h>

enum { BINS = 20, COUNTS = 3 };   /* a mirror lies in one twentieth of the length, two when it straddles a line */

static int32_t across(int32_t x) { return x < 0 ? -x : x; }

/* the surface from `a` to `b` given to the twentieths of the length it crosses, with the |x| it has inside each */
static void cover(int32_t widest[BINS], int64_t least, int64_t length, const MeshVertex *a, const MeshVertex *b)
{
    if (a->z > b->z) { const MeshVertex *t = a; a = b; b = t; }
    for (int i = 0; i < BINS; i++) {
        const int64_t from = least + length * i / BINS, to = least + length * (i + 1) / BINS;
        if (b->z < from || a->z > to || (a->z != b->z && (b->z == from || a->z == to))) continue;
        int32_t x = across(a->x) > across(b->x) ? across(a->x) : across(b->x);
        if (a->z != b->z) {
            const int64_t near = a->z > from ? a->z : from, far = b->z < to ? b->z : to, run = (int64_t)b->z - a->z;
            const int32_t at_near = across((int32_t)(a->x + ((int64_t)b->x - a->x) * (near - a->z) / run));
            const int32_t at_far = across((int32_t)(a->x + ((int64_t)b->x - a->x) * (far - a->z) / run));
            x = at_near > at_far ? at_near : at_far;
        }
        if (x > widest[i]) widest[i] = x;
    }
}

int32_t car_box_half_width(const MeshVertex *v, uint32_t vertices, const uint32_t (*edges)[2], uint32_t edge_count)
{
    if (vertices == 0) return 0;
    int64_t least = v[0].z, most = v[0].z;
    for (uint32_t i = 1; i < vertices; i++) {
        if (v[i].z < least) least = v[i].z;
        if (v[i].z > most) most = v[i].z;
    }
    int32_t widest[BINS] = { 0 };
    for (uint32_t i = 0; i < edge_count; i++)
        if (edges[i][0] < vertices && edges[i][1] < vertices) cover(widest, least, most - least, &v[edges[i][0]], &v[edges[i][1]]);
    for (int i = 1; i < BINS; i++)   /* widest first */
        for (int k = i; k > 0 && widest[k] > widest[k - 1]; k--) {
            const int32_t t = widest[k];
            widest[k] = widest[k - 1], widest[k - 1] = t;
        }
    return widest[COUNTS - 1];
}

enum { SIZE_SHIFT = 9 };   /* the model's units to the race's (car_model_size) */

/* the mesh's size as the race takes it (its first unknown_14 vertices, from 0), the width over the edges */
static int measure(const Mesh *m, int32_t half[3])
{
    const uint32_t count = m->unknown_14 < m->vertex_count ? m->unknown_14 : m->vertex_count;
    MeshVertex *v = malloc((count ? count : 1) * sizeof *v);
    uint32_t (*edges)[2] = malloc((m->polygon_count ? m->polygon_count : 1) * 4 * sizeof *edges);
    int ok = v != NULL && edges != NULL;
    int32_t least[3] = { 0, 0, 0 }, most[3] = { 0, 0, 0 };
    for (uint32_t i = 0; ok && i < count; i++) {
        ok = mesh_vertex(m, i, &v[i]) == MESH_OK;
        const int32_t at[3] = { v[i].x, v[i].y, v[i].z };
        for (int k = 0; ok && k < 3; k++) {
            if (at[k] < least[k]) least[k] = at[k];
            if (at[k] > most[k]) most[k] = at[k];
        }
    }
    uint32_t n = 0;
    for (uint32_t i = 0; ok && i < m->polygon_count; i++) {
        MeshPolygon p;
        uint32_t corner[4], uv[4];
        if (mesh_polygon(m, i, &p) != MESH_OK || mesh_polygon_corners(m, &p, corner, uv) != MESH_OK) continue;
        const int corners = p.flags & 7;
        for (int k = 0; corners <= 4 && k < corners; k++, n++) edges[n][0] = corner[k], edges[n][1] = corner[(k + 1) % corners];
    }
    if (ok) {
        half[0] = car_box_half_width(v, count, (const uint32_t (*)[2])edges, n) * (1 << SIZE_SHIFT);
        for (int k = 1; k < 3; k++) half[k] = (int32_t)((((int64_t)most[k] - least[k]) << SIZE_SHIFT) / 2);
        ok = half[0] > 0 && half[1] > 0 && half[2] > 0;
    }
    free(v), free(edges);
    return ok;
}

int car_box_measure(const uint8_t *cfm, size_t size, int32_t half[3])
{
    uint8_t *unpacked = NULL;
    size_t unpacked_size = 0;
    if (qfs_is_compressed(cfm, size)) {
        if (qfs_decompressed_size(cfm, size, &unpacked_size) != QFS_OK || (unpacked = malloc(unpacked_size ? unpacked_size : 1)) == NULL ||
            qfs_decompress(cfm, size, unpacked, unpacked_size) != QFS_OK) {
            free(unpacked);
            return 0;
        }
        cfm = unpacked, size = unpacked_size;
    }
    Chunk root, chunk;
    Mesh m;
    const int ok = chunk_open(&root, cfm, size) == CHUNK_OK && chunk_child(&root, 0, &chunk) == CHUNK_OK && mesh_open(&m, &chunk) == MESH_OK &&
                   measure(&m, half);
    free(unpacked);
    return ok;
}

static void put_i32(uint8_t *record, int at, int32_t value)
{
    for (int i = 0; i < 4; i++) record[at + i] = (uint8_t)((uint32_t)value >> (8 * i));
}

void car_box_apply(const int32_t half[3], uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE])
{
    put_i32(pdn, 0, half[0]);
    if (pdn_i32(pdn, 4) == 0) put_i32(pdn, 4, half[1]);   /* a traffic car's has no size at all */
    put_i32(pdn, 8, half[2]);
    put_i32(pbs, 0x2e4, 2 * half[2]);
    put_i32(pbs, 0x2e8, 2 * half[0]);
}
