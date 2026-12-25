/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the mesh of an Over Drivin' PS1 car (the .por member of its archive, formats/od1.h) made into an ORIP (formats/mesh.h). It is an ORIP with the tag
 * ORIX and the version 0x320 whose polygon records have 4 bytes more (after the first 4) and whose texture references have 4 bytes more (at the end). */
#ifndef TNFS_OD1_MESH_H
#define TNFS_OD1_MESH_H

#include <stddef.h>
#include <stdint.h>

/* The ORIP made of `orix`, malloc'd, its length in `out_size`; NULL when the bytes are not an ORIX or a table runs out of them. The PS1 keeps its
 * small pictures (J000..) in a table of its own (a polygon, a name): each becomes a texture reference the polygon points at. The windows
 * have none: their references take OD1_GLASS_PICTURE (formats/od1_bank.h) and their polygons are mapped onto their window's piece of the glass baked
 * into `glass` (formats/glass_bake.h: RGB, GLASS_BAKE_SIDE square), which od1_bank_pair takes; NULL: the picture is not asked for. */
uint8_t *od1_mesh_to_orip(const uint8_t *orix, size_t size, size_t *out_size, uint8_t *glass);

#endif
