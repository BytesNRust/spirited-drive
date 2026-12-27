/* What stands beside a Need for Speed II (SE) track, read from the user's own copy: the shapes and their placements in the extra blocks of the .TRK's blocks
 * (formats/nfs2_trk.h) and in the .COL (formats/nfs2_road.h, the track's global ones).
 *
 * An extra block: u32 size (its header included), u8 type, u8, u16 records; the records from byte 8. A .TRK block has u16 at 8, how many it has, and at
 * 64 + the u32 at 64 a table of their offsets from the block; the .COL's are its own blocks. Type 8 holds shapes: u32 record size, u16 vertices, u16
 * polygons, the vertices (3 x i16, 1/256 m from the object, y up), the polygons (u16 texture, u16 the back's or 0xffff, 4 x u8 vertices). Types 7, 18 and 19
 * hold placements of the SAME block's shapes: u16 record size, u8 class, u8 shape; class 1 (standing) and 4 a position, 3 x i32 16.16 m in the .COL's
 * coordinates; class 3 (moving) u16 frames, u16 rate, then per frame a position and a turn (4 x i16). */
#ifndef TNFS_NFS2_OBJECTS_H
#define TNFS_NFS2_OBJECTS_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

#define NFS2_NO_BACK 0xffffu
/* the picture's corner each vertex of a polygon takes (0 bottom left, 1 bottom right, 2 top right, 3 top left), when it is not the game's usual way round */
#define NFS2_CORNERS(a, b, c, d) ((uint8_t)((a) | (b) << 2 | (c) << 4 | (d) << 6))

typedef struct {
    uint16_t texture, back;   /* indices into the .COL's texture table; back: NFS2_NO_BACK for none */
    uint16_t vertex[4];
    uint8_t corners;          /* NFS2_CORNERS for the front; 0: the usual way round */
} Nfs2Polygon;

typedef struct {
    float (*vertices)[3];     /* metres from the object's position */
    Nfs2Polygon *polygons;    /* at least three different corners each */
    int vertex_count, polygon_count;
} Nfs2Shape;

typedef struct {
    double position[3];       /* metres, the .COL's; a moving object's first frame */
    int shape;                /* into Nfs2Objects.shapes */
    int anchor;               /* 0: the road's node nearest the position places it; else that node + 1 (a shape that spans a stretch of road) */
    int apart;                /* not 0: a low barrier: it joins no other piece, and is drawn with its row however far the road climbs along it */
} Nfs2Placement;

typedef struct {
    Nfs2Shape *shapes;
    Nfs2Placement *placements;
    int shape_count, placement_count;
} Nfs2Objects;

/* 1 and every object of the track (free with nfs2_objects_free); 0 with err, and *out empty, when a file is damaged. */
int nfs2_objects_read(const uint8_t *trk, size_t trk_size, const uint8_t *col, size_t col_size, Nfs2Objects *out, ExchangeError *err);
void nfs2_objects_free(Nfs2Objects *o);

#endif
