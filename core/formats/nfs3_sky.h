/* The sky of a Need for Speed III track as the race's horizon picture: the eight pictures of far land its .QFS starts with (half a turn, left to right, black
 * transparent; some tracks have none) over the sky colours of its .HRZ, where its .HRZ says. High Stakes' tracks
 * say the same in their SKY.QFS and TR.INI. */
#ifndef TNFS_NFS3_SKY_H
#define TNFS_NFS3_SKY_H

#include <stddef.h>
#include <stdint.h>

enum {
    NFS3_SKY_PIECES = 8, NFS3_SKY_SIDE = 64,   /* the disc's cloud noise is NFS3_SKY_SIDE square, and High Stakes' land pictures */
    NFS3_SKY_WIDTH = 1024, NFS3_SKY_HEIGHT = 256,
    NFS3_SKY_EYE = 147,                        /* the row at eye level, as the CD's skies have it */
    NFS3_SKY_LAND_TOP = 114, NFS3_SKY_LAND_END = 158,   /* the far land's rows when the .HRZ does not say: 5.7 degrees above the eye and 1.9 below */
    HS_SKY_LAND_TOP = 101, HS_SKY_LAND_END = 165        /* High Stakes' far land stands taller: a row of its pictures, a row of the sky */
};

/* 1 with the colour at the top of the sky and the colour at eye level (the middle of the sun's side and the far one) of a .HRZ; 0 when it has none */
int nfs3_hrz_sky(const char *text, size_t size, uint8_t top[3], uint8_t base[3]);

/* the far land's rows [land_top, land_end) as a .HRZ places its horizon pictures, both NFS3_SKY_HEIGHT when it has none, and `clouds` 0 for its clear sky;
 * what it does not say stays as the constants above, with clouds */
void nfs3_hrz_land(const char *text, size_t size, int *land_top, int *land_end, int *clouds);

/* NFS II's .HRZ (GAMEDATA/TRACKS/PC/TRnn.HRZ): the flat colours of the sky and of the ground under it, and the rows of its panorama, from its pixmap base (a percentage
 * of the horizon's height) to the top. 0 when a value is missing */
int nfs2_hrz_sky(const char *text, size_t size, uint8_t sky[3], uint8_t ground[3], int *land_top, int *land_end);

/* NFS II's sky, NFS3_SKY_WIDTH x NFS3_SKY_HEIGHT RGBA (malloc'd, NULL when out of memory): its panorama's NFS3_SKY_PIECES pictures, `width` x `height` RGBA, in rows
 * [land_top, land_end), `sky` above and `ground` below; `pieces` NULL: a track without pictures, `sky` down to land_end */
uint8_t *nfs2_sky(const uint8_t *const *pieces, int width, int height, const uint8_t sky[3], const uint8_t ground[3], int land_top, int land_end);

/* High Stakes says the same colours in its track's TR.INI, by name; `clouds` 0: its cloudType asks for a clear sky. 0 when a colour is missing */
int hs_ini_sky(const char *text, size_t size, uint8_t top[3], uint8_t base[3], int *clouds);

/* NFS3_SKY_WIDTH x NFS3_SKY_HEIGHT RGBA (malloc'd), the far land in rows [land_top, land_end), NULL when out of memory. `pieces`: NFS3_SKY_PIECES pictures, `side` square RGBA, or NULL for
 * a sky with no land; `clouds`: one more, the disc's cloud noise (grey), NFS3_SKY_SIDE square, or NULL for a clear sky */
uint8_t *nfs3_sky(const uint8_t *const *pieces, int side, const uint8_t top[3], const uint8_t base[3], const uint8_t *clouds, int land_top, int land_end);
/* the sky past what the race shows of the picture: the top rows run into `top`, the colour the game then fills the sky with, and below the land its last row
 * runs into one mean colour instead of stretching down in stripes */
void nfs3_sky_edges(uint8_t *sky, const uint8_t top[3], int land_end);

#endif
