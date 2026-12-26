/* The ground of a Need for Speed III track, looked up by where it is: its .FRD quads (formats/nfs3_frd.h) filed in a grid over the x, z plane. */
#ifndef TNFS_NFS3_SURFACE_H
#define TNFS_NFS3_SURFACE_H

#include "formats/nfs3_frd.h"

typedef struct Nfs3Surface Nfs3Surface;

/* The surface of frd's quads (frd must outlive it); NULL when out of memory, or when the quads are too many or too wide for a track (a damaged file). */
Nfs3Surface *nfs3_surface_new(const Nfs3Frd *frd);
void nfs3_surface_free(Nfs3Surface *surface);

/* The ground under (x, z) whose height is nearest `near_y` (so a bridge or a tunnel's roof is not taken for the road): 1, *y and *quad (an index into
 * frd->quads); 0 when nothing is there. Walls, which have no extent seen from above, are not ground. */
int nfs3_surface_at(const Nfs3Surface *surface, double x, double z, double near_y, double *y, int *quad);

/* Quads of the textures marked in `textures` (non-zero; `count` of them, kept, not copied) are not ground: a picture with nothing to see, laid over the
 * ground, would be a hole in it. They are still walls. */
void nfs3_surface_pass(Nfs3Surface *surface, const uint8_t *textures, int count);

/* A face standing within `reach` metres of (x, z) as seen from above, from about near_y up: 1, its height in metres and *quad, the nearest; 0 when there
 * is none. A face lower than 0.8 m is a kerb, not one. */
int nfs3_surface_wall(const Nfs3Surface *surface, double x, double z, double near_y, double reach, double *height, int *quad);

#endif
