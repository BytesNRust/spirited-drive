/* tnfs-studio car kit and car build: a car's flat sources and the car made from them (dep85; formats/car_kit.h, formats/car_kit_paths.h).
 *
 *   tnfs-studio car kit PIECE_DIR KIT_DIR
 *   tnfs-studio car build KIT_DIR
 *
 * car kit lays a car piece (its mod.ini, card, SIMDATA files, masks and photos) out as a kit's sources, with a README.txt, into a folder
 * that has no files yet: the masks lose their stem level, the photos go to photos/. car build makes build/piece/ (the piece as the game
 * installs it) and build/<id>.zip from the kit's sources alone, and writes nothing else: build/ is the build's, made again each time. */
#ifndef TNFS_STUDIO_CAR_KIT_H
#define TNFS_STUDIO_CAR_KIT_H

#include <stdint.h>

#include "formats/car_piece.h"
#include "formats/exchange.h"

/* car build, without the talk: build/piece/ and build/<id>.zip made again from the kit's sources (the Studio window's Build runs it in a thread). `verbose`
 * prints what car build prints. `moved` (NULL: not asked) gets how many pixels of the textures took the nearest colour of the car's palette. 0 with `err`
 * filled on failure. */
int car_kit_build_dir(const char *kit, int verbose, uint32_t *moved, ExchangeError *err);
/* the same without the zip: build/piece/ alone, for what the zip would hold to be looked at first */
int car_kit_build_files(const char *kit, ExchangeError *err);

/* the kit `kit` (an empty or new folder) laid out from the car piece `piece`, as car kit does it, without the talk */
int car_kit_from_piece(const char *piece, const char *kit, ExchangeError *err);

/* the game car the kit was made from, its CD stem ("TSUPRA"), written to and read from <kit>/studio/origin.ini (Studio's own file, never in the zip): what
 * says which CD files a kit's are set against, since the card's sound_from is the author's to change. The read gives 0 for a kit with no record. */
int car_kit_save_base(const char *kit, const char *base, ExchangeError *err);
/* the same for the kit a Retouch works in: origin=retouch, so that the Library shows it as part of the Retouch */
int car_kit_save_retouch(const char *kit, const char *base, ExchangeError *err);
int car_kit_base(const char *kit, char *base, size_t cap);

/* the CFM `kit`'s sources make, built the way car build does, without the piece around it (no card, PBS or PDN needed, nothing written): in *cfm, malloc'd. For
 * the migration of the originals (a traffic car has no PBS, so car build refuses it), which checks the CFM is the original's byte for byte. */
int car_kit_cfm_of_dir(const char *kit, uint8_t **cfm, size_t *cfm_len, ExchangeError *err);

/* `made`, a kit about to take the place of `kit`'s files, gets `kit`'s own PSD (a person's layers) for every texture whose bank picture and mask did not
 * change; a PSD of a texture that did is kept as NAME.before-<action>.psd, which is no source. The other files of art-source/textures go over too */
int car_kit_keep_psds(const char *kit, const char *made, const char *action, ExchangeError *err);

/* art-generated (banks, masks) brought up to the PSDs of art-source/textures, as a build does first; nothing built */
int car_kit_apply_textures(const char *kit, ExchangeError *err);

/* art-generated made read-only, with a README.txt saying where to edit instead. Studio writes it again from art-source on every save and build. */
void car_kit_lock(const char *kit);

/* art-source/textures made again from the banks and art-generated/car_masks, over the PSDs there: for masks put into a kit that has just been made */
int car_kit_remake_textures(const char *kit, ExchangeError *err);

/* a new skin of the kit, skins/<name>/: a copy of every texture PSD of the car, in art-source/skins/<name>/ (car_skins.h), to paint over. 0 with `err` filled for a
 * name that is none, a skin that is there, or one over the piece's limit. */
int car_kit_skin_new(const char *kit, const char *name, ExchangeError *err);
/* the names of the kit's skins, at most `max`; returns how many */
int car_kit_skins(const char *kit, char (*names)[CAR_PIECE_SKIN_NAME_MAX + 1], int max);

/*   tnfs-studio car skin KIT_DIR NAME   (car_kit_skin_new)
 * argv[0] is "car", argv[1] "kit", "skin" or "build". 0 with `err` filled on failure. */
int car_kit_command(int argc, char **argv, ExchangeError *err);
int car_build_command(int argc, char **argv, ExchangeError *err);

#endif
