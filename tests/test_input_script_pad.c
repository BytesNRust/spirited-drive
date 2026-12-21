/* The input script's pad: every PAD press reaches the game, however long the game takes between two reads of its events. A button let go and pressed again with no
 * event pump between is no change to SDL, and a press released before a pump was never there: window_close_asks lost the third of three PAD:DOWNs on a loaded
 * machine and never started its race.
 *   test_input_script_pad */
#include "game/platform/platform.h"
#include "game/platform/sdl3/input_script.h"

#include "test.h"

static int downs, ups;
static bool count_buttons(void *user, SDL_Event *event)
{
    (void)user;
    downs += event->type == SDL_EVENT_JOYSTICK_BUTTON_DOWN;
    ups += event->type == SDL_EVENT_JOYSTICK_BUTTON_UP;
    return true;
}

/* a slow frame: the script is asked several times, longer apart than a press is held, before the events are pumped once */
static void test_every_press_arrives_on_slow_frames(void)
{
    SDL_setenv_unsafe("TNFS_INPUT_SETTLE", "1", 1);
    SDL_setenv_unsafe("TNFS_INPUT_SCRIPT", "0:PAD:DOWN,0:PAD:DOWN,0:PAD:DOWN", 1);
    input_script_load();
    SDL_AddEventWatch(count_buttons, NULL);
    for (int frame = 0; frame < 30; frame++) {
        for (int read = 0; read < 3; read++) {
            (void)input_script_key_down(0x1E);
            SDL_Delay(150);
        }
        (void)platform_poll_events();
    }
    SDL_RemoveEventWatch(count_buttons, NULL);
    CHECK(downs == 3);
    CHECK(ups == 3);
}

/* what the game reads of the pad: only when it polls its events, as its virtual keys are refreshed there */
static int read_presses, read_releases;
static bool read_down;
static void game_reads_pad(void)
{
    SDL_UpdateJoysticks();
    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    SDL_Joystick *pad = ids != NULL && count > 0 ? SDL_GetJoystickFromID(ids[0]) : NULL;
    SDL_free(ids);
    if (pad == NULL) return;
    const bool down = SDL_GetJoystickButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    read_presses += down && !read_down, read_releases += !down && read_down;
    read_down = down;
}

/* a slow frame whose events are pumped by something else than the game's poll (a device count, the present): the press must still be there at the next poll */
static void test_every_press_is_read_by_a_poll(void)
{
    SDL_setenv_unsafe("TNFS_INPUT_SETTLE", "1", 1);
    SDL_setenv_unsafe("TNFS_INPUT_SCRIPT", "0:PAD:DOWN,0:PAD:DOWN,0:PAD:DOWN", 1);
    input_script_load();
    platform_joy_virtual_refresher(game_reads_pad);
    for (int frame = 0; frame < 30; frame++) {
        (void)platform_poll_events();
        for (int read = 0; read < 3; read++) {
            (void)input_script_key_down(0x1E);
            SDL_PumpEvents();
            SDL_Delay(150);
        }
        (void)input_script_key_down(0x1E);
    }
    CHECK(read_presses == 3);
    CHECK(read_releases == 3);
}

int main(void)
{
    test_every_press_arrives_on_slow_frames();
    test_every_press_is_read_by_a_poll();
    return TEST_REPORT();
}
