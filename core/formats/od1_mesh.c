/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see od1_mesh.h. */
#include "formats/od1_mesh.h"
#include "formats/od1_bank.h"
#include "formats/glass_bake.h"

#include <stdlib.h>
#include <string.h>

enum { HEADER = 0x70, ORIX_HEADER = 0x74, VERSION = 0x2BC, ORIX_VERSION = 0x320, POLY_IN = 16, POLY_OUT = 12, TEX_OUT = 20, TEX_MOST = 255, DECAL = 8, TEXTURED = 0x80, OWN_UVS = 0x10 };

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

/* the tables, in the order the ORIP gets them: the header's offset field, its count field, a record's bytes in the ORIX and in the ORIP, and how many
 * of an ORIX record's bytes come before the 4 that are dropped */
typedef struct { unsigned offset, count, from, to, before; } Table;
static const Table TABLES[] = {
    { 0x28, 0x24, 16, 12, 4 },    /* polygons */
    { 0x20, 0x1C, 8, 8, 8 },      /* uvs */
    { 0x3C, 0x38, 24, 20, 20 },   /* texture references */
    { 0x44, 0x40, 20, 20, 20 },   /* sections A, B, C */
    { 0x4C, 0x48, 28, 28, 28 },
    { 0x58, 0x54, 12, 12, 12 },
    { 0x60, 0x5C, 12, 12, 12 },   /* labels */
    { 0x18, 0x10, 12, 12, 12 },   /* vertices */
};

enum { TABLES_N = sizeof TABLES / sizeof TABLES[0] };

/* The PS1's table (its offset at +70, its count at +6C): a polygon and the 4-letter picture it shows instead of its record's reference. */
typedef struct {
    const uint8_t *at;
    uint32_t count;
    int names;                          /* the references it adds */
    uint8_t name[TEX_MOST][4];          /* their pictures, in the order first met */
    uint8_t like[TEX_MOST];             /* the reference each is copied from */
} Decals;

/* 0 when the table runs out of the bytes, names a polygon or a reference there is not, or needs more references than a byte names */
static int read_decals(const uint8_t *orix, size_t length, Decals *d)
{
    const uint32_t count = le32(orix + 0x6C), at = le32(orix + 0x70), polygons = le32(orix + 0x24), refs = le32(orix + 0x38);
    memset(d, 0, sizeof *d);
    if (count == 0) return 1;
    if (at > length || count > (length - at) / DECAL || refs > TEX_MOST) return 0;
    d->at = orix + at, d->count = count;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t polygon = le32(d->at + DECAL * i);
        const uint8_t *name = d->at + DECAL * i + 4;
        if (polygon >= polygons) return 0;
        const uint8_t like = orix[le32(orix + 0x28) + POLY_IN * polygon + 2];
        if (like >= refs) return 0;
        int k = 0;
        while (k < d->names && memcmp(d->name[k], name, 4) != 0) k++;
        if (k < d->names) continue;
        if (refs + (uint32_t)d->names >= TEX_MOST) return 0;
        memcpy(d->name[d->names], name, 4), d->like[d->names++] = like;
    }
    return 1;
}

/* The windows' references (labelled "window", no picture) take the glass one, and their polygons are mapped onto their own piece of it: the glass baked
 * into `glass` (formats/glass_bake.h; NULL: not asked for). The uv table and the vertex map are written again at the end, longer by a run of 4 a window
 * polygon. The mesh (malloc'd, `size` in and out), or NULL without memory, `orip` then freed. */
