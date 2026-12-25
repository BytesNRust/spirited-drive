/* The road of a Need for Speed High Stakes track, from its .FRD file (DATA/TRACKS/<NAME>/TR.FRD, read from the user's own copy). The disc has no .COL: the virtual
 * road is in the .FRD itself. Coordinates are as NFS III's .COL (formats/nfs3_road.h): metres, y up.
 *
 * The file (little endian): 58 00 EF BE; at 28 u32 block count - 1 and u32 record count (8 records a block); from 36 the records, 84 bytes each: position,
 * normal, forward, right (3 x f32 each), then the two walls' distances from the centre, left and right (f32 m). */
#ifndef TNFS_HS_ROAD_H
#define TNFS_HS_ROAD_H

#include "formats/nfs3_road.h"

/* 1 and *points (malloc'd, *count, at least 4); 0 with err otherwise. */
int hs_road_read(const uint8_t *data, size_t size, Nfs3RoadPoint **points, int *count, ExchangeError *err);

#endif
