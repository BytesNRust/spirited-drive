/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the pictures of an Over Drivin' PS1 car (the .psh member of its archive, formats/od1.h: a SHPP directory of 4bpp images, each with its own
 * 16 colours of BGR555) made into a car's texture bank (SHPI, formats/shpi_build.h) with one palette for all of them. */
#ifndef TNFS_OD1_BANK_H
#define TNFS_OD1_BANK_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

/* the picture od1_bank adds for the windows, which the PS1 draws with none (formats/od1_mesh.h names them after it) */
#define OD1_GLASS_PICTURE "glas"

/* The bank, malloc'd, its length in `out_size`: "!PAL" (type 0x24, 8 bits a channel) then each picture under its own name and OD1_GLASS_PICTURE, the windows'; a pixel
 * of the PS1's see-through colour 0 is 0xFF. 0 with `err` when the bytes are not a SHPP of 4bpp pictures or they use more than the 250 colours a bank has free. */
int od1_bank(const uint8_t *psh, size_t size, uint8_t **out, size_t *out_size, ExchangeError *err);

/* A picture of the second bank that differs from the first's of its name: `indexes` (w x h) into `palette` (RGB, 8 bits a channel), the made bank's. 0 to
 * stop. */
typedef int (*Od1SkinFn)(void *ctx, const char name[4], const uint8_t *indexes, int w, int h, const uint8_t palette[768]);

/* od1_bank of `psh`, whose palette also takes the colours of `other`, the same car's bank in a second colour (those past the 250 become the nearest); `fn`
 * for each picture of `other` that differs. 1; 2 when the two banks' pictures are not of the same sizes or `other` cannot be read (the bank is made, `fn`
 * is not called); 0 with `err` as od1_bank, or when `fn` returns 0. `glass` is the car's baked glass (formats/od1_mesh.h: RGB, GLASS_BAKE_SIDE square),
 * or NULL, the glass then black. */
int od1_bank_pair(const uint8_t *psh, size_t size, const uint8_t *other, size_t other_size, Od1SkinFn fn, void *ctx, const uint8_t *glass, uint8_t **out,
                  size_t *out_size, ExchangeError *err);

/* The picture `name`, opened on its own: `pixels` (malloc'd, w x h) are BGR555 with bit 15 set, 0 see-through, and x, y the place its header gives.
 * 1; 0 with `err` when the bank has no such picture or it cannot be read. */
typedef struct {
    uint16_t *pixels;
    int w, h, x, y;
} Od1Picture;
int od1_picture(const uint8_t *psh, size_t size, const char name[4], Od1Picture *out, ExchangeError *err);

/* A picture with tail lights: `classes` (w x h) is its mask (formats/car_mask_codec.h), the texels of the PS1's marker colour CAR_MASK_BRAKE and the
 * rest CAR_MASK_BODY (their own colour, shining as the body). 0 to stop. */
typedef int (*Od1LampFn)(void *ctx, const char name[4], const uint8_t *classes, int w, int h);

/* `fn` for each picture of the SHPP that has the marker colour; a name that is not 4 letters or digits is passed over. 0 with `err` as od1_bank, or
 * when `fn` returns 0. */
int od1_bank_lamps(const uint8_t *psh, size_t size, Od1LampFn fn, void *ctx, ExchangeError *err);

/* The photo of a loading screen (its "load" picture, 640 x 240 at 16 bits, each line shown twice), malloc'd RGB, w x h: the part clear of the screen's
 * "LOADING...". NULL with `err` when the bytes hold no such picture. */
uint8_t *od1_photo_rgb(const uint8_t *psh, size_t size, int *w, int *h, ExchangeError *err);

#endif
