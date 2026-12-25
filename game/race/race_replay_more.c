#include "game/race/race_replay_more.h"

#include <string.h>

static const char MAGIC[REPLAY_MORE_MAGIC] = { 'T', 'N', 'F', 'S', 'M', 'O', 'R', '1' };

typedef char marks_fit[sizeof ((RaceState *)0)->port_marks_more == REPLAY_MARKS * REPLAY_MORE_MARK ? 1 : -1];

void race_replay_more_put(const RaceState *race, const uint8_t *recording, uint8_t out[REPLAY_MORE_BLOCK])
{
    memcpy(out, MAGIC, sizeof MAGIC);
    memcpy(out + REPLAY_MORE_MAGIC, recording + REPLAY_RECORDING_SIZE, REPLAY_MORE_BYTES);
    memcpy(out + REPLAY_MORE_MAGIC + REPLAY_MORE_BYTES, race->port_marks_more, sizeof race->port_marks_more);
}

size_t race_replay_more_body(const uint8_t *file, size_t size)
{
    if (file == NULL || size <= REPLAY_MORE_BLOCK || memcmp(file + size - REPLAY_MORE_BLOCK, MAGIC, sizeof MAGIC) != 0) return size;
    return size - REPLAY_MORE_BLOCK;
}

int race_replay_more_get(const uint8_t *file, size_t size, RaceState *race, uint8_t *recording)
{
    memset(recording + REPLAY_RECORDING_SIZE, 0, REPLAY_MORE_BYTES);
    memset(race->port_marks_more, 0, sizeof race->port_marks_more);
    if (race_replay_more_body(file, size) == size) return 0;
    const uint8_t *const at = file + size - REPLAY_MORE_BLOCK + REPLAY_MORE_MAGIC;
    memcpy(recording + REPLAY_RECORDING_SIZE, at, REPLAY_MORE_BYTES);
    memcpy(race->port_marks_more, at + REPLAY_MORE_BYTES, sizeof race->port_marks_more);
    return 1;
}
