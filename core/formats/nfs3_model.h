/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Need for Speed III car (formats/nfs3.h) as what `car import` takes (formats/car_import.h): two OBJs, their one picture, the paint's
 * shades and the scale. The OBJ is in metres, Blender's frame (Y up, -Z forward, faces counter-clockwise from outside), the lowest wheel on y 0.
 *  - the near body is "high body", else the first part; the far model is the medium body (else the small one, else the near one);
 *  - the four wheels of each are one flat face at the wheel part's outer side, where the race puts its tyre frames;
 *  - a double-sided triangle (flag 4: wings, their supports) is given both ways, in an `outside` object, so that the race draws it after the
 *    body instead of sorting it under the body;
 *  - the picture's alpha says what a texel is: under 40 clear, under 200 paint (tinted with the car's first colour), else as it is. */
#ifndef TNFS_NFS3_MODEL_H
#define TNFS_NFS3_MODEL_H

#include "formats/nfs3.h"

enum { NFS3_RAMP = 23 };   /* the paint shades the race takes from !xxx for the player's car */

#define NFS3_MODEL_PICTURE "body.png"
#define NFS3_MODEL_MTL "newmtl car\nmap_Kd " NFS3_MODEL_PICTURE "\n"

typedef struct {
    char *high, *low;                    /* the OBJs' text; both name `body.mtl` */
    uint8_t *png;                        /* the picture, RGBA */
    size_t png_len;
    uint8_t ramp[NFS3_RAMP * 3];         /* the paint's shades, 6 bits a channel, the brightest first */
    double scale;                        /* mesh units a metre: car import's --scale */
} Nfs3Model;

/* `tga` is car00.tga (type 2, 24 or 32 bits); `wheelbase` carp.txt's entry 24 in metres, 0 when unknown (the meshes are about 5 % large).
 * 0 with a reason in `err` when the car has no body or not the four wheels, or the picture is not such a TGA; `out` is then empty. */
int nfs3_model_make(const Nfs3Car *car, const uint8_t *tga, size_t tga_len, double wheelbase, Nfs3Model *out, ExchangeError *err);
void nfs3_model_free(Nfs3Model *model);

#endif
