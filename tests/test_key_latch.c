/* The key latch (key_latch.h): a tap that came and went between two polls still reads down for two sim steps, then lets go. */
#include "game/sys/key_latch.h"
#include "test.h"

static void test_tap_lasts_two_steps(void)
{
    key_latch_clear();
    CHECK(!key_latch_down(80));
    key_latch_press(80);
    CHECK(key_latch_down(80));   /* the step that follows the pump */
    key_latch_step();
    CHECK(key_latch_down(80));   /* and the next: the exe polls every second step */
    key_latch_step();
    CHECK(!key_latch_down(80));  /* then the state alone decides */
}

static void test_keys_are_independent(void)
{
    key_latch_clear();
    key_latch_press(79);
    CHECK(key_latch_down(79));
    CHECK(!key_latch_down(80));
    key_latch_step();
    key_latch_press(80);   /* a later tap has its own two steps */
    key_latch_step();
    CHECK(!key_latch_down(79));
    CHECK(key_latch_down(80));
}

static void test_guards_and_clear(void)
{
    key_latch_press(-1);
    key_latch_press(KEY_LATCH_KEYS);
    CHECK(!key_latch_down(-1));
    CHECK(!key_latch_down(KEY_LATCH_KEYS));
    key_latch_press(5);
    key_latch_clear();
    CHECK(!key_latch_down(5));
}

/* a screen with no sim steps: the latch lets go after three pumps, not held for good */
static void test_pumps_expire_it(void)
{
    key_latch_clear();
    key_latch_press(80);
    key_latch_pump(1);
    key_latch_pump(2);
    CHECK(key_latch_down(80));
    key_latch_pump(3);
    CHECK(!key_latch_down(80));
}

/* a reader that looks late (the HUD's frame) finds a tap the sim's steps have already spent, once; a press nobody asks about expires; keys are independent */
static void test_take_finds_a_spent_tap_once(void)
{
    key_latch_clear();
    key_latch_press(80);
    for (int i = 0; i < 4; i++) key_latch_step();
    CHECK(!key_latch_down(80));   /* the steps have spent the latch */
    CHECK(!key_latch_take(79));
    CHECK(key_latch_take(80));    /* the late reader still gets the press */
    CHECK(!key_latch_take(80));   /* once */
}

static void test_an_untaken_press_expires(void)
{
    key_latch_clear();
    key_latch_pump(1000);
    key_latch_press(80);
    key_latch_pump(1000 + KEY_LATCH_TAKE_MS);
    CHECK(key_latch_take(80) == true);   /* still there at the limit */
    key_latch_press(80);
    key_latch_pump(2000 + KEY_LATCH_TAKE_MS + 1);
    CHECK(!key_latch_take(80));          /* a menu's F7 is not the race's */
    CHECK(!key_latch_take(-1));
    CHECK(!key_latch_take(KEY_LATCH_KEYS));
    key_latch_press(80);
    key_latch_clear();
    CHECK(!key_latch_take(80));
}

/* the race loop pumps about every millisecond while idle: a press must outlast the few tens of ms between the sim's steps and the HUD's frame, however many pumps they are */
static void test_a_press_outlasts_many_pumps(void)
{
    key_latch_clear();
    key_latch_pump(10000);
    key_latch_press(80);
    for (uint32_t i = 1; i <= 15; i++) key_latch_pump(10000 + i);   /* 15 pumps, 15 ms */
    CHECK(key_latch_take(80));
}

/* a menu has read the tap: still down for the poll's other readers, up from the next pump; the late reader's take stays, and a new press latches again */
static void test_a_menus_read_spends_the_tap(void)
{
    key_latch_clear();
    key_latch_pump(20000);   /* its own clock: the take below is by time */
    key_latch_press(80);
    key_latch_read();
    CHECK(key_latch_down(80));
    key_latch_pump(20001);
    CHECK(!key_latch_down(80));
    CHECK(key_latch_take(80));
    key_latch_press(80);
    CHECK(key_latch_down(80));
}

int main(void)
{
    test_tap_lasts_two_steps();
    test_keys_are_independent();
    test_guards_and_clear();
    test_pumps_expire_it();
    test_take_finds_a_spent_tap_once();
    test_an_untaken_press_expires();
    test_a_press_outlasts_many_pumps();
    test_a_menus_read_spends_the_tap();
    return TEST_REPORT();
}
