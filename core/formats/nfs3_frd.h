/* The scenery of a Need for Speed III track, from its .FRD file (GameData/Tracks/TRKxxx/TRxx.FRD, read from the user's own copy): the road and terrain's
 * quads and the textures they wear. Coordinates are the .COL's (formats/nfs3_road.h): metres, y up.
 *
 * The file (little endian): 28 bytes, u32 block count - 1; then the blocks' vertex data, then their polygons (7 chunks a block: 4 and 5 are the finest road
 * and terrain, 6 the lane marks, the rest coarser copies), then the objects (4 x blocks + 1 lists), then the texture table. */
#ifndef TNFS_NFS3_FRD_H
#define TNFS_NFS3_FRD_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

/* a corner's baked light as its brightness, from a vertex colour of 4 bytes, B G R A; 255 = as the picture */
static inline uint8_t nfs3_brightness(const uint8_t *bgra) { return (uint8_t)((114 * bgra[0] + 587 * bgra[1] + 299 * bgra[2] + 500) / 1000); }

typedef struct {
    float corner[4][3];
    uint16_t texture;               /* index into textures */
    uint16_t texture_flags;         /* how the texture lies on the quad, as on disc */
    uint8_t flags;
    uint8_t surface;                /* what it is made of, the finest chunk's (low 4 bits: 1 and 5 the road); 0 for the rest */
    uint8_t shade[4];               /* how light each corner is, from its vertex's baked colour (255: as the picture is) */
} Nfs3Quad;

typedef struct {
    uint16_t vertex[4];
    uint16_t texture;               /* index into textures */
} Nfs3Polygon;

typedef struct {
    double position[3];             /* metres; a moving object's first frame */
    float (*vertices)[3];           /* from its position */
    Nfs3Polygon *polygons;
    int vertex_count, polygon_count;
} Nfs3Object;

typedef struct {
    uint16_t width, height;
    float uv[8];                    /* u, v of the four corners */
    int lane;                       /* a lane mark, from another file than the track's .QFS */
    uint16_t bitmap;                /* index into the track's .QFS */
} Nfs3Texture;

typedef struct {
    Nfs3Quad *quads;
    int quad_count;
    Nfs3Quad *marks;                /* the lane marks: narrow quads laid over the road, their textures lane ones */
    int mark_count;
    Nfs3Texture *textures;
    int texture_count;
    Nfs3Object *objects;            /* what stands beside the road: the blocks' own and the ones listed after them */
    int object_count;
} Nfs3Frd;

/* 1 and *frd (free with nfs3_frd_free); 0 with err, and *frd empty, otherwise. */
int nfs3_frd_read(const uint8_t *data, size_t size, Nfs3Frd *frd, ExchangeError *err);
void nfs3_frd_free(Nfs3Frd *frd);

/* a new object of frd's with room for its vertices and polygons, all zeros; NULL out of memory (also the readers of other discs') */
Nfs3Object *nfs3_frd_add_object(Nfs3Frd *frd, int vertex_count, int polygon_count);

#endif
