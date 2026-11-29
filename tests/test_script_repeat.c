/* The same key twice in a settled script (TNFS_INPUT_SETTLE, TNFS_INPUT_KEYS_APART) is two presses on a slow screen too: car_card_menus_steps lost its second DOWN on a loaded
 * runner, where the gallery polls every 200 ms or more and the key latch (3 pumps from a press) held the first press until the second came: one long
 * press to a screen that acts on the change. The poll here is a screen's: pump, then every scancode read, then a long frame. */
#include "platform/platform.h"
#include "test.h"

#include <stdlib.h>

enum { FRAME_MS = 200, RUN_MS = 6000, SCANCODES = 128 };

int main(void)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("TNFS_INPUT_SETTLE", "500", 1);
    setenv("TNFS_INPUT_KEYS_APART", "1", 1);
    setenv("TNFS_INPUT_SCRIPT", "300:DOWN,300:DOWN,300:DOWN", 1);

    const PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    const int down = platform_script_key("DOWN");

    int presses = 0, was = 0;
    const uint32_t start = platform_ticks_ms();
    while (platform_ticks_ms() - start < RUN_MS) {
        CHECK(platform_poll_events());
        int is = 0;
        for (int sc = 0; sc < SCANCODES; sc++)
            if (platform_key_down(sc) && sc == down) is = 1;
        presses += is && !was;
        was = is;
        platform_sleep_ms(FRAME_MS);
    }
    CHECK_EQ_INT(presses, 3);
    CHECK(!was);

    platform_shutdown();
    return TEST_REPORT();
}
