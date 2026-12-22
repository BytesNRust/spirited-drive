/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: what a Need for Speed III or High Stakes disc says of a car beside its mesh: the names in CAR.VIV's fedata.eng, and the showroom's slides
 * (FEDATA/ART/SHOWCASE/SL<code>NN.QFS: SHPI, shape "back", 16-bit pixels). */
#ifndef TNFS_NFS3_FEDATA_H
#define TNFS_NFS3_FEDATA_H

#include "formats/nfs3.h"

#include <stddef.h>
#include <stdint.h>

/* car->colour_name[] and `name` (at most `cap` bytes with its end) from fedata.eng, in plain ASCII with no ':' or ','; a name the file does
 * not hold is "". 0 when the file is not a fedata, the names then all "". */
int nfs3_fedata_read(const uint8_t *data, size_t len, char *name, size_t cap, Nfs3Car *car);

/* the slide's photo as RGB (malloc'd), its black borders cut off; NULL when the file is not such a slide */
uint8_t *nfs3_slide_rgb(const uint8_t *data, size_t len, int *width, int *height);

/* `src` (RGB, sw x sh) filling `dst` (dw x dh): what hangs over is cut evenly from both sides, each pixel the mean of its share */
void nfs3_picture_cover(const uint8_t *src, int sw, int sh, uint8_t *dst, int dw, int dh);

#endif
