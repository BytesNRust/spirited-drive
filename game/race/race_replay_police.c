#include "game/race/race_replay_police.h"

#include "formats/mod_ini.h"
#include "game/race/race_replay_more.h"

#include <string.h>

static const char MAGIC[REPLAY_POLICE_MAGIC] = { 'T', 'N', 'F', 'S', 'C', 'O', 'P', '1' };

int race_replay_police_any(const char ids[RACE_CARS][REPLAY_CARS_ID])
{
    for (int i = 0; i < RACE_FIELD; i++)
        if (ids[i][0] != '\0') return 1;
    return 0;
}

void race_replay_police_put(const char ids[RACE_CARS][REPLAY_CARS_ID], uint8_t out[REPLAY_POLICE_BLOCK])
{
    memset(out, 0, REPLAY_POLICE_BLOCK);
    memcpy(out, MAGIC, sizeof MAGIC);
    for (int i = 0; i < RACE_FIELD; i++)
        memcpy(out + REPLAY_POLICE_MAGIC + REPLAY_CARS_ID * i, ids[i], strnlen(ids[i], REPLAY_CARS_ID - 1));
}

size_t race_replay_police_body(const uint8_t *file, size_t size)
{
    size = race_replay_more_body(file, size);   /* port (More traffic): the cars past the ninth are after this block */
    if (file == NULL || size <= REPLAY_POLICE_BLOCK || memcmp(file + size - REPLAY_POLICE_BLOCK, MAGIC, sizeof MAGIC) != 0) return size;
    return size - REPLAY_POLICE_BLOCK;
}

int race_replay_police_get(const uint8_t *file, size_t size, char ids[RACE_CARS][REPLAY_CARS_ID])
{
    memset(ids, 0, RACE_CARS * (size_t)REPLAY_CARS_ID);
    size = race_replay_more_body(file, size);
    if (race_replay_police_body(file, size) == size) return 0;
    const uint8_t *const at = file + size - REPLAY_POLICE_BLOCK + REPLAY_POLICE_MAGIC;
    for (int i = 0; i < RACE_FIELD; i++) {
        char id[REPLAY_CARS_ID];
        memcpy(id, at + REPLAY_CARS_ID * i, REPLAY_CARS_ID);
        if (memchr(id, 0, REPLAY_CARS_ID) != NULL && id[0] != '\0' && mod_ini_id_ok(id)) memcpy(ids[i], id, REPLAY_CARS_ID);
    }
    return 1;
}
