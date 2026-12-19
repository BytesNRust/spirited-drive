/* race_replay_fine.h: the wheel's fine steering kept beside the replay's words, in the same slots, and its trailer. */
#include "game/race/race_replay_fine.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static int16_t buf[REPLAY_FINE_VALUES];

static RaceReplayWords at(int32_t clock, int32_t humans)
{
    return (RaceReplayWords){ .w4fbb0c = 1, .playback = 0, .humans = humans, .clock = clock };
}

static void test_recorded_values_play_back_in_their_slot(void)
{
    race_replay_fine_clear(buf);
    int32_t on[2] = { 1, 0 }, steer[2] = { -1234, 77 };
    RaceReplayWords w = at(8, 2);   /* clock 8: slot 2 */
    race_replay_fine_record(&w, on, steer, buf);
    on[0] = 0, on[1] = 1, steer[0] = 0, steer[1] = 32767, w = at(12, 2);
    race_replay_fine_record(&w, on, steer, buf);
    int32_t pon[2] = { 5, 5 }, psteer[2] = { 9, 9 };
    w = at(8, 2);
    race_replay_fine_play(&w, pon, psteer, buf);
    CHECK_EQ_INT(pon[0], 1); CHECK_EQ_INT(psteer[0], -1234);
    CHECK_EQ_INT(pon[1], 0); CHECK_EQ_INT(psteer[1], 0);   /* the keys' human: off */
    w = at(12, 2);
    race_replay_fine_play(&w, pon, psteer, buf);
    CHECK_EQ_INT(pon[0], 0); CHECK_EQ_INT(pon[1], 1); CHECK_EQ_INT(psteer[1], 32767);
    w = at(16, 2);   /* never recorded */
    race_replay_fine_play(&w, pon, psteer, buf);
    CHECK_EQ_INT(pon[0] + pon[1], 0);
}

static void test_a_recording_over_a_slot_replaces_it_and_playback_leaves_it(void)
{
    race_replay_fine_clear(buf);
    int32_t on[2] = { 1, 0 }, steer[2] = { 500, 0 };
    RaceReplayWords w = at(40, 1);
    race_replay_fine_record(&w, on, steer, buf);
    on[0] = 0;   /* the cut: the same clock again, this time on the keys */
    race_replay_fine_record(&w, on, steer, buf);
    int32_t pon[2], psteer[2];
    race_replay_fine_play(&w, pon, psteer, buf);
    CHECK_EQ_INT(pon[0], 0);
    on[0] = 1, w.playback = 1;   /* a replay playing back writes nothing */
    race_replay_fine_record(&w, on, steer, buf);
    race_replay_fine_play(&w, pon, psteer, buf);
    CHECK_EQ_INT(pon[0], 0);
    w.playback = 0, w.w4fbb0c = 0;   /* nor does a race that records nothing */
    race_replay_fine_record(&w, on, steer, buf);
    race_replay_fine_play(&w, pon, psteer, buf);
    CHECK_EQ_INT(pon[0], 0);
}

static void test_a_clock_past_the_slots_is_ignored(void)
{
    race_replay_fine_clear(buf);
    int32_t on[2] = { 1, 1 }, steer[2] = { 1, 2 };
    RaceReplayWords w = at(4 * REPLAY_SLOTS + 8, 2);
    race_replay_fine_record(&w, on, steer, buf);
    CHECK(!race_replay_fine_any(buf));
    w = at(-4, 2);
    race_replay_fine_record(&w, on, steer, buf);
    CHECK(!race_replay_fine_any(buf));
}

static void test_the_trailer_round_trips_and_is_found_last(void)
{
    race_replay_fine_clear(buf);
    int32_t on[2] = { 1, 1 }, steer[2] = { -32767, 32767 };
    RaceReplayWords w = at(4 * (REPLAY_SLOTS - 1), 2);   /* the last slot */
    race_replay_fine_record(&w, on, steer, buf);
    CHECK(race_replay_fine_any(buf));
    const size_t body = 1000;
    uint8_t *file = calloc(1, body + REPLAY_FINE_BLOCK);
    race_replay_fine_put(buf, file + body);
    int16_t back[REPLAY_FINE_VALUES];
    CHECK_EQ_INT(race_replay_fine_get(file, body + REPLAY_FINE_BLOCK, back), 1);
    CHECK(memcmp(back, buf, sizeof back) == 0);
    CHECK_EQ_INT((int)race_replay_fine_body(file, body + REPLAY_FINE_BLOCK), (int)body);
    CHECK_EQ_INT((int)race_replay_fine_body(file, body), (int)body);   /* none */
    CHECK_EQ_INT((int)race_replay_fine_body(file, 10), 10);
    file[body + 3] ^= 1;   /* not our magic */
    CHECK_EQ_INT(race_replay_fine_get(file, body + REPLAY_FINE_BLOCK, back), 0);
    CHECK(!race_replay_fine_any(back));
    CHECK_EQ_INT((int)race_replay_fine_body(file, body + REPLAY_FINE_BLOCK), (int)(body + REPLAY_FINE_BLOCK));
    free(file);
}

int main(void)
{
    test_recorded_values_play_back_in_their_slot();
    test_a_recording_over_a_slot_replaces_it_and_playback_leaves_it();
    test_a_clock_past_the_slots_is_ignored();
    test_the_trailer_round_trips_and_is_found_last();
    return TEST_REPORT();
}
