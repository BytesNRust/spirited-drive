/* On a screen that never stills (a blinking cursor, a race) a scripted click waits SCRIPT_SETTLE_CAP_MS (12 s) and goes. TNFS_INPUT_SETTLE_CAP_MS=N makes that
 * wait N ms: a walk that passes many such screens (pad_only_walk) need not sit 12 s on each. The screen here never stills: the settle time is longer than the run. */
#include "platform/platform.h"
#include "test.h"

#include <stdlib.h>

enum { CAP_MS = 500, RUN_MS = 6000 };

static void test_a_click_on_a_screen_that_never_stills_goes_after_the_cap(void)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("TNFS_INPUT_SETTLE", "100000", 1);
    setenv("TNFS_INPUT_SETTLE_CAP_MS", "500", 1);
    setenv("TNFS_INPUT_SCRIPT", "0:CLICK:10:10", 1);

    const PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    const uint32_t start = platform_ticks_ms();
    uint32_t pressed_at = 0;
    while (pressed_at == 0 && platform_ticks_ms() - start < RUN_MS) {
        CHECK(platform_poll_events());
        int x, y;
        unsigned buttons = 0;
        (void)platform_mouse(&x, &y, &buttons);
        if ((buttons | platform_mouse_take_presses()) & PLATFORM_MOUSE_LEFT) pressed_at = platform_ticks_ms() - start;
        platform_sleep_ms(5);
    }
    CHECK(pressed_at >= CAP_MS - 50);   /* not at once: the cap is waited */
    platform_shutdown();
}

int main(void)
{
    test_a_click_on_a_screen_that_never_stills_goes_after_the_cap();
    return TEST_REPORT();
}
