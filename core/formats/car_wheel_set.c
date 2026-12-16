/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See car_wheel_set.h. */
#include "formats/car_wheel_set.h"

#include "formats/car_import_internal.h"
#include "formats/car_resize.h"
#include "formats/car_texture.h"
#include "formats/car_wheel_art.h"
#include "formats/cfm_build.h"
#include "formats/chunk.h"
#include "formats/mesh.h"
#include "formats/mesh_build.h"
#include "formats/shpi_build.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { BANK_ENTRIES = 256, LEVELS = 2 };

static int mesh_of(const uint8_t *cfm, size_t len, int level, MeshDesc *d, ExchangeError *err)
{
    const uint8_t *child[CFM_CHILDREN];
    size_t clen[CFM_CHILDREN];
    Chunk c;
    Mesh m;
    if (!cfm_describe(cfm, len, child, clen, err)) return 0;
    if (chunk_open(&c, child[2 * level], clen[2 * level]) != CHUNK_OK || mesh_open(&m, &c) != MESH_OK) {
        exchange_fail(err, "the mesh does not open");
        return 0;
    }
    return mesh_describe(&m, d, err);
}

/* the frame `png` fitted to the colours of the level's bank and put in the place of the bitmap `name`, at its width */
static int put_frame(uint8_t **cfm, size_t *len, int level, const char name[4], const CarImportIn *in, int frame, int *made, ExchangeError *err)
{
    const uint8_t *child[CFM_CHILDREN];
    size_t clen[CFM_CHILDREN], n = 0;
    if (!cfm_describe(*cfm, *len, child, clen, err)) return 0;
    ShpiDescEntry *e = malloc(BANK_ENTRIES * sizeof *e);
    if (e == NULL) { exchange_fail(err, "out of memory"); return 0; }
    FileSet frames;
    fileset_init(&frames);
    uint8_t *pixels = NULL, *out = NULL;
    size_t out_len = 0;
    uint16_t w = 0, h = 0;
    int ok = shpi_describe(child[2 * level + 1], clen[2 * level + 1], e, BANK_ENTRIES, &n, err);
    const ShpiDescEntry *was = ok ? ci_bank_find(e, n, name) : NULL, *pal = ok ? ci_bank_find(e, n, "!PAL") : NULL;
    if (ok && was != NULL && pal != NULL) {
        CarTextureStats s;
        CarResizeStats st;
        ok = ci_wheel_pictures(in, was->width, &frames, err) &&
             car_texture_from_png(frames.file[frame].data, frames.file[frame].size, pal->data, pal->type, &pixels, &w, &h, &s, err) &&
             car_resize(*cfm, *len, level, name, w, h, pixels, &out, &out_len, &st, err);
        if (ok) free(*cfm), *cfm = out, *len = out_len, *made += 1;
    }
    fileset_free(&frames);
    free(pixels), free(e);
    return ok;
}

static int pictures(uint8_t **cfm, size_t *len, const CarImportIn *in, ExchangeError *err)
{
    static const char *const LABELS[CAR_WHEEL_FRAMES] = { "tire1", "tire2", "tire3", "tire4" };
    int made = 0, ok = 1;
    for (int level = 0; ok && level < LEVELS; level++) {
        MeshDesc d;
        if (!mesh_of(*cfm, *len, level, &d, err)) return 0;
        char names[CAR_WHEEL_FRAMES][4];
        memset(names, 0, sizeof names);
        for (int k = 0; k < CAR_WHEEL_FRAMES; k++)
            for (uint32_t i = 0; i < d.texture_count; i++)
                if (strncmp(d.textures[i].label, LABELS[k], sizeof d.textures[i].label) == 0) memcpy(names[k], d.textures[i].name, 4);
        mesh_desc_free(&d);
        for (int k = 0; ok && k < CAR_WHEEL_FRAMES; k++) {
            int done = names[k][0] == '\0';
            for (int j = 0; j < k; j++) done = done || memcmp(names[j], names[k], 4) == 0;
            if (!done) ok = put_frame(cfm, len, level, names[k], in, k, &made, err);
        }
    }
    if (ok && made == 0) ok = 0, exchange_fail(err, "the model has no tyre pictures (tire1..tire4)");
    return ok;
}

/* what a vertex is used by */
enum { USED_TYRE = 1, USED_DISC = 2, USED_WALL = 4, USED_OTHER = 8 };

static int use_of(const MeshDesc *d, const MeshDescPolygon *p)
{
    const MeshTexture *t = &d->textures[p->texture];
    if (strncmp(t->label, "frntires", sizeof t->label) == 0 || strncmp(t->label, "rertires", sizeof t->label) == 0) return USED_TYRE;
    if (strncmp(t->name, "circ", sizeof t->name) == 0) return USED_DISC;
    if (strncmp(t->name, "shad", sizeof t->name) == 0) return USED_WALL;
    return USED_OTHER;
}

