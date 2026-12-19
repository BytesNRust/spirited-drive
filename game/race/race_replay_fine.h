/* port (wheel fine steering): the wheel's steering kept beside the replay's words. One int16 per human per slot (a slot every 4 ticks, REPLAY_SLOTS of them), in
 * the recording's own order; FINE_NONE where the human steered by the word (keys, pad, no wheel). A replay with no such slot plays as it always did.
 * In the file it is a last block, after every other trailer: the 8 bytes "TNFSFIN1" and the values (LE), written only when some slot has one. An older build
 * does not know the longer file: a Replay.rpl (the exe's layout plus our trailers, read by what it holds) plays with the word's 6 bits, and a Replay.rpx (its sizes
 * are exact) is refused as not a replay. */
#ifndef TNFS_RACE_REPLAY_FINE_H
#define TNFS_RACE_REPLAY_FINE_H

#include "game/race/fine_queue.h"
#include "game/race/race_replay.h"

#include <stddef.h>
#include <stdint.h>

enum { REPLAY_FINE_HUMANS = 2, REPLAY_FINE_VALUES = REPLAY_FINE_HUMANS * REPLAY_SLOTS, REPLAY_FINE_MAGIC = 8,
       REPLAY_FINE_BLOCK = REPLAY_FINE_MAGIC + 2 * REPLAY_FINE_VALUES };

/* every slot none */
void race_replay_fine_clear(int16_t values[REPLAY_FINE_VALUES]);

/* race_replay_record's twin: with 004fbb0c set and playback not 1, each human's value (on[i] and steer[i], RaceState.port_fine_on and port_fine_steer) into
 * its slot of the clock, none when off; replaces what was there (a cut records over its slots again) */
void race_replay_fine_record(const RaceReplayWords *w, const int32_t *on, const int32_t *steer, int16_t values[REPLAY_FINE_VALUES]);

/* race_replay_play's twin: each human's on[i] and steer[i] from the slot of the clock (off and 0 where none) */
void race_replay_fine_play(const RaceReplayWords *w, int32_t *on, int32_t *steer, const int16_t values[REPLAY_FINE_VALUES]);

/* 1 when some slot has a value */
int race_replay_fine_any(const int16_t values[REPLAY_FINE_VALUES]);

/* the block, REPLAY_FINE_BLOCK bytes */
void race_replay_fine_put(const int16_t values[REPLAY_FINE_VALUES], uint8_t out[REPLAY_FINE_BLOCK]);

/* the size of the file without its last block when it ends with ours; `size` when it does not */
size_t race_replay_fine_body(const uint8_t *file, size_t size);

/* the values of the file's last block into `values` and 1; none (all) and 0 when it has no such block */
int race_replay_fine_get(const uint8_t *file, size_t size, int16_t values[REPLAY_FINE_VALUES]);

#endif
