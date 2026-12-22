/* The ground of a Need for Speed II (SE) track, from its .TRK file (GameData/Tracks/SE/TRnn.TRK, read from the user's own copy): the finest polygons of the
 * road and the land beside it, in the .COL's coordinates (formats/nfs2_road.h), so formats/nfs3_surface.h looks the ground up in them.
 *
 * The file (little endian): "TRAC"; u32 superblock count at 0x18, block count at 0x1c; the superblocks' offsets from 0x20; then a reference point for each
 * block (3 x i32, 16.16 m). A superblock: u32 size, u32 block count, u32, the blocks' offsets (from the superblock). A block: u16 counts from byte 68:
 * shared, low, medium and high vertices, then low (and extra low), medium (and extra), high (and extra) polygons; at 88 the vertices (3 x i16, 1/256 m
 * from the reference point), shared + high of them, the shared ones first and measured from the NEXT block's reference point; right after them the
 * polygons, 8 bytes each: u16 texture (an index into the .COL's texture table), u16 the back's texture, 4 x u8 vertex indices; low, medium, high. */
#ifndef TNFS_NFS2_TRK_H
#define TNFS_NFS2_TRK_H

#include "formats/nfs3_frd.h"

/* 1 and the high polygons as *ground's quads (no textures; free with nfs3_frd_free); 0 with err, and *ground empty, otherwise. */
int nfs2_trk_read(const uint8_t *data, size_t size, Nfs3Frd *ground, ExchangeError *err);

/* `fn` once for every block of a .TRK, in order, with the block's place in the file (inside it) and number. 0 when the file is not a .TRK, its superblocks
 * do not fit, or `fn` returns 0. */
int nfs2_trk_each_block(const uint8_t *data, size_t size, int (*fn)(void *context, size_t at, int block), void *context);

#endif
