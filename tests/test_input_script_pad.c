/* The input script's pad: every PAD press reaches the game, however long the game takes between two reads of its events. A button let go and pressed again with no
 * event pump between is no change to SDL, and a press released before a pump was never there: window_close_asks lost the third of three PAD:DOWNs on a loaded
 * machine and never started its race.
 *   test_input_script_pad */
#include "game/platform/sdl3/input_script.h"

#include "test.h"

/* a slow frame: the script is asked several times, longer apart than a press is held, before the events are pumped once */
static void test_every_press_arrives_on_slow_frames(void)
{
    SDL_setenv_unsafe("TNFS_INPUT_SETTLE", "1", 1);
    SDL_setenv_unsafe("TNFS_INPUT_SCRIPT", "0:PAD:DOWN,0:PAD:DOWN,0:PAD:DOWN", 1);
    input_script_load();
    int downs = 0, ups = 0;
    for (int frame = 0; frame < 12; frame++) {
        for (int read = 0; read < 3; read++) {
            (void)input_script_key_down(0x1E);
            SDL_Delay(150);
        }
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            downs += event.type == SDL_EVENT_JOYSTICK_BUTTON_DOWN;
            ups += event.type == SDL_EVENT_JOYSTICK_BUTTON_UP;
        }
    }
    CHECK(downs == 3);
    CHECK(ups == 3);
}

int main(void)
{
    test_every_press_arrives_on_slow_frames();
    return TEST_REPORT();
}
