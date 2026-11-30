/* The chat opened from the race's pause menu takes typed text, though the race has the window's text input off; the race has it off
 * again afterwards. SDL's dummy video driver: the text is pushed as the window system would send it, only while it would. */
#include "game/viewer/drive_chat.h"
#include "platform/platform.h"
#include "test.h"

#include <SDL3/SDL.h>
#include <stdlib.h>

static int opened;
static uint32_t typed[3];

/* what the window system does with a typed letter: nothing while text input is off */
static void chat_screen(void)
{
    opened++;
    if (platform_text_input_active()) {
        static const char text[] = "hi";
        SDL_Event e = { .type = SDL_EVENT_TEXT_INPUT };
        e.text.text = text;
        CHECK(SDL_PushEvent(&e));
    }
    platform_poll_events();
    for (int i = 0; i < 3; i++) typed[i] = platform_next_text();
}

int main(void)
{
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    platform_text_input(false);   /* as race_run has it */
    drive_chat(chat_screen);
    CHECK_EQ_INT(opened, 1);
    CHECK(typed[0] == 'h' && typed[1] == 'i' && typed[2] == 0);
    CHECK(!platform_text_input_active());
    platform_text_input(true);    /* left on where it was on */
    drive_chat(chat_screen);
    CHECK(platform_text_input_active());
    platform_shutdown();
    return TEST_REPORT();
}
