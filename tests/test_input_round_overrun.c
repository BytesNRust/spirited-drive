/* A guest's queues take the host's rounds; after a long stall the host catches up and can send more rounds than the queues hold (64) before
 * the guest takes them. The round that finds its slot not yet taken drops the game (0052b314) as in the exe: the race ends, cut off. Kept in
 * a copy of the words, the overrun went unseen, the race went on with slots overwritten, out of step with the other machines, and never ended. */
#include "tests/test.h"

#include "game/race/input_queue.h"

#include <string.h>

enum { HUMANS = 3 };

static void no_lock(void *ctx, uint32_t lock) { (void)ctx, (void)lock; }
static int16_t no_slot(void *ctx, uint32_t link) { (void)ctx, (void)link; return 0; }

typedef struct {
    InputQueue queues[RACE_PLAYERS];
    int16_t lost;
} Guest;

static void guest_start(Guest *g)
{
    memset(g, 0, sizeof *g);
    for (int i = 0; i < HUMANS; i++) g->queues[i].active = 1, g->queues[i].clock = 0;
}

/* one round from the host: a word for each human; returns 1 when that round dropped the game */
static int round_in(Guest *g, int16_t word)
{
    static const InputMessageOps ops = { NULL, no_lock, no_lock, no_slot };
    InputMessageWords m = { 0, { 1, 0, 0, 1, 0, 0 }, 0, 0, 0, HUMANS, 0 };
    uint8_t data[2 + 2 * HUMANS] = { 2, 0 };
    for (int i = 0; i < HUMANS; i++) data[2 + 2 * i] = (uint8_t)word, data[3 + 2 * i] = (uint8_t)((uint16_t)word >> 8);
    return input_on_round(&ops, g->queues, &m, 7, data, &g->lost);
}

/* rounds the queues hold: the game goes on */
static void test_rounds_fit(void)
{
    Guest g;
    guest_start(&g);
    for (int r = 0; r < INPUT_SLOTS; r++) CHECK_EQ_INT(round_in(&g, (int16_t)r), 0);
    CHECK_EQ_INT(g.lost, 0);
}

/* one round more than they hold: that round drops the game, once */
static void test_overrun_drops(void)
{
    Guest g;
    guest_start(&g);
    for (int r = 0; r < INPUT_SLOTS; r++) round_in(&g, (int16_t)r);
    CHECK_EQ_INT(round_in(&g, 99), 1);
    CHECK(g.lost != 0);
    CHECK_EQ_INT(round_in(&g, 100), 0);   /* already dropped: not again */
    CHECK(g.lost != 0);
}

/* a game already dropped (a link lost) stays dropped through any round */
static void test_dropped_stays(void)
{
    Guest g;
    guest_start(&g);
    g.lost = 1;
    CHECK_EQ_INT(round_in(&g, 5), 0);
    CHECK_EQ_INT(g.lost, 1);
}

/* the guest takes each round in time: no overrun however many come */
static void test_taken_in_time(void)
{
    Guest g;
    guest_start(&g);
    for (int r = 0; r < 3 * INPUT_SLOTS; r++) {
        CHECK_EQ_INT(round_in(&g, (int16_t)r), 0);
        InputWords w = { 1, 0, 0, 1, 0, 0 };
        for (int i = 0; i < HUMANS; i++) {
            uint32_t control = 0;
            CHECK_EQ_INT(input_take(&g.queues[i], &control, r & (INPUT_SLOTS - 1), &w), 1);
            CHECK_EQ_INT((int16_t)control, (int16_t)r);
        }
    }
    CHECK_EQ_INT(g.lost, 0);
}

int main(void)
{
    test_rounds_fit();
    test_overrun_drops();
    test_dropped_stays();
    test_taken_in_time();
    return TEST_REPORT_GATE("input_round_overrun");
}
