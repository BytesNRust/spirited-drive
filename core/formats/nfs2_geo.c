/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/nfs2_geo.h"

#include <string.h>

enum { HEADER = 140, PART_HEAD = 52, VERTEX = 6, POLYGON = 12 };

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }

static int16_t le16s(const uint8_t *p)
{
    const int v = p[0] | p[1] << 8;
    return (int16_t)(v >= 0x8000 ? v - 0x10000 : v);
}

int nfs2_geo_read(const uint8_t *data, size_t size, Nfs2Geo *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    size_t at = HEADER;
    for (int i = 0; i < NFS2_GEO_PARTS; i++) {
        if (at > size || size - at < PART_HEAD) { exchange_fail(err, "not a car mesh: cut at part %d", i); return 0; }
        Nfs2GeoPart *part = &out->part[i];
        part->vertices = le32(data + at), part->polygons = le32(data + at + 4);
        for (int k = 0; k < 3; k++) part->pos[k] = (int32_t)le32(data + at + 8 + 4 * k);
        at += PART_HEAD;
        if (part->vertices > NFS2_GEO_MOST || part->polygons > NFS2_GEO_MOST) { exchange_fail(err, "not a car mesh: part %d is too large", i); return 0; }
        const size_t vertices = (size_t)(part->vertices + part->vertices % 2) * VERTEX, polygons = (size_t)part->polygons * POLYGON;
        if (size - at < vertices + polygons) { exchange_fail(err, "not a car mesh: part %d does not fit", i); return 0; }
        part->vertex = data + at, part->polygon = data + at + vertices;
        for (uint32_t k = 0; k < part->polygons; k++)
            for (int j = 0; j < 4; j++)
                if (part->polygon[k * POLYGON + 4 + (uint32_t)j] >= part->vertices) { exchange_fail(err, "not a car mesh: part %d names a vertex it does not have", i); return 0; }
        at += vertices + polygons;
    }
    if (at != size) { exchange_fail(err, "not a car mesh: %zu bytes past the last part", size - at); return 0; }
    return 1;
}

void nfs2_geo_vertex(const Nfs2GeoPart *part, uint32_t i, int16_t xyz[3])
{
    for (int k = 0; k < 3; k++) xyz[k] = le16s(part->vertex + (size_t)i * VERTEX + 2 * k);
}

void nfs2_geo_polygon(const Nfs2GeoPart *part, uint32_t i, Nfs2GeoPolygon *out)
{
    const uint8_t *p = part->polygon + (size_t)i * POLYGON;
    out->flags = le32(p);
    memcpy(out->v, p + 4, 4);
    memcpy(out->texture, p + 8, 4);
    out->texture[4] = '\0';
}
