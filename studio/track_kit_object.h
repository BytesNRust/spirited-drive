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
/* The stage's objects appended to the FAM `*fam` in place (freed and replaced); 0 with why. */
int track_kit_objects_into(const char *kit, int stage, uint8_t **fam, size_t *len, ExchangeError *err);

#endif
