/* SPDX-License-Identifier: GPL-3.0-or-later */
/* nfs2_dress.h: the tracks' own horizons, of NFS II, NFS III and High Stakes. */
#include "studio/nfs2_dress_private.h"

#include "formats/fsh.h"
#include "studio/nfs3.h"

#include <stdio.h>
#include <stdlib.h>

/* NFS II's sky (formats/nfs3_sky.h): its .QFS's first pictures, where its .HRZ puts them, over the .HRZ's colours; NULL when the disc lacks either: the donor's sky stays */
uint8_t *nfs2_dress_own_sky(const Nfs2Pictures *art, const char *disc, int number)
{
    char rel[64];
    snprintf(rel, sizeof rel, "GAMEDATA/TRACKS/PC/TR%02d.HRZ", number);
    size_t size = 0;
    ExchangeError none = {{0}};
    uint8_t *hrz = nfs3_disc_read(disc, rel, &size, &none), *pieces[NFS3_SKY_PIECES] = { 0 }, above[3], below[3], *sky = NULL;
    int land_top = 0, land_end = 0;
    uint32_t width = 0, height = 0;
    int ok = hrz != NULL && nfs2_hrz_sky((const char *)hrz, size, above, below, &land_top, &land_end);
    for (unsigned k = 0; ok && k < NFS3_SKY_PIECES; ++k) {
        uint32_t wide = 0, high = 0;
        ok = nfs2_picture(art, k, &wide, &high, &pieces[k], &none) && (k == 0 || (wide == width && high == height));
        width = wide, height = high;
    }
    if (ok) {
        const int land = width > 2;   /* the pictures of a track without a panorama are dots */
        sky = nfs2_sky(land ? (const uint8_t *const *)pieces : NULL, (int)width, (int)height, above, below, land_top, land_end);
        if (sky != NULL) nfs3_sky_edges(sky, above, NFS3_SKY_HEIGHT);
    }
    for (int k = 0; k < NFS3_SKY_PIECES; ++k) free(pieces[k]);
    free(hrz);
    return sky;
}

/* the day's cloud noise of a sky's pictures (RGBA, malloc'd), NULL when they have none: a clear sky */
static uint8_t *clouds_of(const Fsh *fsh)
{
    FshEntry e;
    uint32_t n = 0;
    uint8_t *clouds = NULL;
    if (fsh_find(fsh, "CLDD", &n) == FSH_OK && fsh_entry(fsh, n, &e) == FSH_OK && e.type == LINE_PICTURE && e.width == NFS3_SKY_SIDE && e.height == NFS3_SKY_SIDE &&
        e.payload_size >= (size_t)4 * NFS3_SKY_SIDE * NFS3_SKY_SIDE && (clouds = malloc((size_t)4 * NFS3_SKY_SIDE * NFS3_SKY_SIDE)) != NULL)
        for (size_t p = 0; p < (size_t)NFS3_SKY_SIDE * NFS3_SKY_SIDE; ++p)
            for (int c = 0; c < 4; ++c) clouds[4 * p + (size_t)c] = e.payload[4 * p + (size_t)(c < 3 ? 2 - c : 3)];
    return clouds;
}

/* NFS III keeps them in the track's SKY.FSH */
static uint8_t *nfs3_own_clouds(const char *disc, int number)
{
    char rel[64];
    snprintf(rel, sizeof rel, "GAMEDATA/TRACKS/TRK%03d/SKY.FSH", number);
    size_t size = 0;
    ExchangeError none = {{0}};
    uint8_t *file = nfs3_disc_read(disc, rel, &size, &none);
    Fsh fsh;
    uint8_t *clouds = file != NULL && fsh_open(&fsh, file, size) == FSH_OK ? clouds_of(&fsh) : NULL;
    free(file);
    return clouds;
}

