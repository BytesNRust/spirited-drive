/* SIGTERM while the game is still starting (platform_init done, no events polled yet) ends it: it is not the window's close, so the Exit
 * question is never put. The editor's Stop sends it at any moment, and a question no one answers left the game running. */
#include "platform/platform.h"
#include "test.h"

#include <signal.h>
#include <stdlib.h>

int main(void)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    CHECK(raise(SIGTERM) == 0);
    platform_close_asks(true);   /* the first screen with a question, as the front end has it */
    CHECK(!platform_poll_events());
    CHECK(!platform_close_asked());
    platform_shutdown();
    return TEST_REPORT();
}
