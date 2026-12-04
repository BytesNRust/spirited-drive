/* A scripted key press is down for 100 ms and the latch it leaves lasts two sim steps (key_latch.h): the drive reads every key at each step (drive_input) and the
 * HUD reads F7 when its frame is drawn, which under ASan comes more than 100 ms and a few steps later, so the HUD found the key up and the press was lost
 * (hud_cycle_walk, one run in four). A real tap shorter than a slow frame is lost the same way: the same latch, the same two readers. The HUD's read is down or
 * tapped (platform_key_tapped): a press is found once, however late. The two readers here: the steps' (every scancode, then the latch's step, four times),
 * a long frame, the HUD's. */
#include "game/sys/key_latch.h"
#include "platform/platform.h"
#include "test.h"

#include <stdlib.h>

enum { FRAME_MS = 150, RUN_MS = 3000, SCANCODES = 128 };

/* how many frames the late reader found F7 down, and how many the early one did */
static void run(int *early, int *late, int *late_tapped)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("TNFS_INPUT_SETTLE", "1", 1);
    setenv("TNFS_INPUT_SCRIPT", "300:F7", 1);

    const PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    const int f7 = platform_script_key("F7");
    *early = *late = *late_tapped = 0;
    const uint32_t start = platform_ticks_ms();
    while (*early == 0 && platform_ticks_ms() - start < RUN_MS) {   /* steps every 5 ms until the sim's read finds the press */
        CHECK(platform_poll_events());
        for (int sc = 0; sc < SCANCODES; sc++)
            if (platform_key_down(sc) && sc == f7) (*early)++;
        key_latch_step();
        platform_sleep_ms(5);
    }
    for (int step = 0; step < 3; step++) {   /* the rest of that frame's catch-up steps */
        for (int sc = 0; sc < SCANCODES; sc++) (void)platform_key_down(sc);
        key_latch_step();
    }
    platform_sleep_ms(FRAME_MS);   /* the long frame, then the HUD's read */
    *late = platform_key_down(f7) ? 1 : 0;   /* the level alone: up by now */
    *late_tapped = platform_key_tapped(f7) ? 1 : 0;   /* the edge: the press since the HUD last looked */
    if (platform_key_tapped(f7)) *late_tapped = 2;   /* taken: not found twice */
    platform_shutdown();
}

int main(void)
{
    int early, late, tapped;
    run(&early, &late, &tapped);
    CHECK(early >= 1);
    CHECK_EQ_INT(late, 0);     /* the level is up again by the time the late reader looks: why the level alone loses the press */
    CHECK_EQ_INT(tapped, 1);   /* the press itself is found, and once */
    return TEST_REPORT();
}
