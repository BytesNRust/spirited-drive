/* A handheld game device (a Deck, a screen too small for the Manager's window) opens the game full screen though the player's setting is windowed, as the Manager does;
 * TNFS_HANDHELD=0 keeps a window. SDL's dummy video driver: no window is shown. */
#include "platform/platform.h"
#include "platform/sdl3/platform_sdl3_private.h"
#include "test.h"

#include <SDL3/SDL.h>
#include <stdlib.h>

static int opens_full_screen(const char *forced, int asked_full_screen)
{
    if (forced != NULL) setenv("TNFS_HANDHELD", forced, 1); else unsetenv("TNFS_HANDHELD");
    PlatformConfig config = { 640, 480, "test", 0, asked_full_screen, 0 };
    if (!platform_init(&config)) return -1;
    const int full = (SDL_GetWindowFlags(sdl3_window) & SDL_WINDOW_FULLSCREEN) != 0;
    platform_shutdown();
    return full;
}

int main(void)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    unsetenv("SteamDeck");
    unsetenv("RECOMPLAUNCHER_MODE");
    CHECK_EQ_INT(opens_full_screen("1", 0), 1);    /* a handheld: full screen, the setting being windowed */
    CHECK_EQ_INT(opens_full_screen("0", 0), 0);    /* said not to be one: a window */
    CHECK_EQ_INT(opens_full_screen("0", 1), 1);    /* the player's own full screen is kept */
    setenv("SteamDeck", "1", 1);
    CHECK_EQ_INT(opens_full_screen(NULL, 0), 1);   /* Steam says it is a Deck */
    unsetenv("SteamDeck");
    return TEST_REPORT();
}
