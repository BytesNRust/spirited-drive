/* The race's mix under the police radio (audio/give_way.h): lower while it speaks, back after, without a jump, and untouched otherwise. */
#include "game/audio/give_way.h"
#include "test.h"

#include <stdlib.h>

enum { RATE = 22050, LOUD = 20000, CHUNK = 735 };

static GiveWay g;
static int16_t mix[2 * CHUNK];
static int last, jump;

/* that many milliseconds of a constant tone; how loud it ends */
static int run(int speaking, int ms)
{
    for (int left = RATE * ms / 1000; left > 0; left -= CHUNK) {
        const int n = left < CHUNK ? left : CHUNK;
        for (int i = 0; i < 2 * n; i++) mix[i] = i & 1 ? -LOUD : LOUD;
        give_way(&g, speaking, mix, (uint32_t)n, RATE);
        for (int i = 0; i < n; i++) {
            CHECK_EQ_INT(mix[2 * i + 1], -mix[2 * i]);
            jump = abs(mix[2 * i] - last) > jump ? abs(mix[2 * i] - last) : jump;
            last = mix[2 * i];
        }
    }
    return last;
}

int main(void)
{
    last = LOUD;
    CHECK_EQ_INT(run(0, 500), LOUD);
    CHECK_EQ_INT(jump, 0);
    const int half = run(1, 25);
    CHECK(half < LOUD * 8 / 10 && half > LOUD * 5 / 10);
    CHECK(abs(run(1, 200) - LOUD * 3 / 10) <= 1);
    CHECK(abs(run(1, 2000) - LOUD * 3 / 10) <= 1);
    CHECK(run(0, 150) < LOUD * 8 / 10);
    CHECK_EQ_INT(run(0, 300), LOUD);
    CHECK(jump <= LOUD / 500);
    return TEST_REPORT();
}
