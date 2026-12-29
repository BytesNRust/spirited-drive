/* A new scenery object for a whole track's stage (a track kit, formats/track_kit_paths.h): an OBJ and its pictures (formats/track_object.h)
 * kept as stage<n>/objects/NN.pair, the built art files of the stage carrying them after the CD's own, and a descriptor of the stage's road
 * that shows it, one no placed object uses. */
#ifndef TNFS_STUDIO_TRACK_KIT_OBJECT_H
#define TNFS_STUDIO_TRACK_KIT_OBJECT_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

/* The object of `obj_path` (its mtllib and map_Kd beside it) added to stage `stage` of the kit: the descriptor that shows it, or -1 with why
 * in `err` and the kit as it was (an OBJ or a picture that cannot be used, no free descriptor, the 30th object, an art file too large). */
int track_kit_add_object(const char *kit, int stage, const char *obj_path, ExchangeError *err);
/* Descriptor `d` of the stage's road, when it shows a model added to the kit that no placed object uses, back as the base's road has it: 1, or
 * 0 with why. The object's file stays (the others keep their numbers, and Undo can show it again). */
int track_kit_take_out(const char *kit, int stage, int d, ExchangeError *err);
/* As track_kit_add_object, but the new object goes after every file of the stage, also one no descriptor shows: for a session that can
 * still Undo a model taken out. */
int track_kit_add_object_after(const char *kit, int stage, const char *obj_path, ExchangeError *err);
/* How many objects the stage's art has of its own (a model added to the kit is numbered from there); 0 with why. */
int track_kit_base_objects(const char *kit, int stage, uint32_t *count, ExchangeError *err);
/* The stage's objects, up to the last one the road shows, appended to the FAM `*fam` in place (freed and replaced); 0 with why. */
int track_kit_objects_into(const char *kit, int stage, uint8_t **fam, size_t *len, ExchangeError *err);
/* The same but those of the bits in `skip` (bit k the object k), for the ones taken out of a from-scratch track. */
int track_kit_objects_but(const char *kit, int stage, uint64_t skip, uint8_t **fam, size_t *len, ExchangeError *err);
/* The stage's objects in `dir`, stage<n>/objects/NN.pair. */
int track_kit_object_count(const char *dir, int stage);
/* The object of `obj_path` kept as the next stage<n>/objects/NN.pair of `dir`, when the FAM `fam` (which has the ones kept before) takes it and there
 * are fewer than `most`: its number NN, or -1 with why and nothing written. For a folder with no road of its own to name it (a from-scratch track). */
int track_kit_object_keep(const char *dir, int stage, const char *obj_path, const uint8_t *fam, size_t fam_len, int most, ExchangeError *err);

#endif
