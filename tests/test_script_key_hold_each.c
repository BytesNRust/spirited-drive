/* A script item ms:KEY:N holds that key down N ms, whichever step it is, and the keys without one keep the default 100 ms (esc_held_fade holds an Escape that is
 * not its script's last key, which TNFS_INPUT_KEY_HOLD_MS alone does not reach). Read as the game does: every scancode each 5 ms step, the latch's step after. */
#include "game/sys/key_latch.h"
#include "platform/platform.h"
#include "test.h"

#include <stdlib.h>

enum { RUN_MS = 4000, SCANCODES = 128, HOLD_MS = 800 };

typedef struct {
    uint32_t first, last;   /* ms from the start the key was first and last found down; first 0 when never */
} Span;

static void note(Span *span, uint32_t at)
{
    if (span->first == 0) span->first = at;
    span->last = at;
}

int main(void)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("TNFS_INPUT_SETTLE", "1", 1);
    unsetenv("TNFS_INPUT_KEY_HOLD_MS");
    setenv("TNFS_INPUT_SCRIPT", "100:ESC:800,100:F7", 1);   /* the held key first, then one with the default hold: the script's last */

    const PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    const int esc = platform_script_key("ESC");
    const int f7 = platform_script_key("F7");
    Span esc_span = { 0, 0 }, f7_span = { 0, 0 };
    const uint32_t start = platform_ticks_ms();
    while (platform_ticks_ms() - start < RUN_MS) {
        CHECK(platform_poll_events());
        const uint32_t at = platform_ticks_ms() - start + 1;   /* +1: a press found at 0 ms still counts as found */
        for (int sc = 0; sc < SCANCODES; sc++) {
            if (!platform_key_down(sc)) continue;
            if (sc == esc) note(&esc_span, at);
            if (sc == f7) note(&f7_span, at);
        }
        key_latch_step();
        if (f7_span.first > 0 && at - f7_span.last > 300) break;   /* the last key let go a while since: the script is over */
        platform_sleep_ms(5);
    }
    platform_shutdown();

    CHECK(esc_span.first > 0);
    CHECK(f7_span.first > 0);
    CHECK(esc_span.last - esc_span.first >= HOLD_MS - 100);   /* held its own N ms (a step's slack) */
    CHECK(f7_span.last - f7_span.first < HOLD_MS / 2);        /* the last key keeps the default: no TNFS_INPUT_KEY_HOLD_MS */
    CHECK(f7_span.first > esc_span.last);                     /* one after the other */
    return TEST_REPORT();
}