static uint8_t *glaze(uint8_t *orip, size_t *size, uint8_t *glass)
{
    const size_t map = le32(orip + 0x50), slots = (*size - map) / 4;
    const uint32_t refs = le32(orip + 0x38), polygons = le32(orip + 0x28), count = le32(orip + 0x24);
    const uint32_t vertices = le32(orip + 0x18), vertex_count = le32(orip + 0x10), uvs = le32(orip + 0x20), uv_count = le32(orip + 0x1C);
    uint8_t window[TEX_MOST + 1] = { 0 };
    for (uint32_t i = 0; i < refs && i <= TEX_MOST; i++) {
        uint8_t *ref = orip + le32(orip + 0x3C) + (size_t)TEX_OUT * i;
        window[i] = memcmp(ref, "window", 7) == 0 && le32(ref + 8) == 0;
        if (window[i]) memcpy(ref + 8, OD1_GLASS_PICTURE, 4);
    }
    if (glass != NULL) memset(glass, 0, (size_t)GLASS_BAKE_SIDE * GLASS_BAKE_SIDE * 3);

    GlassFace *faces = calloc(count > 0 ? count : 1, sizeof *faces);
    uint32_t *which = malloc((count > 0 ? count : 1) * sizeof *which);
    uint8_t *picture = malloc((size_t)GLASS_BAKE_SIDE * GLASS_BAKE_SIDE * 3), *out = NULL;
    int n = 0, ok = faces != NULL && which != NULL && picture != NULL;
    for (uint32_t i = 0; ok && i < count; i++) {
        uint8_t *p = orip + polygons + (size_t)POLY_OUT * i;
        if (!window[p[2]]) continue;
        p[0] |= TEXTURED, p[1] &= (uint8_t)~OWN_UVS;
        const int corners = p[0] & 7;
        const uint32_t first = le32(p + 4);
        if ((corners != 3 && corners != 4) || first > slots || slots - first < (uint32_t)corners) continue;
        int inside = 1;
        for (int k = 0; k < corners; k++) {
            const uint32_t at = le32(orip + map + 4 * ((size_t)first + (size_t)k));
            inside &= at < vertex_count;
            for (int c = 0; inside && c < 3; c++) faces[n].pos[k][c] = (float)(int32_t)le32(orip + vertices + 12 * (size_t)at + 4 * (size_t)c);
        }
        if (!inside) continue;
        faces[n].corners = corners, which[n++] = i;
    }
    ok = ok && glass_bake(faces, n, NULL, 0, picture);
    if (ok && n == 0) out = orip, orip = NULL;
    else if (ok) {
        const size_t added = 4 * (size_t)n, table = *size, moved = table + 8 * ((size_t)uv_count + added), need = moved + 4 * (slots + added);
        out = calloc(1, need);
        if (out != NULL) {
            memcpy(out, orip, *size);
            memcpy(out + table, orip + uvs, 8 * (size_t)uv_count);
            memcpy(out + moved, orip + map, 4 * slots);
            for (int f = 0; f < n; f++) {
                uint8_t *p = out + polygons + (size_t)POLY_OUT * which[f];
                p[1] |= OWN_UVS;
                put32(p + 8, (uint32_t)(slots + 4 * (size_t)f));
                for (int k = 0; k < 4; k++) {
                    const size_t uv = (size_t)uv_count + 4 * (size_t)f + (size_t)k;
                    put32(out + moved + 4 * (slots + 4 * (size_t)f + (size_t)k), (uint32_t)uv);
                    for (int c = 0; k < faces[f].corners && c < 2; c++) {
                        const int texel = (int)faces[f].uv[k][c];
                        put32(out + table + 8 * uv + 4 * (size_t)c, (uint32_t)(texel < 0 ? 0 : texel >= GLASS_BAKE_SIDE ? GLASS_BAKE_SIDE - 1 : texel));
                    }
                }
            }
            put32(out + 4, (uint32_t)need);
            put32(out + 0x1C, uv_count + (uint32_t)added);
            put32(out + 0x20, (uint32_t)table);
            put32(out + 0x50, (uint32_t)moved);
            if (glass != NULL) memcpy(glass, picture, (size_t)GLASS_BAKE_SIDE * GLASS_BAKE_SIDE * 3);
            *size = need;
        }
    }
    free(faces), free(which), free(picture), free(orip);
    return out;
}

uint8_t *od1_mesh_to_orip(const uint8_t *orix, size_t size, size_t *out_size, uint8_t *glass)
{
    if (orix == NULL || size < ORIX_HEADER || memcmp(orix, "ORIX", 4) != 0 || le32(orix + 8) != ORIX_VERSION) return NULL;
    const size_t length = le32(orix + 4);
    const size_t map = le32(orix + 0x50);
    if (length > size || length < ORIX_HEADER || map > length || (length - map) % 4 != 0) return NULL;
    size_t need = HEADER + (length - map);
    for (int i = 0; i < TABLES_N; i++) {
        const size_t at = le32(orix + TABLES[i].offset), count = le32(orix + TABLES[i].count);
        if (at > length || count > (length - at) / TABLES[i].from) return NULL;
        need += count * TABLES[i].to;
    }
    Decals decals;
    if (!read_decals(orix, length, &decals)) return NULL;
    need += (size_t)decals.names * TEX_OUT;
    uint8_t *out = calloc(1, need);
    if (out == NULL) return NULL;
    memcpy(out, orix, HEADER);
    memcpy(out, "ORIP", 4);
    put32(out + 4, (uint32_t)need);
    put32(out + 8, VERSION);
    put32(out + 0x0C, 0);
    put32(out + 0x6C, 0);

    size_t pos = HEADER;
    for (int i = 0; i < TABLES_N; i++) {
        const Table *t = &TABLES[i];
        const uint8_t *from = orix + le32(orix + t->offset);
        const uint32_t count = le32(orix + t->count);
        put32(out + t->offset, (uint32_t)pos);
        for (uint32_t k = 0; k < count; k++, from += t->from, pos += t->to) {
            memcpy(out + pos, from, t->before);
            memcpy(out + pos + t->before, from + t->before + (t->from - t->to), t->to - t->before);
        }
        if (t->offset == 0x3C) {   /* the table's pictures, after the references they are copied from */
            for (int k = 0; k < decals.names; k++, pos += TEX_OUT) {
                const uint8_t *like = orix + le32(orix + 0x3C) + (size_t)t->from * decals.like[k];
                memcpy(out + pos + 8, decals.name[k], 4);
                memcpy(out + pos + 12, like + 12, TEX_OUT - 12);
            }
            put32(out + 0x38, count + (uint32_t)decals.names);
        }
    }
    for (uint32_t i = 0; i < decals.count; i++) {
        const uint32_t polygon = le32(decals.at + DECAL * i);
        int k = 0;
        while (memcmp(decals.name[k], decals.at + DECAL * i + 4, 4) != 0) k++;
        out[le32(out + 0x28) + POLY_OUT * polygon + 2] = (uint8_t)(le32(orix + 0x38) + (uint32_t)k);
    }
    put32(out + 0x50, (uint32_t)pos);
    put32(out + 0x68, le32(out + 0x28));   /* the PC's field names the polygons too */
    memcpy(out + pos, orix + map, length - map);
    out = glaze(out, &need, glass);
    if (out != NULL) *out_size = need;
    return out;
}
