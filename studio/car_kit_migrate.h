/* tnfs-studio car migrate: a car kit with the banks at its top (model/) brought to PSDs in art-source/textures.
 *
 *   tnfs-studio car migrate KIT_DIR [--check | --undo]
 *
 * The work is done in a copy, KIT_DIR.migrating, which takes the kit's place only when it makes the same car file and the same masks as the kit did;
 * the kit as it was stays beside it as KIT_DIR.before-textures. --check does the same and keeps nothing. --undo gives the old kit back and keeps
 * the migrated one as KIT_DIR.after-textures. */
#ifndef TNFS_STUDIO_CAR_KIT_MIGRATE_H
#define TNFS_STUDIO_CAR_KIT_MIGRATE_H

#include "formats/exchange.h"

/* argv[0] is "car", argv[1] "migrate". 0 with `err` filled on failure. */
int car_kit_migrate_command(int argc, char **argv, ExchangeError *err);

#endif
