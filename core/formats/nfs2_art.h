/* The ground's pictures of a Need for Speed II (SE) track, read from the user's own copy: the texture table of the track's .COL (GameData/Tracks/SE/TRnn.COL)
 * and the pictures of its .QFS (GameData/Tracks/PC/TRnn0.QFS).
 *
 * The .COL (formats/nfs2_road.h) block 2 is the texture table: records of 10 bytes, u16 the QFS's entry number first; a polygon's texture (formats/nfs2_trk.h)
 * is an index into it. The QFS is an SHPI (formats/fsh.h) of 8-bit pictures named by their number ("0000"), all under the one palette "_pal": 24-bit RGB, as
 * many colours as its width; a pixel of an index past them is see-through. */
#ifndef TNFS_NFS2_ART_H
#define TNFS_NFS2_ART_H

#include "formats/exchange.h"
#include "formats/fsh.h"

typedef struct {
    uint8_t *data;    /* the SHPI, decompressed (owned) */
    Fsh fsh;
} Nfs2Pictures;

/* 1 and the QFS entry number of each record of the table in *numbers (malloc'd, free with free()); 0 with err, and *numbers NULL, otherwise. */
int nfs2_col_textures(const uint8_t *col, size_t size, uint16_t **numbers, int *count, ExchangeError *err);

/* 1 and *p holds the pictures of a .QFS (packed or not; free with nfs2_pictures_free); 0 with err otherwise. */
int nfs2_pictures_open(Nfs2Pictures *p, const uint8_t *qfs, size_t size, ExchangeError *err);
void nfs2_pictures_free(Nfs2Pictures *p);

/* 1 and picture `number` as RGBA (malloc'd, width x height x 4); 0 with err, and *rgba NULL, otherwise. */
int nfs2_picture(const Nfs2Pictures *p, unsigned number, uint32_t *width, uint32_t *height, uint8_t **rgba, ExchangeError *err);

#endif
