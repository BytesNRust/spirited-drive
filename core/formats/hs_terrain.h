/* The land of a High Stakes track, from its DATA/TRACKS/<name>/TR.FRD (read from the user's own copy): the finest road and terrain quads of each block,
 * and the scenery that stands on them as objects, in the units of its road (formats/hs_road.h). A scenery polygon's texture is 4 x the picture's number + the
 * corner of the picture its first vertex takes (0 the top left, then clockwise). The lane lines are frd's marks, their texture
 * the line's number, "lin0".."lin9" of the disc's DATA/GAMEART/SFX.FSH. The solid things (trunks, signs, big trees) are
 * objects with vertices of their own. The textures, the coarser copies, the other flat things of the lines' chunk and the animated objects are not read.
 *
 * After the road: a header of 1512 bytes a block (polygon counts of six chunks at 0, 8, 16, 24, 28 and 36; the vertex count at 88), then each block's
 * vertices (3 floats), colours (4 bytes), lists of a size not known yet and the chunks' polygons (13 bytes: 4 vertex indices, a texture, 3 flags), with
 * sometimes more after them. So a block's polygons and the next block's vertices are found by looking for them. */
#ifndef TNFS_HS_TERRAIN_H
#define TNFS_HS_TERRAIN_H

#include "formats/nfs3_frd.h"

/* 1 and *frd with its quads (free with nfs3_frd_free); 0 with err, and *frd empty, otherwise. A block whose polygons cannot be told is left out. */
int hs_terrain_read(const uint8_t *data, size_t size, Nfs3Frd *frd, ExchangeError *err);

#endif
