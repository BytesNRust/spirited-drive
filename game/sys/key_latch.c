#include "game/sys/key_latch.h"

static unsigned char steps_left[KEY_LATCH_KEYS], pumps_left[KEY_LATCH_KEYS];
static uint32_t take_stamp[KEY_LATCH_KEYS];   /* the time of the press */
static uint32_t clock_ms;   /* the time of the last pump */
static bool taking[KEY_LATCH_KEYS];   /* a press waits for its reader */

void key_latch_press(int key)
{
    if (key > 0 && key < KEY_LATCH_KEYS) steps_left[key] = KEY_LATCH_STEPS, pumps_left[key] = KEY_LATCH_PUMPS, take_stamp[key] = clock_ms, taking[key] = true;
}

bool key_latch_take(int key)
{
    if (key <= 0 || key >= KEY_LATCH_KEYS || !taking[key]) return false;
    taking[key] = false;
    return clock_ms - take_stamp[key] <= KEY_LATCH_TAKE_MS;
}

bool key_latch_down(int key) { return key > 0 && key < KEY_LATCH_KEYS && steps_left[key] != 0; }

void key_latch_pump(uint32_t now_ms)
{
    clock_ms = now_ms;
    for (int i = 0; i < KEY_LATCH_KEYS; i++)
        if (pumps_left[i] != 0 && --pumps_left[i] == 0) steps_left[i] = 0;
}

void key_latch_step(void)
{
    for (int i = 0; i < KEY_LATCH_KEYS; i++)
        if (steps_left[i] != 0) steps_left[i]--;
}

void key_latch_read(void)
{
    for (int i = 0; i < KEY_LATCH_KEYS; i++)
        if (pumps_left[i] != 0) pumps_left[i] = 1;
}

void key_latch_clear(void)
{
    for (int i = 0; i < KEY_LATCH_KEYS; i++) steps_left[i] = pumps_left[i] = 0, taking[i] = false;
}
