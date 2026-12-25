/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Need for Speed III car (formats/nfs3.h) as what `car import` takes (formats/car_import.h): two OBJs, their one picture, the paint's
 * shades and the scale. The OBJ is in metres, Blender's frame (Y up, -Z forward, faces counter-clockwise from outside), the lowest wheel on y 0.
 *  - the near body is "high body", else the first part; the far model is the medium body (else the small one, else the near one);
 *    High Stakes keeps the cabin, the driver, their head and the mirrors apart, and the near body takes them too;
 *  - the four wheels of each are one flat face at the wheel part's outer side, where the race puts its tyre frames;
 *  - a double-sided triangle (flag 4: wings, their supports) is given both ways, in an `outside` object, so that the race draws it after the
 *    body instead of sorting it under the body;
 *  - the picture's alpha says what a texel is: under 40 clear, under 200 paint (tinted with the car's first colour), else as it is; in
 *    High Stakes' the paint is 200..239 and everything else from 40 up is as it is;
 *  - High Stakes' windows are the body's see-through triangles (flags 0x8 and 0x20), the cabin showing through them. Unless the interior is
 *    kept, the cabin, the driver and their head are left out and the windows take an opaque glass of their own picture, as the 1996 cars have
 *    them; the mirrors stay. An open car (no roof over the driver's head) would be left with a hole: it keeps its interior unless it is
 *    asked for. NFS III marks no windows: its cars are not touched;
 *  - with two or more different colours they are the card's Color choices (paints), painted where the mask says;
 *  - the FCE's light points (HF.. headlights, TR.. tail lights) become the mask's headlight and brake lamps at those spots. The disc has
 *    none for reversing lights. */
#ifndef TNFS_NFS3_MODEL_H
#define TNFS_NFS3_MODEL_H

#include "formats/mod_ini.h"
#include "formats/nfs3.h"

enum { NFS3_RAMP = 23 };   /* the paint shades the race takes from !xxx for the player's car */

#define NFS3_MODEL_PICTURE "body.png"
#define NFS3_MODEL_MATERIAL "body"   /* and the CFM texture's name: 4 letters, or the game reads no mask of it */
#define NFS3_MODEL_MTL "newmtl " NFS3_MODEL_MATERIAL "\nmap_Kd " NFS3_MODEL_PICTURE "\n"
#define NFS3_GLASS_PICTURE "glass.png"
#define NFS3_GLASS_MATERIAL "glas"   /* four letters, as the body's: the game reads its mask */
#define NFS3_MODEL_GLASS_MTL "newmtl " NFS3_GLASS_MATERIAL "\nmap_Kd " NFS3_GLASS_PICTURE "\n"   /* after NFS3_MODEL_MTL, with a glass */

/* what an import makes of a High Stakes car's interior and windows. AUTO, the default, discards a closed car's and keeps an open one's */
enum { NFS3_INTERIOR_AUTO, NFS3_INTERIOR_KEEP, NFS3_INTERIOR_DISCARD };

typedef struct {
    int choice;               /* NFS3_INTERIOR_* */
    uint8_t colour[3];        /* when discarded: the glass's colour, */
    int texture;              /* or 1: Studio's glass picture: dark grey glass with a black frame, baked to the car's windows, */
    const uint8_t *png;       /* or the modder's picture (a PNG, taken as opaque), before both */
    size_t png_len;
} Nfs3Interior;

/* automatic, the glass picture */
void nfs3_interior_default(Nfs3Interior *interior);

typedef struct {
    char *high, *low;                    /* the OBJs' text; both name `body.mtl` */
    uint8_t *png;                        /* the picture, RGBA */
    size_t png_len;
    uint8_t ramp[NFS3_RAMP * 3];         /* the paint's shades, 6 bits a channel, the brightest first */
    double scale;                        /* mesh units a metre: car import's --scale */
    double stretch[3];                   /* a listed car's real size (car_real_size.h): car import's --stretch; all 0 without */
    char paints[MOD_INI_PAINTS_MAX * 40]; /* mod.ini's paints=: the car's primary colours, "" when it has only one */
    uint8_t *mask;                       /* with paints or lamps: the picture's car mask (transparent = paint, greys = kept), a PNG; else NULL */
    size_t mask_len;
    uint8_t *wheel;                      /* the left front wheel seen from outside, a square PNG: car import's --wheel */
    size_t wheel_len;
    uint8_t *glass;                      /* the windows' picture, a PNG named NFS3_GLASS_PICTURE; NULL: no window was replaced */
    size_t glass_len;
    uint8_t *glass_mask;                 /* with `glass`: its car mask, all of it the glass's shine */
    size_t glass_mask_len;
    int high_stakes;                     /* the car has an interior that can be left out, */
    int open_car;                        /* it has no roof over the driver's head, */
    int discarded;                       /* and it was left out */
} Nfs3Model;

/* an uncompressed true colour TGA's texels as RGBA, the top row first (malloc'd); NULL with `err` */
uint8_t *nfs3_tga_rgba(const uint8_t *d, size_t len, int *width, int *height, ExchangeError *err);
/* the reverse lamps' points of the cars whose lamps sit away from the tail lights (NFS III's Corvettes: beside the plate), for a
 * car that has none; `code` is the disc's (CORV, VCOP...) */
void nfs3_reverse_points(Nfs3Car *car, const char *code);

/* `tga` is car00.tga (type 2, 24 or 32 bits); `wheelbase` carp.txt's entry 24 in metres, 0 when unknown (the meshes are about 5 % large).
 * `interior` NULL: nfs3_interior_default.
 * 0 with a reason in `err` when the car has no body or not the four wheels, or the picture is not such a TGA, or the modder's glass is no
 * picture; `out` is then empty. */
int nfs3_model_make(const Nfs3Car *car, const uint8_t *tga, size_t tga_len, double wheelbase, const Nfs3Interior *interior, Nfs3Model *out,
                    ExchangeError *err);
void nfs3_model_free(Nfs3Model *model);

/* mod.ini's paints= of the colours `rgb`, each colour once, named by `names[i]` (no `names`, or "": its hue); "" for one colour */
void nfs3_paints_format(const uint8_t rgb[][3], const char *const *names, int n, char *out, size_t cap);

/* the paint texels of `rgba` (n of them, by the alpha `car`'s game gives paint) tinted with `colour`, and made solid */
void nfs3_tint(const Nfs3Car *car, uint8_t *rgba, size_t n, const Nfs3Colour *colour);

#endif
