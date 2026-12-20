/* port (wheel fine steering): the wheel's steering travels beside each control word, in the same slot of the player's input queue (input_queue.h), so the car that takes the word at
 * clock c steers by what the wheel read when that word was put, never by a later read. A slot with no value (keys steered, the word was repeated or replaced, a link race) is "none":
 * the car steers by the word as before. */
#ifndef TNFS_FINE_QUEUE_H
#define TNFS_FINE_QUEUE_H

#include "game/race/input_queue.h"

#include <stdint.h>

enum { FINE_NONE = -32768 };

typedef struct {
    int16_t value[RACE_PLAYERS][INPUT_SLOTS];
} FineQueue;

/* every slot none */
void fine_queue_clear(FineQueue *f);

/* the value read with the word put now in `q` (input_put steps q->clock after it: call this first); `mirrored` turns the wheel to the other side as the word's steering is */
void fine_queue_put(FineQueue *f, int32_t player, const InputQueue *q, int32_t fine, int32_t mirrored);

/* the value of `slot` of `player`, taken once: none afterwards, so a repeated or stand-in word cannot reuse it */
int32_t fine_queue_take(FineQueue *f, int32_t player, int32_t slot);

/* after a pause: every slot of `player` that holds a value takes `fine` (the wheel now; FINE_NONE: nothing changes), mirrored as fine_queue_put does */
void fine_queue_refresh(FineQueue *f, int32_t player, int32_t fine, int32_t mirrored);

/* the race's per player fields for `value` (FINE_NONE: off) */
void fine_queue_apply(RaceState *race, int32_t player, int32_t value);

#endif
