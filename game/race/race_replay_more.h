/* port (More traffic): a race with more cars than the original's nine keeps the cars past the ninth in its replay: their minutes after the original's
 * recording (the sixteen the original keeps) and their places in each mark (RaceState.port_marks_more). The file keeps both in its last block; the game
 * gives the file the .rpx name, so an older one says it is no replay instead of playing it wrongly. */
#ifndef TNFS_RACE_REPLAY_MORE_H
#define TNFS_RACE_REPLAY_MORE_H

#include "game/race/race_replay.h"
#include "game/race/race_replay_seek.h"
#include "game/race/race_state.h"

#include <stddef.h>
#include <stdint.h>

enum {
    REPLAY_OTHERS_KEPT = 8,                                  /* the original's cars not human in a minute */
    REPLAY_MORE_OTHERS = RACE_CARS - 1 - REPLAY_OTHERS_KEPT, /* and those past them, one human at least */
    REPLAY_MINUTES = 0x10,
    REPLAY_MORE_BYTES = REPLAY_MINUTES * REPLAY_MORE_OTHERS * REPLAY_OTHER,
    REPLAY_MORE_ROOM = REPLAY_RECORDING_SIZE + REPLAY_MORE_BYTES, /* the recording's buffer, theirs after the original's */
    REPLAY_MORE_MARK_CARS = RACE_CARS - RACE_FIELD,          /* a mark's by_node and by_progress words past the ninth */
    REPLAY_MORE_MARK = 8 * REPLAY_MORE_MARK_CARS,
    REPLAY_MORE_MAGIC = 8,
    REPLAY_MORE_BLOCK = REPLAY_MORE_MAGIC + REPLAY_MORE_BYTES + REPLAY_MARKS * REPLAY_MORE_MARK
};

/* `recording` REPLAY_MORE_ROOM bytes */
void race_replay_more_put(const RaceState *race, const uint8_t *recording, uint8_t out[REPLAY_MORE_BLOCK]);
/* `size` without this block, when the file ends in one */
size_t race_replay_more_body(const uint8_t *file, size_t size);
/* the block into the recording's tail and the marks; 0 when the file has none (both cleared) */
int race_replay_more_get(const uint8_t *file, size_t size, RaceState *race, uint8_t *recording);

#endif
