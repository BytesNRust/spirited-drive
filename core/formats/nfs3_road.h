/* The road of a Need for Speed III track, from its .COL file (GameData/Tracks/TRKxxx/TRxx.COL, read from the user's own copy): the virtual road, one record
 * about every 6 m, and the nodes the track generator takes (formats/track_gen.h).
 *
 * The file: "COLL", u32 version 11, u32 size, u32 block count, the blocks' offsets (from byte 16); a block is u32 size, u8 id, u8, u16 records. Block 15 is
 * the virtual road: 36-byte records of position (3 x i32, 16.16, y up), 4 bytes, normal, forward and right (3 x i8 and a pad each, 127 = 1) and the two walls'
 * distances from the centre, left and right (i32, 16.16 m). */
#ifndef TNFS_NFS3_ROAD_H
#define TNFS_NFS3_ROAD_H

#include "formats/exchange.h"
#include "formats/track_gen.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    double position[3];
    double forward[3], right[3];   /* unit vectors */
    double wall_left, wall_right;  /* metres from the centre */
    double half;                   /* the road's half width in metres when the file says it (NFS II, formats/nfs2_road.h); 0: taken from the walls */
} Nfs3RoadPoint;

/* The virtual road of a .COL: 1 and *points (malloc'd, *count, at least 4); 0 with err otherwise. */
int nfs3_road_read(const uint8_t *data, size_t size, Nfs3RoadPoint **points, int *count, ExchangeError *err);

/* The segments to build a closed road in: the smallest power of two (a circuit's ring needs one) that puts its nodes no further apart than the CD's, at most 512. */
int nfs3_road_segments(const Nfs3RoadPoint *points, int point_count);

/* The computer drivers' speeds of a ring of nfs3_road_nodes' nodes: 3 bytes a segment (the TRI's table), `speeds` holds 3 * (count - 1) / 4. */
void nfs3_road_speeds(const TrackGenNode *nodes, int count, uint8_t *speeds);

/* Each point's walls brought in to `feet` (left, right; metres, INFINITY for none) where that is nearer, the point's own or a neighbour's, and then closing in a metre a point at most: the road keeps the width its own walls gave it. */
void nfs3_road_walls_to(Nfs3RoadPoint *points, int count, const double (*feet)[2]);

/* The generator's nodes of a closed road, resampled evenly to `segments` segments (4 nodes each, and the closing node, which is node 0 again); the positions
 * are from the first point. 1 and *nodes (malloc'd, *count = 4 x segments + 1); 0 with err otherwise. The generator then validates them. */
int nfs3_road_nodes(const Nfs3RoadPoint *points, int point_count, int segments, TrackGenNode **nodes, int *count, ExchangeError *err);

#endif
