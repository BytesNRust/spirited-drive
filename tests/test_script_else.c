/* "ms:ELSE:KEY:secs" before a WAIT (TNFS_INPUT_SETTLE): the key is pressed only when the WAIT's line has not come `secs` seconds on, and that line is watched from the event
 * before. For a screen that takes one Enter or two (a race's first results screen): a second Enter sent anyway lands on the next screen, and a WAIT armed with it misses the line
 * the first one brought, on a machine slow enough to send the second after it (light_drive_results_game, 2026-11-30).
 * Run three times: `once` the screen answers the first press, `twice` only the second, `four` only the fourth, with three ELSEs in a row after a WAIT whose line came
 * (its hit is not theirs: each ELSE presses, and the line counts from the event before the first). */
#include "platform/platform.h"
#include "sys/port_log.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { FRAME_MS = 20, RUN_MS = 6000, SCANCODES = 128 };

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (argc != 2) return TEST_REPORT();
    const int run = strcmp(argv[1], "four") == 0, needs = run ? 4 : strcmp(argv[1], "twice") == 0 ? 2 : 1;
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("TNFS_INPUT_SETTLE", "50", 1);
    setenv("TNFS_INPUT_SCRIPT", run ? "0:WAIT:the first screen:3,100:ENTER,0:ELSE:ENTER:1,0:ELSE:ENTER:1,0:ELSE:ENTER:1,0:WAIT:the next screen:3,100:DOWN"
                                    : "100:ENTER,0:ELSE:ENTER:2,0:WAIT:the next screen:3,100:DOWN", 1);

    const PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    const int enter = platform_script_key("ENTER"), down = platform_script_key("DOWN");

    int presses = 0, was = 0, after = 0, said = 0;
    const uint32_t start = platform_ticks_ms();
    while (platform_ticks_ms() - start < RUN_MS && !after) {
        CHECK(platform_poll_events());
        if (run && presses == 0) port_log("the first screen\n");
        int is = 0;
        for (int sc = 0; sc < SCANCODES; sc++) {
            const int held = platform_key_down(sc);
            if (held && sc == enter) is = 1;
            if (held && sc == down) after = 1;
        }
        presses += is && !was;
        was = is;
        if (presses == needs && !said) port_log("the next screen\n"), said = 1;   /* at once: before the script's next step begins */
        platform_sleep_ms(FRAME_MS);
    }
    CHECK_EQ_INT(presses, needs);
    CHECK(after);   /* the WAIT saw the line and the script went on */

    platform_shutdown();
    return TEST_REPORT();
}
