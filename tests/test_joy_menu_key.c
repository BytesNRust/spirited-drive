/* The menus' joystick keys (0043d4c0, joy_keys) and port's menu_pad_cancel: the first button gives Space (0x20, accept),
 * the second Enter (0xd, accept) -- a pad's A and B by default (control_map.c: the first two virtual buttons are the gear up
 * and gear down bindings, A and B) -- and with the cancel on the second gives Escape (0x1b) instead, what the keyboard's
 * Escape gives in the same menus; the first still accepts, and with no button down nothing is.
 * Port (#549): an input held 5 s is a device's phantom, not a hand: it gives no key until it is let go. The menus wait for every key up before they take a
 * click or a key, so a wheel that never lets go locked them. */
#include "game/sys/joystick.h"
#include "test.h"

#include <string.h>

static uint32_t down;   /* the buttons the fake pad has down */

static int32_t read_pad(void *ctx, int32_t device, uint32_t *buttons, int32_t axis[JOY_AXES])
{
    (void)ctx, (void)device;
    *buttons = down;
    for (int k = 0; k < JOY_AXES; k++) axis[k] = 0;
    return 1;
}

static int32_t key_with(uint32_t buttons, int cancel)
{
    JoyState j = { 0 };
    j.raw = 1, j.raw_axes = 1;   /* the buttons as read, the axes where they were */
    const JoyOps ops = { NULL, read_pad };
    down = buttons;
    (void)joy_keys(&j, 1, 0, &ops);
    return joy_menu_key(j.button_key, cancel);
}

static uint32_t clock_ms = 100000;
static int32_t steer;          /* the fake pad's x */
static char reported[64];      /* the inputs named as stuck */

static uint32_t now_ms(void) { return clock_ms; }
static void report(const char *input) { snprintf(reported + strlen(reported), sizeof reported - strlen(reported), "%s;", input); }

static int32_t read_wheel(void *ctx, int32_t device, uint32_t *buttons, int32_t axis[JOY_AXES])
{
    (void)ctx, (void)device;
    *buttons = down;
    for (int k = 0; k < JOY_AXES; k++) axis[k] = 0;
    axis[0] = steer;
    return 1;
}

/* a frame 16 ms on: the key the menus get */
static int32_t frame(JoyState *j)
{
    const JoyOps ops = { NULL, read_wheel };
    clock_ms += 16;
    (void)joy_keys(j, 1, 0, &ops);
    return j->button_key != 0 ? j->button_key : j->dir_key;
}

static int32_t after(JoyState *j, uint32_t ms)
{
    int32_t key = 0;
    for (uint32_t t = 0; t < ms; t += 16) key = frame(j);
    return key;
}

static void stuck_inputs(void)
{
    enum { SPACE = 0x20, LEFT = 0x4b00 };
    JoyState j = { 0 };
    j.raw = 1, j.raw_axes = 1, j.x_low = -10, j.x_high = 10, j.y_low = -10, j.y_high = 10;
    joy_stuck_watch(now_ms, report);
    down = 0, steer = -100;
    CHECK_EQ_INT(after(&j, 4900), LEFT);   /* a hand holding a slider's key */
    CHECK_EQ_INT(after(&j, 200), 0);       /* no hand: let go of it */
    CHECK_EQ_INT(strcmp(reported, "left;"), 0);
    down = 1;
    CHECK_EQ_INT(frame(&j), SPACE);        /* the other inputs still work beside it */
    down = 0;
    CHECK_EQ_INT(after(&j, 30000), 0);     /* it stays ignored while held */
    steer = 0;
    CHECK_EQ_INT(frame(&j), 0);
    steer = -100;
    CHECK_EQ_INT(frame(&j), LEFT);         /* let go and pressed again, it is a key again */
    clock_ms += 60000;                     /* no menu polled meanwhile (a race): that time is not time held */
    CHECK_EQ_INT(frame(&j), LEFT);
    steer = 0, down = 1;
    CHECK_EQ_INT(after(&j, 6000), 0);      /* a button held is let go of the same way */
    CHECK_EQ_INT(strcmp(reported, "left;button 1;"), 0);
    joy_stuck_watch(NULL, NULL);
    CHECK_EQ_INT(after(&j, 6000), SPACE);  /* with no clock: as the exe */
}

int main(void)
{
    stuck_inputs();
    enum { SPACE = 0x20, ENTER = 0xd, ESCAPE = 0x1b };
    CHECK_EQ_INT(key_with(0, 0), 0);
    CHECK_EQ_INT(key_with(0, 1), 0);
    CHECK_EQ_INT(key_with(1, 0), SPACE);   /* the exe's: the first button is Space */
    CHECK_EQ_INT(key_with(2, 0), ENTER);   /* and the second Enter */
    CHECK_EQ_INT(key_with(1, 1), SPACE);   /* cancel on: the first still accepts */
    CHECK_EQ_INT(key_with(2, 1), ESCAPE);  /* the second is Escape, not Enter */
    CHECK_EQ_INT(key_with(3, 1), SPACE);   /* both down: the first, as before */
    CHECK_EQ_INT(key_with(4, 1), 0);       /* a third button is no menu key, as before */
    CHECK_EQ_INT(joy_menu_key(0x4800, 1), 0x4800);   /* only the buttons' keys are touched */
    return TEST_REPORT();
}