/* NFS III's sky (formats/nfs3_sky.h): its .QFS's first pictures, where it has a horizon, over its .HRZ's colours; NULL when the disc lacks either: the donor's sky stays */
uint8_t *nfs2_dress_nfs3_sky(const Nfs2Pictures *art, const char *disc, int number)
{
    char rel[64];
    snprintf(rel, sizeof rel, "GAMEDATA/TRACKS/TRK%03d/3TR%02d.HRZ", number, number);
    size_t size = 0;
    ExchangeError none = {{0}};
    uint8_t *hrz = nfs3_disc_read(disc, rel, &size, &none), *pieces[NFS3_SKY_PIECES] = { 0 }, top[3], base[3], *sky = NULL;
    int ok = hrz != NULL && nfs3_hrz_sky((const char *)hrz, size, top, base), land_top = 0, land_end = 0, cloudy = 0;
    uint32_t side = 0;
    if (ok) nfs3_hrz_land((const char *)hrz, size, &land_top, &land_end, &cloudy);
    const int land = ok && land_top < NFS3_SKY_HEIGHT;
    for (unsigned k = 0; ok && land && k < NFS3_SKY_PIECES; ++k) {
        uint32_t width = 0, height = 0;
        ok = nfs2_picture_at(art, k, &width, &height, &pieces[k], &none) && width == height && (k == 0 || width == side);
        side = width;
    }
    if (ok) {
        uint8_t *clouds = cloudy ? nfs3_own_clouds(disc, number) : NULL;
        sky = nfs3_sky(land ? (const uint8_t *const *)pieces : NULL, (int)side, top, base, clouds, land_top, land_end);
        if (sky != NULL) nfs3_sky_edges(sky, top, land_end);
        free(clouds);
    }
    for (int k = 0; k < NFS3_SKY_PIECES; ++k) free(pieces[k]);
    free(hrz);
    return sky;
}

/* High Stakes' sky: the eight pictures "HDC0".."HDC7" of its SKY.QFS (day, clear) over its TR.INI's colours; NULL when the disc lacks either: the donor's sky stays */
uint8_t *nfs2_dress_hs_sky(const char *disc, const char *track)
{
    char rel[64];
    snprintf(rel, sizeof rel, "DATA/TRACKS/%s/TR.INI", track);
    size_t ini_size = 0, size = 0;
    ExchangeError none = {{0}};
    uint8_t *ini = nfs3_disc_read(disc, rel, &ini_size, &none), *pieces[NFS3_SKY_PIECES] = { 0 }, top[3], base[3], *sky = NULL, *qfs = NULL;
    int cloudy = 0;
    snprintf(rel, sizeof rel, "DATA/TRACKS/%s/SKY.QFS", track);
    if (ini != NULL && hs_ini_sky((const char *)ini, ini_size, top, base, &cloudy)) qfs = nfs3_disc_read(disc, rel, &size, &none);
    Nfs2Pictures art;
    if (qfs != NULL && nfs2_pictures_open(&art, qfs, size, &none)) {
        int ok = 1;
        for (unsigned k = 0; ok && k < NFS3_SKY_PIECES; ++k) {
            const char name[4] = { 'H', 'D', 'C', (char)('0' + k) };
            uint32_t at = 0, width = 0, height = 0;
            ok = fsh_find(&art.fsh, name, &at) == FSH_OK && nfs2_picture_at(&art, at, &width, &height, &pieces[k], &none) && width == NFS3_SKY_SIDE && height == NFS3_SKY_SIDE;
        }
        if (ok) {
            uint8_t *clouds = cloudy ? clouds_of(&art.fsh) : NULL;
            sky = nfs3_sky((const uint8_t *const *)pieces, NFS3_SKY_SIDE, top, base, clouds, HS_SKY_LAND_TOP, HS_SKY_LAND_END);
            if (sky != NULL) nfs3_sky_edges(sky, top, HS_SKY_LAND_END);
            free(clouds);
        }
        for (int k = 0; k < NFS3_SKY_PIECES; ++k) free(pieces[k]);
        nfs2_pictures_free(&art);
    }
    free(qfs);
    free(ini);
    return sky;
}
