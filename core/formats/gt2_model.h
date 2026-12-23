/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Gran Turismo 2 car, read only: its mesh (.cdo) and its pictures (.cdp). The mesh: the four wheels' places, then its levels of
 * detail, each with its vertices and four lists of faces (triangles, quads, textured triangles, textured quads); one unit is 1/4096 m times
 * the level's power of two. The pictures: one 4-bit sheet of 256 x 224 texels, and for each paint 16 palettes of 16 colours; a face names
 * its palette. Everything read is bounded before use: the files come from outside. */
#ifndef TNFS_GT2_MODEL_H
#define TNFS_GT2_MODEL_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

enum { GT2_WHEELS = 4, GT2_LODS = 4, GT2_PAINTS = 16, GT2_SHEET_W = 256, GT2_SHEET_H = 224, GT2_PALETTES = 16 };

typedef struct {
    uint16_t v[4];   /* its corners, under the level's count */
    int corners;     /* 3 or 4 */
    int order;       /* 0..31: which is drawn over which (the decals are the highest) */
    int textured;
    int palette;     /* 0..15 */
    uint8_t u[4], t[4];   /* texels of the sheet */
} Gt2Face;

typedef struct {
    float (*vertices)[3];   /* metres, as the file has them */
    int n_vertices;
    Gt2Face *faces;
    int n_faces;
} Gt2Lod;

typedef struct {
    float wheels[GT2_WHEELS][3];
    Gt2Lod lods[GT2_LODS];
    int n_lods;
} Gt2Mesh;

typedef struct {
    int n_paints;
    uint16_t palettes[GT2_PAINTS][GT2_PALETTES][16];   /* 15-bit BGR as the file has it; 0 is clear */
    uint8_t sheet[GT2_SHEET_H][GT2_SHEET_W];          /* 0..15 */
    uint16_t lights[GT2_PALETTES];                    /* bit k: entry k of the palette is a lamp */
} Gt2Picture;

/* 1, or 0 with a reason in `err` (and nothing to free) */
int gt2_mesh_read(const uint8_t *cdo, size_t len, Gt2Mesh *out, ExchangeError *err);
void gt2_mesh_free(Gt2Mesh *mesh);
int gt2_picture_read(const uint8_t *cdp, size_t len, Gt2Picture *out, ExchangeError *err);

#endif
