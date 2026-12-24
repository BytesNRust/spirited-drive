/* The pop-up headlights' travel (popup_lamps.h): up while the headlights are on, down a while after they go off. */
#include "game/race/popup_lamps.h"
#include "game/race/tick_rate.h"
#include "test.h"

#include <string.h>

#define S RACE_TICKS_A_SECOND

static int32_t run(Popup *p, int lit, int32_t from, int32_t to) /* steps every tick in [from,to], the last weight */
{
    int32_t t, w = 0;
    for (t = from; t <= to; t++)
        w = popup_step(p, lit, t);
    return w;
}

static void test_day_stays_down(void)
{
    Popup p;
    memset(&p, 0, sizeof p);
    CHECK(run(&p, 0, 0, 10 * S) == 0);
}

static void test_night_starts_up(void)
{
    Popup p;
    memset(&p, 0, sizeof p);
    CHECK(popup_step(&p, 1, 0) == 0x10000); /* a car that starts lit starts raised */
}

static void test_rises_in_half_a_second(void)
{
    Popup p;
    int32_t w;
    memset(&p, 0, sizeof p);
    run(&p, 0, 0, S);
    w = run(&p, 1, S + 1, S + S / 4);
    CHECK(w > 0x4000 && w < 0xc000);
    CHECK(run(&p, 1, S + S / 4 + 1, S + S / 2) == 0x10000);
}

static void test_lowers_five_seconds_after_dark(void)
{
    Popup p;
    int32_t dark = 2 * S, w;
    memset(&p, 0, sizeof p);
    run(&p, 1, 0, dark);
    CHECK(run(&p, 0, dark + 1, dark + 5 * S - 1) == 0x10000);
    w = run(&p, 0, dark + 5 * S, dark + 5 * S + S / 4);
    CHECK(w > 0x4000 && w < 0xc000);
    CHECK(run(&p, 0, dark + 5 * S + S / 4 + 1, dark + 5 * S + S) == 0);
}

static void test_same_tick_twice_does_not_move(void)
{
    Popup p;
    int32_t w;
    memset(&p, 0, sizeof p);
    popup_step(&p, 0, 0);
    w = popup_step(&p, 1, 1);
    CHECK(popup_step(&p, 1, 1) == w);
}

static void test_clock_going_back_starts_again(void)
{
    Popup p;
    memset(&p, 0, sizeof p);
    run(&p, 1, 0, 10 * S);
    CHECK(popup_step(&p, 0, 0) == 0); /* a new race or a replay from the start: nothing held over */
}

int main(void)
{
    test_day_stays_down();
    test_night_starts_up();
    test_rises_in_half_a_second();
    test_lowers_five_seconds_after_dark();
    test_same_tick_twice_does_not_move();
    test_clock_going_back_starts_again();
    return TEST_REPORT();
}
