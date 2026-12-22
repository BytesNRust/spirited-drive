/* The road of a Need for Speed II (SE) track, from its .COL file (GameData/Tracks/SE/TRnn.COL, read from the user's own copy). The points are the ones of
 * formats/nfs3_road.h, so the nodes, segments and speeds are made by the same code.
 *
 * The file has the header of NFS III's .COL (and the same version, 11): "COLL", u32 version, u32 size, u32 block count, the blocks' offsets (from byte 16);
 * a block is u32 size, u8 id, u8, u16 records. Block 15 is the virtual road, 36-byte records that differ from NFS III's from byte 12: position (3 x i32,
 * 16.16 m, y up); normal, forward and right (3 x i8 each, no pad, 127 = 1) at 12, 15 and 18; u16 distance to the left and right wall (1/256 m) at 26 and 28;
 * u8 lanes at 31 (high 4 bits the left side's, low the right's); u8 the width of one lane, left at 32 and right at 33, in half metres rounded down.
 *
 * A side's half road is lanes x width. Where the sides differ the point moves to the middle of the road (along the right vector), with its walls; the
 * widths and the move are smoothed over five records first, or each change of lanes would turn the road sharply; the axis is then a mean of five
 * records too. */
#ifndef TNFS_NFS2_ROAD_H
#define TNFS_NFS2_ROAD_H

#include "formats/nfs3_road.h"

/* The virtual road of an NFS II .COL, centred, with its half widths: 1 and *points (malloc'd, *count, at least 4); 0 with err otherwise (also for NFS III's). */
int nfs2_road_read(const uint8_t *data, size_t size, Nfs3RoadPoint **points, int *count, ExchangeError *err);

#endif
