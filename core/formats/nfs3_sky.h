/* The sky of a Need for Speed III track as the race's horizon picture: the eight pictures of far land its .QFS starts with (half a turn, left to right, black
 * transparent) over the sky colours of its .HRZ. */
#ifndef TNFS_NFS3_SKY_H
#define TNFS_NFS3_SKY_H

#include <stddef.h>
#include <stdint.h>

enum {
    NFS3_SKY_PIECES = 8, NFS3_SKY_SIDE = 64,   /* the disc's pictures: NFS3_SKY_SIDE square */
    NFS3_SKY_WIDTH = 1024, NFS3_SKY_HEIGHT = 256,
    NFS3_SKY_EYE = 147,                        /* the row at eye level, as the CD's skies have it */
    NFS3_SKY_LAND_TOP = 114, NFS3_SKY_LAND_END = 158   /* the far land's rows: the .HRZ puts it 5.7 degrees above the eye and 1.9 below */
};

/* 1 with the colour at the top of the sky and the colour at eye level (the middle of the sun's side and the far one) of a .HRZ; 0 when it has none */
int nfs3_hrz_sky(const char *text, size_t size, uint8_t top[3], uint8_t base[3]);

/* NFS3_SKY_WIDTH x NFS3_SKY_HEIGHT RGBA (malloc'd), NULL when out of memory. `pieces`: NFS3_SKY_PIECES pictures, NFS3_SKY_SIDE square RGBA; `clouds`: one more, the
 * disc's cloud noise (grey), or NULL for a clear sky */
uint8_t *nfs3_sky(const uint8_t *const *pieces, const uint8_t top[3], const uint8_t base[3], const uint8_t *clouds);

#endif
