/* One tap of a key is one key to a menu, however slow its frames. A tap is latched down for three polls (key_latch.h) so that none is lost, and a menu takes a key that is
 * still down 25 ticks later as held, its frame's drawing included: on frames of 300 ms one tap of Down went two or three rows on (window_close_asks, on a loaded
 * runner, reached Controller tuning's End stop, which is at its end already, and changed nothing). A key really held still repeats. */
#include "game/sys/input.h"
#include "game/sys/pointer.h"
#include "game/sys/video.h"
#include "platform/platform.h"
#include "test.h"

#include <stdlib.h>

void pointer_sync_from_os(void) {}
void video_shutdown(void) {}

enum { FRAME_MS = 300, TAPS_END_MS = 3000, HOLD_END_MS = 6500, KEY_DOWN_ARROW = 0x5000, KEY_RIGHT_ARROW = 0x4d00 };

/* the reads that gave `key` until `end_ms`, one a slow frame */
static int reads_of(int key, uint32_t began, uint32_t end_ms)
{
    int n = 0;
    while (platform_ticks_ms() - began < end_ms) {
        if (input_get_key() == key) n++;
        platform_sleep_ms(FRAME_MS);
    }
    return n;
}

int main(void)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("TNFS_INPUT_SCRIPT", "300:DOWN,1700:DOWN,4000:RIGHT:1500", 1);   /* two taps, then a key held for a second and a half */

    const PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    const uint32_t began = platform_ticks_ms();
    CHECK_EQ_INT(reads_of(KEY_DOWN_ARROW, began, TAPS_END_MS), 2);
    CHECK(reads_of(KEY_RIGHT_ARROW, began, HOLD_END_MS) >= 3);

    platform_shutdown();
    return TEST_REPORT();
}