/* the tyres of one end: their lowest point, their middle along the car and the outer |x| */
typedef struct { int32_t low, back, front, x; } End;

static int32_t scaled(int32_t v, double about, double s) { return (int32_t)lround(about + (v - about) * s); }

static int size_mesh(MeshDesc *d, double s, int *tyres, ExchangeError *err)
{
    uint8_t *use = calloc(d->vertex_count, 1);
    if (use == NULL) { exchange_fail(err, "out of memory"); return 0; }
    End end[2] = { { INT32_MAX, INT32_MAX, INT32_MIN, 0 }, { INT32_MAX, INT32_MAX, INT32_MIN, 0 } };
    for (uint32_t i = 0; i < d->polygon_count; i++) {
        const MeshDescPolygon *p = &d->polygons[i];
        const int u = use_of(d, p);
        for (int k = 0; k < (p->flags & 7); k++) {
            const MeshVertex v = d->vertices[p->vertex[k]];
            use[p->vertex[k]] |= (uint8_t)u;
            if (u != USED_TYRE) continue;
            End *e = &end[v.z < 0];
            e->low = v.y < e->low ? v.y : e->low, e->back = v.z < e->back ? v.z : e->back, e->front = v.z > e->front ? v.z : e->front;
            e->x = abs(v.x) > e->x ? abs(v.x) : e->x;
            *tyres = 1;
        }
    }
    for (uint32_t i = 0; i < d->vertex_count; i++) {
        MeshVertex *v = &d->vertices[i];
        const End *e = &end[v->z < 0];
        if (use[i] == 0 || (use[i] & USED_OTHER) != 0 || e->low == INT32_MAX) continue;
        if ((use[i] & USED_DISC) != 0) v->x = (v->x < 0 ? -1 : 1) * scaled(abs(v->x), e->x, s);
        v->y = scaled(v->y, e->low, s), v->z = scaled(v->z, (e->back + e->front) / 2.0, s);
    }
    for (uint32_t i = 0; i < d->part_count; i++) {
        const MeshDescPart *part = &d->parts[i];
        for (uint32_t k = 0; k < part->count; k++) {
            if ((use[part->vertices[k]] & USED_TYRE) == 0 || (use[part->vertices[k]] & USED_OTHER) != 0) continue;
            MeshVertex *o = &d->vertices[part->first_offset_vertex + k];
            o->x = scaled(o->x, 0, s), o->y = scaled(o->y, 0, s), o->z = scaled(o->z, 0, s);
        }
    }
    free(use);
    return 1;
}

static int size(uint8_t **cfm, size_t *len, int percent, ExchangeError *err)
{
    int tyres = 0;
    for (int level = 0; level < LEVELS; level++) {
        MeshDesc d;
        if (!mesh_of(*cfm, *len, level, &d, err)) return 0;
        uint8_t *mesh = NULL, *out = NULL;
        size_t mesh_len = 0, out_len = 0;
        const uint8_t *child[CFM_CHILDREN];
        size_t clen[CFM_CHILDREN];
        int ok = size_mesh(&d, percent / 100.0, &tyres, err) && mesh_build(&d, &mesh, &mesh_len, err) && cfm_describe(*cfm, *len, child, clen, err);
        if (ok) {
            child[2 * level] = mesh, clen[2 * level] = mesh_len;
            ok = cfm_build(child, clen, &out, &out_len, err);
        }
        mesh_desc_free(&d);
        free(mesh);
        if (!ok) return 0;
        free(*cfm), *cfm = out, *len = out_len;
    }
    if (!tyres) exchange_fail(err, "the model has no wheels (frntires, rertires)");
    return tyres;
}

int car_wheel_set(const uint8_t *cfm, size_t len, const uint8_t *png, size_t png_len, int percent, uint8_t **out, size_t *out_len,
                  ExchangeError *err)
{
    *out = NULL, *out_len = 0;
    uint8_t *made = malloc(len);
    if (made == NULL) { exchange_fail(err, "out of memory"); return 0; }
    memcpy(made, cfm, len);
    CarImportIn in;
    memset(&in, 0, sizeof in);
    in.wheel_png = png, in.wheel_png_len = png_len;
    if ((png_len > 0 && !pictures(&made, &len, &in, err)) || (percent != 100 && !size(&made, &len, percent, err))) {
        free(made);
        return 0;
    }
    *out = made, *out_len = len;
    return 1;
}
