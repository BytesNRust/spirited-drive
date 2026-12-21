/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Need for Speed II SE car's mesh, <code>.geo of CARDATA.VIV (formats/nfs2.h). Little-endian: 140 bytes of header, then NFS2_GEO_PARTS parts one
 * after the other, to the file's end. A part is a 52-byte head (u32 vertices, u32 polygons, s32 position[3] in 1/65536 m, 32 bytes not read), its
 * vertices (s16 x, y, z in 1/256 m from the position; a part with an odd count carries one more, unused), and its polygons of 12 bytes (u32 flags, four
 * vertex indices, the texture's four-character name). x is across, y up, z along the car. Read only; nothing of the disc is in the repo. */
#ifndef TNFS_NFS2_GEO_H
#define TNFS_NFS2_GEO_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

enum { NFS2_GEO_PARTS = 32, NFS2_GEO_MOST = 4096 /* the most vertices or polygons of one part taken */, NFS2_GEO_TEXTURE = 5 };

typedef struct {
    uint32_t vertices, polygons;
    int32_t pos[3];
    const uint8_t *vertex, *polygon;   /* into the file; read with the functions below */
} Nfs2GeoPart;

typedef struct {
    Nfs2GeoPart part[NFS2_GEO_PARTS];
} Nfs2Geo;

typedef struct {
    uint32_t flags;
    uint8_t v[4];                    /* indices into the part's vertices; a triangle repeats one */
    char texture[NFS2_GEO_TEXTURE];  /* ended, "a000" */
} Nfs2GeoPolygon;

/* 1 when `data` is such a mesh: every part fits, the last ends at the file's end, and no polygon names a vertex its part does not have. 0 with `err`. */
int nfs2_geo_read(const uint8_t *data, size_t size, Nfs2Geo *out, ExchangeError *err);

/* the vertex `i` (< part->vertices) */
void nfs2_geo_vertex(const Nfs2GeoPart *part, uint32_t i, int16_t xyz[3]);

/* the polygon `i` (< part->polygons) */
void nfs2_geo_polygon(const Nfs2GeoPart *part, uint32_t i, Nfs2GeoPolygon *out);

#endif
