/* port (BYTES-685): an Edition or a tournament of the player's made into a mod of its own, ready to publish: a zip with a mod.ini (needs= every
 * car, track and tweak its recipe names that is not the game's own, by id; made_with= the versions installed now) and the recipe as it is,
 * checked as an install checks it, in <player folder>/exports/<id>-<version>.zip (one of that name is replaced). */
#ifndef TNFS_MOD_EXPORT_H
#define TNFS_MOD_EXPORT_H

#include "formats/mod_ini.h"

#include <stddef.h>

typedef struct {
    const char *id, *version, *author;   /* the mod's; author "" or NULL: none */
} ModExportCard;

enum { MOD_EXPORT_PATH = 160 };

/* `type` (MOD_TYPE_EDITION or MOD_TYPE_TOURNAMENT): the one named `from`, the player's file of it, else an installed mod's. 1 with the zip's
 * path under the player's folder in `path`; 0 with the reason in `why`, nothing written */
int mod_export(int type, const char *from, const ModExportCard *card, char path[MOD_EXPORT_PATH], char *why, size_t why_cap);

#endif
