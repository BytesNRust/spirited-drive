/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see od1_mesh.h. */
#include "formats/od1_mesh.h"

#include <stdlib.h>
#include <string.h>

enum { HEADER = 0x70, VERSION = 0x2BC, ORIX_VERSION = 0x320 };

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

uint8_t *od1_mesh_to_orip(const uint8_t *orix, size_t size, size_t *out_size)
{
    if (orix == NULL || size < HEADER || memcmp(orix, "ORIX", 4) != 0 || le32(orix + 8) != ORIX_VERSION) return NULL;
    const size_t length = le32(orix + 4);
    const size_t map = le32(orix + 0x50);
    if (length > size || length < HEADER || map > length || (length - map) % 4 != 0) return NULL;
    size_t need = HEADER + (length - map);
    for (int i = 0; i < TABLES_N; i++) {
        const size_t at = le32(orix + TABLES[i].offset), count = le32(orix + TABLES[i].count);
        if (at > length || count > (length - at) / TABLES[i].from) return NULL;
        need += count * TABLES[i].to;
    }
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
    }
    put32(out + 0x50, (uint32_t)pos);
    put32(out + 0x68, le32(out + 0x28));   /* the PC's field names the polygons too */
    memcpy(out + pos, orix + map, length - map);
    *out_size = need;
    return out;
}
