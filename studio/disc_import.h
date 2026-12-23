/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the importers of a player's disc (studio/nfs3.h, studio/nfs2.h) do to the piece `car new` made: the car's model put into it by car import, its
 * colours as the card's choices, a key of its mod.ini. */
#ifndef TNFS_STUDIO_DISC_IMPORT_H
#define TNFS_STUDIO_DISC_IMPORT_H

#include "formats/exchange.h"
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
/* car import of the model into the piece: mesh, wheels, scale, picture and paint shades. The source files it writes in the piece are removed again. */
int disc_import_model(const char *piece, const char *donor, const char *data, const char *wheel_size, const Nfs3Model *m, ExchangeError *err);

#endif
