/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The formats are described in gt2_model.h; their layout is the one erodozer/gt-godot-importer (MIT) documents. */
#include "formats/gt2_model.h"

#include <stdlib.h>
#include <string.h>

enum {
    WHEELS_AT = 0x10, WHEELS_AT_LONG = 0x20, WHEEL = 8, AFTER_WHEELS = 0x828, LOD_COUNT_HEAD = 28,
    LOD_COUNTS = 12, LOD_TEXTURED = 4 + 44 + 16, LOD_SCALE = 4, SCALE_BASE = 16, SCALE_MOST = 8, VERTEX = 8, NORMAL = 4, FACE = 16, FACE_UV = 12,
    FIXED_ONE = 4096,
    PALETTES_AT = 0x20, LIGHTS_AT = PALETTES_AT + 32 * GT2_PALETTES, PAINT_STRIDE = 0x240, SHEET_AT = 0x43A0, SHEET_BYTES = GT2_SHEET_W / 2 * GT2_SHEET_H
};

/* a place in the file; `ok` falls when a read would run past its end */
typedef struct {
    const uint8_t *d;
    size_t len, at;
    int ok;
} Cursor;

static const uint8_t *take(Cursor *c, size_t n)
{
    static const uint8_t NONE[FACE] = { 0 };
    if (!c->ok || n > c->len - c->at) { c->ok = 0; return NONE; }
    const uint8_t *p = c->d + c->at;
    c->at += n;
    return p;
}

static void skip(Cursor *c, size_t n)
{
    if (!c->ok || n > c->len - c->at) c->ok = 0;
    else c->at += n;
}

static unsigned u16le(const uint8_t *p) { return (unsigned)(p[0] | p[1] << 8); }
static int s16le(const uint8_t *p) { const unsigned u = u16le(p); return u >= 0x8000u ? (int)u - 0x10000 : (int)u; }

static void point(Cursor *c, double scale, float out[3])
{
    const uint8_t *p = take(c, VERTEX);
    for (int k = 0; k < 3; k++) out[k] = (float)(s16le(p + 2 * k) * scale / FIXED_ONE);
}

static int face(Cursor *c, int list, int n_vertices, Gt2Face *f)
{
    memset(f, 0, sizeof *f);
    f->corners = list & 1 ? 4 : 3;
    f->textured = list >= 2;
    const uint8_t *p = take(c, FACE);
    if (!c->ok) return 0;
    for (int k = 0; k < f->corners; k++) {
        f->v[k] = p[k];
        if (p[k] >= n_vertices) return 0;
    }
    f->order = (int)(u16le(p + 4) & 31);
    if (!f->textured) return 1;
    const uint8_t *q = take(c, FACE_UV);
    if (!c->ok) return 0;
    const unsigned pal = u16le(q + 2);
    f->palette = (int)(((pal >> 4) + (pal & 0x3F)) & 15);
    static const int AT[4] = { 0, 4, 8, 10 };
    for (int k = 0; k < f->corners; k++) f->u[k] = q[AT[k]], f->t[k] = q[AT[k] + 1];
    return 1;
}

static int lod_read(Cursor *c, Gt2Lod *out)
{
    const uint8_t *h = take(c, LOD_COUNTS);
    const int nv = (int)u16le(h), nn = (int)u16le(h + 2);
    int count[4] = { (int)u16le(h + 4), (int)u16le(h + 6), 0, 0 };
    const uint8_t *t = take(c, 4);
    count[2] = (int)u16le(t), count[3] = (int)u16le(t + 2);
    skip(c, LOD_TEXTURED - 4);
    const int power = (int)u16le(take(c, LOD_SCALE)) - SCALE_BASE;
    if (!c->ok || nv == 0 || power < -SCALE_MOST || power > SCALE_MOST) return 0;
    const double scale = power >= 0 ? (double)(1 << power) : 1.0 / (1 << -power);
    out->n_vertices = nv;
    out->vertices = calloc((size_t)nv, sizeof *out->vertices);
    if (out->vertices == NULL) return 0;
    for (int i = 0; i < nv; i++) point(c, scale, out->vertices[i]);
    skip(c, (size_t)nn * NORMAL);
    const size_t faces = (size_t)count[0] + count[1] + count[2] + count[3];
    if (!c->ok || faces > (c->len - c->at) / FACE) return 0;
    out->faces = calloc(faces > 0 ? faces : 1, sizeof *out->faces);
    if (out->faces == NULL) return 0;
    for (int list = 0; list < 4; list++)
        for (int i = 0; i < count[list]; i++)
            if (!face(c, list, nv, &out->faces[out->n_faces++])) return 0;
    return 1;
}

int gt2_mesh_read(const uint8_t *cdo, size_t len, Gt2Mesh *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    Cursor c = { cdo, len, 0, 1 };
    skip(&c, 8);
    const int longer = u16le(take(&c, 2)) == 0;
    c.at = 0;
    skip(&c, longer ? WHEELS_AT_LONG : WHEELS_AT);
    for (int i = 0; i < GT2_WHEELS; i++) point(&c, 1, out->wheels[i]);
    skip(&c, AFTER_WHEELS);
    const int lods = (int)u16le(take(&c, 2));
    skip(&c, LOD_COUNT_HEAD - 2);
    int ok = c.ok && lods >= 1 && lods <= GT2_LODS;
    for (int i = 0; ok && i < lods; i++) {
        out->n_lods = i + 1;   /* so that a half-read one is freed */
        ok = lod_read(&c, &out->lods[i]);
    }
    if (!ok) {
        gt2_mesh_free(out);
        exchange_fail(err, "not a Gran Turismo 2 car mesh");
    }
    return ok;
}

void gt2_mesh_free(Gt2Mesh *mesh)
{
    for (int i = 0; i < mesh->n_lods; i++) free(mesh->lods[i].vertices), free(mesh->lods[i].faces);
    memset(mesh, 0, sizeof *mesh);
}

int gt2_picture_read(const uint8_t *cdp, size_t len, Gt2Picture *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    const int paints = len >= SHEET_AT + SHEET_BYTES ? (int)u16le(cdp) : 0;
    if (paints < 1 || paints > GT2_PAINTS) {
        exchange_fail(err, "not a Gran Turismo 2 car picture");
        return 0;
    }
    out->n_paints = paints;
    for (int i = 0; i < paints; i++)
        for (int p = 0; p < GT2_PALETTES; p++)
            for (int k = 0; k < 16; k++) out->palettes[i][p][k] = (uint16_t)u16le(cdp + PALETTES_AT + PAINT_STRIDE * i + 32 * p + 2 * k);
    for (int p = 0; p < GT2_PALETTES; p++) out->lights[p] = (uint16_t)u16le(cdp + LIGHTS_AT + 2 * p);
    for (int y = 0; y < GT2_SHEET_H; y++)
        for (int x = 0; x < GT2_SHEET_W; x++) {
            const uint8_t b = cdp[SHEET_AT + (size_t)y * (GT2_SHEET_W / 2) + x / 2];
            out->sheet[y][x] = x & 1 ? b >> 4 : b & 15;
        }
    return 1;
}
