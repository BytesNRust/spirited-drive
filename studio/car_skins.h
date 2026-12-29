/* A car kit's skins (BYTES-683). The source of a skin is art-source/skins/<name>/<near|far>/NAME.psd, a copy of the car's PSD to paint over (layers
 * "texture" and "mask"); Studio makes art-generated/skins/<name>/ from them, the piece's skins/<name>/: the PNG of each texture that has a PSD, and the
 * skin's full set of masks, since the game replaces the car's masks with a skin's and does not merge them. */
#ifndef TNFS_CAR_SKINS_H
#define TNFS_CAR_SKINS_H

#include "formats/car_kit.h"
#include "formats/exchange.h"

/* The PSDs of `pngs`, skins as a piece has them ("<name>/<tex>[_lo][_mask].png"), into `out` as "<name>/<near|far>/NAME.psd" (and NAME.base.png).
 * `banks` are the two flat banks, `car_masks` the car's masks (what a skin without masks of its own shows). 0 with `err`. */
int car_skins_psds(const FileSet *pngs, const FileSet banks[CAR_KIT_LEVELS], const FileSet *car_masks, FileSet *out, ExchangeError *err);

/* A kit with PNG skins at its top (skins/, before BYTES-683): their PSDs are made and the folder is renamed skins.before-psd. Nothing without one. */
int car_skins_bring_over(const char *kit, ExchangeError *err);

/* art-generated/skins brought up to art-source/skins; `banks` are the two flat banks as just made, art-generated/car_masks already written */
int car_skins_make(const char *kit, const FileSet banks[CAR_KIT_LEVELS], ExchangeError *err);

/* what Studio made of one skin removed: for a skin being deleted */
void car_skins_forget(const char *kit, const char *name);

#endif
