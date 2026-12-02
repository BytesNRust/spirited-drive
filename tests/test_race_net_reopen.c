/* A host whose last guest left the race takes joins again: its words are those of a game just made (race_net_host_start) */
#include "tests/test.h"

#include "game/race/race_net.h"
#include "game/race/race_net_words.h"

#include <string.h>

int main(void)
{
    uint8_t state[RACE_NET_STATE];
    memset(state, 0, sizeof state);
    put_state_word(state, RACE_NET_AT_HUMANS, 2), put_state_word(state, RACE_NET_AT_OTHERS, 1), put_state_word(state, RACE_NET_AT_TO, 3);
    RaceNetReopen r = { 0 };
    r.dropped = 1, r.unknown_4bc6ac = 0, r.joined = 0, r.counted = 0x6;
    r.counts.unknown_4bc6d8 = 2, r.counts.unknown_4bc6da = 1;
    r.queue_head = 7, r.unknown_50a36c = 9, r.queue_count = 5;
    r.state = state;
    race_net_reopen(&r);
    CHECK_EQ_INT(r.dropped, 0);
    CHECK_EQ_INT(r.unknown_4bc6ac, 1);   /* guests are taken again, and one that goes in the lobby no longer ends the game */
    CHECK_EQ_INT(r.joined, 0);
    CHECK_EQ_INT(r.counted, 0);
    CHECK_EQ_INT(r.counts.unknown_4bc6d8, 1);
    CHECK_EQ_INT(r.counts.unknown_4bc6da, 0);
    CHECK_EQ_INT(r.queue_head, 0);
    CHECK_EQ_INT(r.unknown_50a36c, 0);
    CHECK_EQ_INT(r.queue_count, 0);
    CHECK_EQ_INT(state_word(state, RACE_NET_AT_HUMANS), 1);
    CHECK_EQ_INT(state_word(state, RACE_NET_AT_OTHERS), 0);
    CHECK_EQ_INT(state_word(state, RACE_NET_AT_TO), 0);
    return TEST_REPORT();
}
