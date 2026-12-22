/* The scenery of a Need for Speed III track, from its .FRD file (GameData/Tracks/TRKxxx/TRxx.FRD, read from the user's own copy): the road and terrain's
 * quads and the textures they wear. Coordinates are the .COL's (formats/nfs3_road.h): metres, y up.
 *
 * The file (little endian): 28 bytes, u32 block count - 1; then the blocks' vertex data, then their polygons (7 chunks a block: 4 and 5 are the finest road
 * and terrain, the rest coarser copies and lane marks), then the objects (4 x blocks + 1 lists), then the texture table. */
#ifndef TNFS_NFS3_FRD_H
#define TNFS_NFS3_FRD_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

typedef struct {
    float corner[4][3];
    uint16_t texture;               /* index into textures */
    uint16_t texture_flags;         /* how the texture lies on the quad, as on disc */
    uint8_t flags;
} Nfs3Quad;

typedef struct {
    uint16_t width, height;
    float uv[8];                    /* u, v of the four corners */
    int lane;                       /* a lane mark, from another file than the track's .QFS */
    uint16_t bitmap;                /* index into the track's .QFS */
} Nfs3Texture;

typedef struct {
    Nfs3Quad *quads;
    int quad_count;
    Nfs3Texture *textures;
    int texture_count;
} Nfs3Frd;

/* 1 and *frd (free with nfs3_frd_free); 0 with err, and *frd empty, otherwise. */
int nfs3_frd_read(const uint8_t *data, size_t size, Nfs3Frd *frd, ExchangeError *err);
void nfs3_frd_free(Nfs3Frd *frd);

#endif
