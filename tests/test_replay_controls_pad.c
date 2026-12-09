/* The replay controls on a pad (game/race/replay_controls.c): the D-pad steps the cursor, A presses it, B (the menu's
 * cancel, Escape) leaves the replay like Esc does. */
#include "game/race/replay_controls.h"
#include "game/sys/input.h"
#include "test.h"

#include <string.h>

enum { KEY_A = 0x20 };

static int32_t next_key;

static void window(void *ctx, int32_t a, int32_t b, int32_t c, int32_t d) { (void)ctx, (void)a, (void)b, (void)c, (void)d; }
static int16_t buttons(void *ctx) { return (void)ctx, 0; }
static int32_t in_rect(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1)
{
    return (void)ctx, (void)x0, (void)x1, (void)y0, (void)y1, 0;
}
static int32_t key(void *ctx) { return (void)ctx, next_key; }
static void place(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }

static void frame(ReplayInput *in, int32_t k)
{
    const ReplayInputOps ops = { NULL, window, buttons, in_rect, key, place };
    next_key = k;
    replay_controls_input(in, &ops);
}

static void d_pad_steps_and_a_presses(void)
{
    ReplayInput in;
    memset(&in, 0, sizeof in);
    in.cursor = 2, in.phase = 2;
    frame(&in, KEY_RIGHT);
    CHECK_EQ_INT(in.cursor, 3);
    frame(&in, 0);
    frame(&in, KEY_LEFT);
    CHECK_EQ_INT(in.cursor, 2);
    frame(&in, 0);
    frame(&in, KEY_A);
    CHECK_EQ_INT(in.pressed, 2);
    CHECK_EQ_INT(in.button, 1);
}

static void b_leaves_like_escape(void)
{
    ReplayInput in;
    memset(&in, 0, sizeof in);
    in.cursor = 3, in.phase = 2, in.timer = 100;
    frame(&in, KEY_ESCAPE);
    CHECK_EQ_INT(in.request, 7);   /* button 1, the way out */
    memset(&in, 0, sizeof in);
    in.cursor = 3, in.phase = 2, in.timer = 5;   /* the replay has only just begun: Esc waits, so does B */
    frame(&in, KEY_ESCAPE);
    CHECK_EQ_INT(in.request, 0);
}

int main(void)
{
    d_pad_steps_and_a_presses();
    b_leaves_like_escape();
    return TEST_REPORT();
}
