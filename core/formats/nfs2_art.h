/* The ground's pictures of a Need for Speed II (SE) track, read from the user's own copy: the texture table of the track's .COL (GameData/Tracks/SE/TRnn.COL)
 * and the pictures of its .QFS (GameData/Tracks/PC/TRnn0.QFS).
 *
 * The .COL (formats/nfs2_road.h) block 2 is the texture table: records of 10 bytes, u16 the picture's place in the QFS first; a polygon's texture (formats/nfs2_trk.h)
 * is an index into it. The QFS is an SHPI (formats/fsh.h) of 8-bit pictures, mostly but not always named by their place, all under the one palette "!pal": 24-bit RGB, as
 * many colours as its width; a pixel of an index past them is see-through. NFS III's .QFS (beside its .FRD) holds 16-bit pictures instead, with no palette:
 * a 1-bit alpha, then 5 bits each of red, green and blue. */
#ifndef TNFS_NFS2_ART_H
#define TNFS_NFS2_ART_H

#include "formats/exchange.h"
#include "formats/fsh.h"

typedef struct {
    uint8_t *data;    /* the SHPI, decompressed (owned) */
    Fsh fsh;
} Nfs2Pictures;

/* 1 and the picture's place of each record of the table in *numbers, and how it lies on its polygons in *turns (both malloc'd, free with free()); 0 with err,
 * and both NULL, otherwise. */
int nfs2_col_textures(const uint8_t *col, size_t size, uint16_t **numbers, uint8_t **turns, int *count, ExchangeError *err);

/* the picture's u, v at a polygon's four corners, for a record's `turn` (read off the discs: neighbouring polygons' pictures meet at their shared sides) */
const float *nfs2_turn_uv(uint8_t turn);

/* 1 and *p holds the pictures of a .QFS (packed or not; free with nfs2_pictures_free); 0 with err otherwise. */
int nfs2_pictures_open(Nfs2Pictures *p, const uint8_t *qfs, size_t size, ExchangeError *err);
void nfs2_pictures_free(Nfs2Pictures *p);

/* the same for the picture at place `index` of the file: an NFS III .FRD names them so, and High Stakes' pictures, 8-bit with a palette of their own after
 * each, are read the same way */
int nfs2_picture_at(const Nfs2Pictures *p, unsigned index, uint32_t *width, uint32_t *height, uint8_t **rgba, ExchangeError *err);

/* High Stakes' polygons number the pictures of the track as driven, not those of its mirrored twin (a comment "<mirrored>" after the palette):
 * places[n] is the place of picture n in the file, UINT16_MAX past the last. */
void hs_picture_places(const Nfs2Pictures *p, uint16_t *places, int count);

/* 1 and picture `number` of an NFS II .COL's table as RGBA (malloc'd, width x height x 4); 0 with err, and *rgba NULL, otherwise. The number is the
 * picture's place in the file, not its name: a name can come twice, and from there on the names run behind the places. */
int nfs2_picture(const Nfs2Pictures *p, unsigned number, uint32_t *width, uint32_t *height, uint8_t **rgba, ExchangeError *err);

#endif
