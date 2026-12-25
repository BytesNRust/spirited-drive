/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the importers of a player's disc (studio/nfs3.h, studio/nfs2.h) do to the piece `car new` made: the car's model put into it by car import, its
 * colours as the card's choices, a key of its mod.ini. */
#ifndef TNFS_STUDIO_DISC_IMPORT_H
#define TNFS_STUDIO_DISC_IMPORT_H

#include "formats/exchange.h"
#include "formats/mod_ini.h"
#include "formats/nfs3_model.h"
#include "formats/pbs.h"
#include "formats/pdn.h"
#include "formats/psx_vag.h"

#include <stdint.h>

/* the piece's performance records, unpacked, given to `apply` and written back packed when it returns 1 */
typedef int (*DiscPhysics)(const void *source, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err);
int disc_physics(const char *piece, const char *stem, DiscPhysics apply, const void *source, ExchangeError *err);
/* one key of the piece's mod.ini set */
int disc_card_set(const char *piece, const char *key, const char *value, ExchangeError *err);
/* the car's colours (`m->paints`) as the card's Color choices and the masks of the body's texture `stem`; nothing to do with one colour */
int disc_apply_paints(const char *piece, const char *stem, const Nfs3Model *m, ExchangeError *err);
/* a sample of the disc's as the piece's `rel`: a 16-bit mono WAV at its own rate. A `loop` (the engine) is closed so it repeats without a click. */
int disc_put_wav(const char *piece, const char *rel, const PsxVag *v, int loop, ExchangeError *err);
/* car import of the model into the piece: mesh, wheels, scale, picture and paint shades; then the collision box of that mesh into the PDN and
 * PBS of `stem`. The source files it writes in the piece are removed again. */
int disc_import_model(const char *piece, const char *stem, const char *donor, const char *data, const char *wheel_size, const Nfs3Model *m, ExchangeError *err);

/* The disc's photo `rgb` as the piece's Car Showcase photo number `count` + 1, added to `set` and named in `list` (mod.ini's photos=). 0 with `err`. */
typedef struct {
    FileSet set;
    int count;
    char list[MOD_INI_PHOTOS_MAX * (MOD_INI_PHOTO_NAME_MAX + 1)];
} DiscPhotos;
/* `rgb` filling w x h, as a PNG added to `set` under `name` */
int disc_picture_add(FileSet *set, const char *name, const uint8_t *rgb, int rgb_w, int rgb_h, int w, int h);
int disc_photo_add(DiscPhotos *p, const uint8_t *rgb, int w, int h, ExchangeError *err);
/* the photos gathered written in the piece and listed on its card; nothing to do with none. Frees them. */
int disc_photos_write(DiscPhotos *p, const char *piece, int ok, ExchangeError *err);

/* An import over a piece that is there already keeps its card.png when it is not New car's generic one: taken before `car new`, put back after the import.
 * NULL when there is none to keep. */
uint8_t *disc_card_keep(const char *piece, size_t *size);
/* `kept` (freed here) written back; 0 with `err` when it cannot be */
int disc_card_restore(const char *piece, uint8_t *kept, size_t size, ExchangeError *err);

#endif
