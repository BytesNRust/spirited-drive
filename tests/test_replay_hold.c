/* A replay button held in Restomod: the picture follows the clock as it goes, not only when the button is let go. */
#include <string.h>

#include "race/race_replay_seek.h"
#include "test.h"

enum { HELD_TICKS = 100, END_CLOCK = 9000, START_CLOCK = 6000, PHASE_PAUSED = 2, PHASE_CATCHING = 3, PHASE_WOUND = 4 };

typedef struct {
    RaceState race;
    RaceReplayDirector dir;
    int32_t held_button, wound, jumps, shown;
} Replay;

static void quiet(void *ctx) { (void)ctx; }
static void jump(void *ctx, int32_t clock, int32_t until)
{
    (void)until;
    Replay *r = ctx;
    r->jumps++, r->shown = clock, r->race.phase = PHASE_PAUSED;
}
static void panel_input(void *ctx) { Replay *r = ctx; r->dir.button = r->held_button; }
static void scrub(void *ctx, int32_t button, int32_t held)
{
    Replay *r = ctx;
    const RaceReplayScrubOps ops = { r, quiet, quiet };
    race_replay_scrub(&r->race, &r->dir, &ops, button, held);
}
static void button(void *ctx, int32_t which, int32_t held)
{
    Replay *r = ctx;
    const RaceReplayButtonOps ops = { r, quiet, quiet, jump };
    race_replay_button(&r->race, &r->dir, &ops, which, held);
}
static int shows_wound(void *ctx) { return ((Replay *)ctx)->wound; }

static void tick(Replay *r)
{
    const RaceReplayKeysOps ops = { .ctx = r, .panel_draw = quiet, .panel_input = panel_input, .scrub = scrub,
                                    .button = button, .shows_wound = shows_wound };
    race_replay_keys(&r->race, &r->dir, &ops);
}

static void start(Replay *r, int32_t which, int32_t wound)
{
    memset(r, 0, sizeof *r);
    r->race.phase = PHASE_PAUSED, r->race.tick = START_CLOCK;
    r->dir.end_clock = END_CLOCK, r->held_button = which, r->wound = wound, r->shown = START_CLOCK;
}

static void test_the_picture_follows_a_held_button(void)
{
    static Replay r;
    const int32_t buttons[2] = { REPLAY_BACK, REPLAY_FORWARD };
    for (int b = 0; b < 2; b++) {
        start(&r, buttons[b], 1);
        for (int i = 0; i < HELD_TICKS; i++) tick(&r);
        CHECK(r.jumps >= 4);
        CHECK(b == 0 ? r.shown < START_CLOCK - 100 : r.shown > START_CLOCK + 100);
        r.held_button = 0;
        tick(&r);
        CHECK_EQ_INT(r.shown, r.race.tick);
    }
}

static void test_a_jump_still_catching_up_is_left_to_finish(void)
{
    static Replay r;
    start(&r, REPLAY_BACK, 1);
    for (int i = 0; i < 40; i++) tick(&r);
    r.race.phase = PHASE_CATCHING;
    const int32_t at = r.race.tick;
    tick(&r);
    CHECK_EQ_INT(r.race.phase, PHASE_CATCHING);
    CHECK_EQ_INT(r.race.tick, at);
}

/* the keys are read once a race tick, and a tick takes one off the pause's countdown unless the replay stands wound: a held button's own pause is left half counted by the next step */
static void test_a_wound_replay_stands_however_long_the_button_was_held(void)
{
    static Replay r;
    for (int held = 1; held <= 3 * 8; held++) {
        start(&r, REPLAY_TO_START, 1);
        for (int i = 0; i < held; i++) {
            tick(&r);
            if (r.race.phase != PHASE_WOUND && r.race.unknown_4c539c > 0) r.race.unknown_4c539c--;   /* race_frame.c */
        }
        r.held_button = 0;
        tick(&r);
        CHECK_EQ_INT(r.race.unknown_4c5398, 0);
    }
}

static void test_stock_holds_as_the_original(void)
{
    static Replay r;
    start(&r, REPLAY_BACK, 0);
    for (int i = 0; i < HELD_TICKS; i++) tick(&r);
    CHECK_EQ_INT(r.jumps, 0);
}

int main(void)
{
    test_the_picture_follows_a_held_button();
    test_a_jump_still_catching_up_is_left_to_finish();
    test_a_wound_replay_stands_however_long_the_button_was_held();
    test_stock_holds_as_the_original();
    return TEST_REPORT();
}
