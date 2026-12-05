/* A screen or movie that ends on a key leaves it down; the screen that comes next must not read that same press as its own (Escape on the
 * showcase's video closed the showcase too). input_swallow_held makes input_get_key report 0 for the key that was last read until it has been
 * seen up once; a new press of it is read again. The script holds Escape for 3 s, lets it go, and presses it again at 4 s. */
#include "game/sys/input.h"
#include "game/sys/pointer.h"
#include "game/sys/video.h"
#include "platform/platform.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void pointer_sync_from_os(void) {}
void video_shutdown(void) {}
unsigned platform_joy_shoulders(int device) { (void)device; return 0; }

enum { ESC_SCANCODE = 0x01, HELD_ENTRIES = 30, SCRIPT_HOLD_MS = 100, SECOND_PRESS_MS = 4000, WAIT_MS = 15000 };

/* input_get_key until it says `key`, within WAIT_MS */
static int read_until(int key)
{
    const uint32_t began = platform_ticks_ms();
    while (platform_ticks_ms() - began < WAIT_MS) {
        if (input_get_key() == key) return 1;
        platform_sleep_ms(1);
    }
    return 0;
}

int main(void)
{
    char script[1024] = "";
    for (int i = 0; i < HELD_ENTRIES; i++) {
        const int n = snprintf(script + strlen(script), sizeof script - strlen(script), "%d:ESC,", i * SCRIPT_HOLD_MS);
        if (n < 0 || (size_t)n >= sizeof script - strlen(script)) return 1;
    }
    snprintf(script + strlen(script), sizeof script - strlen(script), "%d:ESC", SECOND_PRESS_MS);
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("TNFS_INPUT_SCRIPT", script, 1);

    const PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));

    /* the screen that ends on Escape read it */
    CHECK(read_until(KEY_ESCAPE));
    input_swallow_held();

    /* the next screen's reads: Escape is still down (so 0 is the swallow, not a key let go), and it is not given */
    CHECK(platform_key_down(ESC_SCANCODE));
    for (int i = 0; i < 20; i++) {
        CHECK_EQ_INT(input_get_key(), 0);
        platform_sleep_ms(1);
    }

    /* it goes up once, and the press at 4 s is a new one, read again */
    const uint32_t began = platform_ticks_ms();
    while (platform_key_down(ESC_SCANCODE) && platform_ticks_ms() - began < WAIT_MS) {
        CHECK_EQ_INT(input_get_key(), 0);
        platform_sleep_ms(1);
    }
    CHECK(!platform_key_down(ESC_SCANCODE));
    CHECK_EQ_INT(input_get_key(), 0);
    CHECK(read_until(KEY_ESCAPE));

    platform_shutdown();
    return TEST_REPORT();
}
