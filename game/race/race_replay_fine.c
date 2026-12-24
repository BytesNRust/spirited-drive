/* The wheel's fine steering beside the replay's words (race_replay_fine.h). */
#include "game/race/race_replay_fine.h"
#include "game/race/race_replay_police.h"

#include <string.h>

enum { CLOCK_STEP = 4 };   /* race_replay.c's: a slot every 4 ticks of the clock */

static const char MAGIC[REPLAY_FINE_MAGIC] = { 'T', 'N', 'F', 'S', 'F', 'I', 'N', '1' };

void race_replay_fine_clear(int16_t values[REPLAY_FINE_VALUES])
{
    for (int i = 0; i < REPLAY_FINE_VALUES; i++) values[i] = (int16_t)FINE_NONE;
}

static int slot_of(const RaceReplayWords *w)
{
    const int32_t slot = w->clock / CLOCK_STEP;
    return w->clock >= 0 && slot < REPLAY_SLOTS ? slot : -1;
}

void race_replay_fine_record(const RaceReplayWords *w, const int32_t *on, const int32_t *steer, int16_t values[REPLAY_FINE_VALUES])
{
    const int slot = slot_of(w);
    if (w->w4fbb0c == 0 || w->playback == 1 || slot < 0) return;
    for (int32_t i = 0; i < w->humans && i < REPLAY_FINE_HUMANS; i++) {
        int32_t v = on[i] != 0 ? steer[i] : FINE_NONE;
        if (v <= FINE_NONE) v = FINE_NONE + 1;   /* the value's own range is -32767..32767: -32768 is none */
        if (v > 32767) v = 32767;
        values[i * REPLAY_SLOTS + slot] = (int16_t)(on[i] != 0 ? v : FINE_NONE);
    }
}

void race_replay_fine_play(const RaceReplayWords *w, int32_t *on, int32_t *steer, const int16_t values[REPLAY_FINE_VALUES])
{
    const int slot = slot_of(w);
    for (int32_t i = 0; i < w->humans && i < REPLAY_FINE_HUMANS; i++) {
        const int32_t v = slot < 0 ? FINE_NONE : values[i * REPLAY_SLOTS + slot];
        on[i] = v != FINE_NONE, steer[i] = v != FINE_NONE ? v : 0;
    }
}

int race_replay_fine_any(const int16_t values[REPLAY_FINE_VALUES])
{
    for (int i = 0; i < REPLAY_FINE_VALUES; i++)
        if (values[i] != FINE_NONE) return 1;
    return 0;
}

void race_replay_fine_put(const int16_t values[REPLAY_FINE_VALUES], uint8_t out[REPLAY_FINE_BLOCK])
{
    memcpy(out, MAGIC, sizeof MAGIC);
    for (int i = 0; i < REPLAY_FINE_VALUES; i++)
        out[REPLAY_FINE_MAGIC + 2 * i] = (uint8_t)(uint16_t)values[i], out[REPLAY_FINE_MAGIC + 2 * i + 1] = (uint8_t)((uint16_t)values[i] >> 8);
}

size_t race_replay_fine_body(const uint8_t *file, size_t size)
{
    size = race_replay_police_body(file, size);   /* port: the police cars' looks are after this block */
    if (file == NULL || size <= REPLAY_FINE_BLOCK || memcmp(file + size - REPLAY_FINE_BLOCK, MAGIC, sizeof MAGIC) != 0) return size;
    return size - REPLAY_FINE_BLOCK;
}

int race_replay_fine_get(const uint8_t *file, size_t size, int16_t values[REPLAY_FINE_VALUES])
{
    race_replay_fine_clear(values);
    size = race_replay_police_body(file, size);
    if (race_replay_fine_body(file, size) == size) return 0;
    const uint8_t *const at = file + size - REPLAY_FINE_BLOCK + REPLAY_FINE_MAGIC;
    for (int i = 0; i < REPLAY_FINE_VALUES; i++) values[i] = (int16_t)((uint16_t)at[2 * i] | (uint16_t)at[2 * i + 1] << 8);
    return 1;
}
