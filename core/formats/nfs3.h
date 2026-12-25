/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a car of Need for Speed III as the player's own disc carries it, for Studio's importer. GAMEDATA/CARMODEL/<code>/CAR.VIV is a BIGF
 * archive (formats/psx_bigf.h reads it) with the mesh car.fce (FCE3, little-endian, 0x1F04 bytes of header) and the physics carp.txt. Read
 * only; nothing of the disc is in the repo, and the tests build their own bytes. */
#ifndef TNFS_NFS3_H
#define TNFS_NFS3_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

enum { NFS3_PARTS = 64, NFS3_DUMMIES = 16, NFS3_COLOURS = 16, NFS3_NAME = 65 };

typedef struct {
    char name[NFS3_NAME];                /* "" when the file names none */
    float centre[3];                     /* the part's place: its vertices are relative to it */
    int first_vertex, vertices;          /* its run in the car's vertices and normals */
    int first_triangle, triangles;
} Nfs3Part;

typedef struct {
    uint32_t page, flags;
    int v[3];                            /* local to the part: add its first_vertex */
    float u[3], t[3];                    /* t from the picture's bottom (NFS III's sense; an FCE4 is turned to it on reading) */
} Nfs3Triangle;

typedef struct {
    char name[NFS3_NAME];                /* HFLO, TRLN...: where the lights are */
    float at[3];
} Nfs3Dummy;

typedef struct { int hue, saturation, brightness, transparency; } Nfs3Colour;

typedef struct {
    int n_vertices, n_triangles, n_parts, n_dummies, n_colours;
    int high_stakes;                     /* an FCE4: its texture marks the paint with another alpha */
    int tga_mark_wrong;                  /* an FCE3: its TGA's "top row first" mark is not true (nfs3_model_make ignores it) */
    float half[3];                       /* half the car's size */
    float (*vertices)[3], (*normals)[3];
    Nfs3Triangle *triangles;
    Nfs3Part parts[NFS3_PARTS];
    Nfs3Dummy dummies[NFS3_DUMMIES];
    Nfs3Colour primary[NFS3_COLOURS], secondary[NFS3_COLOURS];
    char colour_name[NFS3_COLOURS][25];   /* the primaries' names (formats/nfs3_fedata.h); "" when the disc gives none */
} Nfs3Car;

/* Reads an FCE3 mesh, or High Stakes' FCE4: its body and wheel parts then take the FCE3 names, and its secondary colours are not read.
 * 0 with a reason in `err` when the bytes are not one or a part, a triangle or a table runs out of bounds; `out` is
 * then empty. Free with nfs3_car_free. */
int nfs3_fce_read(const uint8_t *data, size_t size, Nfs3Car *out, ExchangeError *err);
void nfs3_car_free(Nfs3Car *car);

/* The values of carp.txt's entry `tag`: a line that ends "(tag)" followed by a line of numbers separated by commas. Fills up to `cap` of
 * them and returns how many the entry has, 0 when there is no such entry. */
int nfs3_carp_values(const uint8_t *text, size_t size, int tag, double *out, int cap);

#endif
