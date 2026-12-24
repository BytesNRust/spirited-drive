/* port (Restomod, police_car): which added car each police car looked like (police_look.h), kept as the replay file's last block so it
 * plays the same. A car no longer installed plays as the original. */
#ifndef TNFS_RACE_REPLAY_POLICE_H
#define TNFS_RACE_REPLAY_POLICE_H

#include "game/race/race_replay_image.h"
#include "game/race/race_state.h"

#include <stddef.h>
#include <stdint.h>

enum { REPLAY_POLICE_MAGIC = 8, REPLAY_POLICE_BLOCK = REPLAY_POLICE_MAGIC + RACE_FIELD * REPLAY_CARS_ID };

/* 1 when any slot has a car's id */
int race_replay_police_any(const char ids[RACE_CARS][REPLAY_CARS_ID]);
void race_replay_police_put(const char ids[RACE_CARS][REPLAY_CARS_ID], uint8_t out[REPLAY_POLICE_BLOCK]);
/* `size` without this block, when the file ends in one */
size_t race_replay_police_body(const uint8_t *file, size_t size);
/* the ids into `ids` ("" none, or a name that is no id); 0 when the file has no block (every slot "") */
int race_replay_police_get(const uint8_t *file, size_t size, char ids[RACE_CARS][REPLAY_CARS_ID]);

#endif
