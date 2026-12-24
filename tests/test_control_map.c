/* control_map: the virtual joystick from the bindings. With the defaults a gamepad gives what platform_joy_sdl3.c's
 * pad_read gave; a wheel's pedal that rests at an end is released at rest; a source the device lacks is ignored. */
#include "game/sys/control_map.h"
#include "test.h"

#include "game/platform/platform.h"
#include "game/sys/steer_curve.h"

#include <stdlib.h>
#include <string.h>

/* port_controls.c, which the defaults come from, reaches the platform's files; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { free(data); }

/* SDL_Gamepad's numbers */
enum { SOUTH = 0, EAST = 1, WEST = 2, NORTH = 3, BACK = 4, START = 6, LEFT_STICK = 7, RIGHT_STICK = 8, LEFT_SHOULDER = 9,
       RIGHT_SHOULDER = 10, DPAD_UP = 11, DPAD_DOWN = 12, DPAD_LEFT = 13, DPAD_RIGHT = 14, PAD_BUTTON_COUNT = 26 };
enum { LEFTX = 0, LEFTY = 1, RIGHTX = 2, RIGHTY = 3, LEFT_TRIGGER = 4, RIGHT_TRIGGER = 5, PAD_AXIS_COUNT = 6 };
enum { TOP = 0xffff, MIDDLE = 0x8000 };

static RawPad pad(void)
{
    RawPad r;
    memset(&r, 0, sizeof r);
    r.gamepad = 1, r.buttons = PAD_BUTTON_COUNT, r.axes = PAD_AXIS_COUNT;
    return r;
}

static RawPad wheel(int buttons, int axes)
{
    RawPad r;
    memset(&r, 0, sizeof r);
    r.buttons = buttons, r.axes = axes;
    return r;
}

static void test_defaults_are_the_pad_as_it_was(void)
{
    const PortControls c = port_controls_defaults();
    RawPad r = pad();
    VirtualPad v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.buttons, 0);
    CHECK_EQ_INT(v.axis[0], MIDDLE);
    CHECK_EQ_INT(v.axis[1], MIDDLE);
    CHECK_EQ_INT(v.axis[2], TOP);            /* the pedals released */
    CHECK_EQ_INT(v.axis[3], TOP);
    CHECK_EQ_INT(v.keys, 0);

    r.axis[LEFTX] = -32768;                  /* the stick all the way left */
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[0], 0);
    r.axis[LEFTX] = 32767;
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[0], TOP);
    r.axis[LEFTX] = 1000;                    /* no dead zone: the raw value on the middle */
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[0], MIDDLE + 1000);

    r = pad();
    r.button[DPAD_LEFT] = 1;                 /* the d-pad pushes the stick to its end, the low end first */
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[0], 0);
    r.button[DPAD_RIGHT] = 1;
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[0], 0);
    r.button[DPAD_LEFT] = 0;
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[0], TOP);

    r = pad();
    r.axis[LEFTY] = -1234;
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[1], MIDDLE - 1234);  /* the menus' vertical: the stick's y */
    r.button[DPAD_UP] = 1;
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[1], 0);
    r.button[DPAD_UP] = 0, r.button[DPAD_DOWN] = 1;
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[1], TOP);

    r = pad();
    r.axis[RIGHT_TRIGGER] = 0x4000;          /* the triggers half way: TOP - 2 x the trigger */
    r.axis[LEFT_TRIGGER] = 0x7fff;
    v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[2], TOP - 2 * 0x4000);
    CHECK_EQ_INT(v.axis[3], TOP - 2 * 0x7fff);
}

static void test_defaults_buttons(void)
{
    const PortControls c = port_controls_defaults();
    RawPad r = pad();
    r.button[SOUTH] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 0);
    r = pad(), r.button[EAST] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 1);
    r = pad(), r.button[WEST] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 2);
    r = pad(), r.button[NORTH] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 3);
    /* the others in XInput's WinMM order after the four: shoulders, back, start, the sticks' buttons */
    r = pad(), r.button[LEFT_SHOULDER] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 4);
    r = pad(), r.button[RIGHT_SHOULDER] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 5);
    r = pad(), r.button[BACK] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 6);
    r = pad(), r.button[START] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 7);
    r = pad(), r.button[LEFT_STICK] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 8);
    r = pad(), r.button[RIGHT_STICK] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).buttons, 1u << 9);
}

static void test_a_wheel_pedal_resting_at_an_end(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1;
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_AXIS_FULL, 1, -32768, 0 };
    c.bind[ACT_BRAKE][0] = (ControlSource){ SRC_AXIS_FULL, 2, 32767, 0 };
    RawPad r = wheel(12, 4);
    r.axis[1] = -32768, r.axis[2] = 32767;
    VirtualPad v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[2], TOP);            /* released at rest, whichever end that is */
    CHECK_EQ_INT(v.axis[3], TOP);
    r.axis[1] = 32767, r.axis[2] = -32768;   /* both to the floor */
    v = control_map_apply(&c, &r);
    CHECK(v.axis[2] <= 2);
    CHECK(v.axis[3] <= 2);
    r.axis[1] = 0;                           /* half way */
    v = control_map_apply(&c, &r);
    CHECK(v.axis[2] > 0x7000 && v.axis[2] < 0x9000);
}

/* W6 (#549): a wheel's axis that has sent nothing yet reads 0 (SDL gives no value before the first report), the middle of its travel: a pedal that rests at an end then read half pushed,
 * the brake on by itself with the throttle let go and the lamps lit. A pedal on an axis the device has not reported is released; the same axis once reported is read as ever. */
static void test_a_pedal_axis_not_yet_reported_is_released(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1;
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_AXIS_FULL, 1, 32767, 0 };    /* the owner's wheel: both pedals rest at +32767 */
    c.bind[ACT_BRAKE][0] = (ControlSource){ SRC_AXIS_FULL, 2, 32767, 0 };
    RawPad r = wheel(12, 3);
    r.axis[1] = 32767, r.axis[2] = 0;   /* the throttle let go, the brake axis not reported yet: its 0 is no push */
    r.unreported[2] = 1;
    VirtualPad v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[2], TOP);
    CHECK_EQ_INT(v.axis[3], TOP);
    r.unreported[2] = 0;                /* reported, and truly half way: a half push, as before */
    v = control_map_apply(&c, &r);
    CHECK(v.axis[3] > 0x7000 && v.axis[3] < 0x9000);
    r.axis[2] = -32768;                 /* the brake to the floor */
    v = control_map_apply(&c, &r);
    CHECK(v.axis[3] <= 2);
}

/* W1 (#549): a wheel in the menus. Its hat moves (up, down, left, right); its steering and pedals give nothing there; Menu accept and Menu back are buttons (0 and 1 by default) and
 * the gear paddles (a second pair: the right one accepts, the left goes back). A pad or a keyboard is not read this way at all. */
static void test_a_wheel_in_the_menus(void)
{
    PortControls c = port_controls_defaults();
    MenuInput m;
    RawPad r = pad();
    CHECK_EQ_INT(control_map_menu(&c, &r, &m), 0);          /* a gamepad: the menus read it as before */
    r = wheel(14, 3), r.hats = 1;
    CHECK_EQ_INT(control_map_menu(&c, &r, &m), 0);          /* SDL does not call it a wheel (a stick): as before */
    r.wheel = 1;
    CHECK_EQ_INT(control_map_menu(&c, &r, &m), 1);
    CHECK(!m.accept && !m.back && m.dx == 0 && m.dy == 0);
    r.axis[0] = 32767, r.axis[1] = -32768, r.axis[2] = -32768;   /* the wheel turned full, both pedals floored: nothing moves */
    CHECK_EQ_INT(control_map_menu(&c, &r, &m), 1);
    CHECK(!m.accept && !m.back && m.dx == 0 && m.dy == 0);
    memset(r.axis, 0, sizeof r.axis);
    r.hat[0] = 8;
    (void)control_map_menu(&c, &r, &m);
    CHECK(m.dx == -1 && m.dy == 0);
    r.hat[0] = 2;
    (void)control_map_menu(&c, &r, &m);
    CHECK(m.dx == 1 && m.dy == 0);
    r.hat[0] = 1;
    (void)control_map_menu(&c, &r, &m);
    CHECK(m.dx == 0 && m.dy == -1);
    r.hat[0] = 4;
    (void)control_map_menu(&c, &r, &m);
    CHECK(m.dx == 0 && m.dy == 1);
    r.hat[0] = 0, r.button[0] = 1;                          /* with no controls.cfg: buttons 0 and 1 */
    (void)control_map_menu(&c, &r, &m);
    CHECK(m.accept && !m.back);
    r.button[0] = 0, r.button[1] = 1;
    (void)control_map_menu(&c, &r, &m);
    CHECK(!m.accept && m.back);
    /* the pad's and the wheel's races are read as before: Menu accept and Menu back (even bound) change nothing of the virtual pad */
    PortControls bound = c;
    bound.bind[ACT_MENU_ACCEPT][0] = (ControlSource){ SRC_BUTTON, 3, 0, 0 };
    bound.bind[ACT_MENU_BACK][0] = (ControlSource){ SRC_BUTTON, 4, 0, 0 };
    RawPad everything = pad();
    for (int k = 0; k < 16; k++) everything.button[k] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &everything).buttons, control_map_apply(&bound, &everything).buttons);
    CHECK_EQ_INT(control_map_apply(&c, &everything).keys, control_map_apply(&bound, &everything).keys);
    c.custom = 1;                                           /* the owner's wheel: the paddles are its gear buttons 13 (up) and 12 (down) */
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 13, 0, 0 };
    c.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_BUTTON, 12, 0, 0 };
    memset(r.button, 0, sizeof r.button), r.button[13] = 1;
    (void)control_map_menu(&c, &r, &m);
    CHECK(m.accept && !m.back);
    memset(r.button, 0, sizeof r.button), r.button[12] = 1;
    (void)control_map_menu(&c, &r, &m);
    CHECK(!m.accept && m.back);
    c.bind[ACT_MENU_ACCEPT][0] = (ControlSource){ SRC_BUTTON, 5, 0, 0 };   /* rebound in Controls Setup */
    memset(r.button, 0, sizeof r.button), r.button[5] = 1;
    (void)control_map_menu(&c, &r, &m);
    CHECK(m.accept);
    memset(r.button, 0, sizeof r.button), r.button[0] = 1;
    (void)control_map_menu(&c, &r, &m);
    CHECK(!m.accept);
}

/* Steer left and Steer right on the two halves of one axis steer in proportion, like the pedals: no dead spot or jump at the centre, the ends reached */
static void test_half_axes_steer_in_proportion(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1;
    c.bind[ACT_STEER][0] = c.bind[ACT_STEER][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    c.bind[ACT_STEER_LEFT][0] = (ControlSource){ SRC_AXIS_NEG, RIGHTX, 0, 0 };
    c.bind[ACT_STEER_RIGHT][0] = (ControlSource){ SRC_AXIS_POS, RIGHTX, 0, 0 };
    c.bind[ACT_STEER_LEFT][1] = c.bind[ACT_STEER_RIGHT][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    RawPad r = pad();
    const int at[] = { 0, 1, -1, 12000, -12000, 20000, -20000, 32767, -32768 };
    const int want[] = { MIDDLE, MIDDLE + 1, MIDDLE - 1, MIDDLE + 12000, MIDDLE - 12000, MIDDLE + 20000, MIDDLE - 20000, TOP, 0 };
    for (int i = 0; i < 9; i++) {
        r.axis[RIGHTX] = (int16_t)at[i];
        CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], want[i]);
    }
    int last = -1;
    for (int x = -32768; x <= 32767; x += 257) {   /* no jump and never backwards across the whole travel */
        r.axis[RIGHTX] = (int16_t)x;
        const int v = control_map_apply(&c, &r).axis[0];
        CHECK(v >= last);
        CHECK(last < 0 || v - last <= 258);
        last = v;
    }
    c.deadzone = 10;   /* a dead zone about the centre, the ends still reached */
    r.axis[RIGHTX] = 1000;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE);
    r.axis[RIGHTX] = 32767;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    r.axis[RIGHTX] = -32768;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], 0);
    /* a button on one side is the full lock whatever the sensitivity, an axis half on the other still in proportion */
    c.deadzone = 0, c.sensitivity = 50;
    c.bind[ACT_STEER_LEFT][1] = (ControlSource){ SRC_BUTTON, DPAD_LEFT, 0, 0 };
    r = pad();
    r.button[DPAD_LEFT] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], 0);
    r = pad();
    r.axis[RIGHTX] = 20000;
    CHECK(abs(control_map_apply(&c, &r).axis[0] - (MIDDLE + 13725)) <= 2);   /* softened: half of it plus half of its cube */
}

/* a pad with no controls.cfg steers with the stick's two halves and the d-pad, as it did with its one axis */
/* one push of a stick binds both ways: the other half of the same axis goes to the other side */
static void test_a_pushed_half_binds_the_other_side(void)
{
    PortControls c = port_controls_defaults();
    const ControlSource left_of_right_stick = { SRC_AXIS_NEG, RIGHTX, 0, 1 };   /* inverted: kept on the mirror */
    PortControls d = control_map_mirror_half(&c, ACT_STEER_LEFT, left_of_right_stick);
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_POS);       /* over the default stick's half */
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][0].index, RIGHTX);
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][0].invert, 1);
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][1].index, DPAD_RIGHT);        /* the d-pad stays */
    CHECK_EQ_INT(d.bind[ACT_STEER_LEFT][0].index, LEFTX);              /* the pushed side is the caller's to set */
    /* the other direction, and a side with a free slot but no half */
    PortControls e = c;
    e.bind[ACT_STEER_LEFT][0] = (ControlSource){ SRC_BUTTON, DPAD_LEFT, 0, 0 };
    e.bind[ACT_STEER_LEFT][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    e = control_map_mirror_half(&e, ACT_STEER_RIGHT, (ControlSource){ SRC_AXIS_POS, RIGHTX, 0, 0 });
    CHECK_EQ_INT(e.bind[ACT_STEER_LEFT][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(e.bind[ACT_STEER_LEFT][1].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(e.bind[ACT_STEER_LEFT][1].index, RIGHTX);
    /* nothing to do for a button, a whole axis, or another action; nothing to give a side with no room */
    d = control_map_mirror_half(&c, ACT_STEER_LEFT, (ControlSource){ SRC_BUTTON, 5, 0, 0 });
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][0].index, LEFTX);
    d = control_map_mirror_half(&c, ACT_STEER_LEFT, (ControlSource){ SRC_AXIS_FULL, RIGHTX, 0, 0 });
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][0].index, LEFTX);
    d = control_map_mirror_half(&c, ACT_GAS, (ControlSource){ SRC_AXIS_NEG, RIGHTX, 0, 0 });
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][0].index, LEFTX);
    PortControls full = c;
    full.bind[ACT_STEER_RIGHT][0] = (ControlSource){ SRC_BUTTON, 5, 0, 0 };
    full.bind[ACT_STEER_RIGHT][1] = (ControlSource){ SRC_BUTTON, 6, 0, 0 };
    d = control_map_mirror_half(&full, ACT_STEER_LEFT, left_of_right_stick);
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][0].index, 5);
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][1].index, 6);
}

static void test_the_default_stick_is_two_halves(void)
{
    const PortControls c = port_controls_defaults();
    CHECK_EQ_INT(c.bind[ACT_STEER][0].kind, SRC_NONE);
    CHECK_EQ_INT(c.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(c.bind[ACT_STEER_LEFT][0].index, LEFTX);
    CHECK_EQ_INT(c.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(c.bind[ACT_STEER_LEFT][1].index, DPAD_LEFT);
    CHECK_EQ_INT(c.bind[ACT_STEER_RIGHT][1].index, DPAD_RIGHT);
}

static void test_sources_the_device_lacks_are_ignored(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1;
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 14, 0, 0 };
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_AXIS_POS, 7, 0, 0 };
    c.bind[ACT_STEER][0] = (ControlSource){ SRC_AXIS_FULL, 6, 0, 0 };
    c.bind[ACT_STEER_LEFT][0] = (ControlSource){ SRC_AXIS_NEG, 6, 0, 0 };
    c.bind[ACT_STEER_RIGHT][0] = (ControlSource){ SRC_AXIS_POS, 7, 0, 0 };
    c.bind[ACT_STEER_LEFT][1] = c.bind[ACT_STEER_RIGHT][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    c.bind[ACT_PAUSE][0] = (ControlSource){ SRC_HAT, 1, 1, 0 };
    c.bind[ACT_RACE_MENU][0] = (ControlSource){ SRC_BUTTON, 14, 0, 0 };
    c.bind[ACT_NITRO][0] = (ControlSource){ SRC_BUTTON, 14, 0, 0 };
    c.bind[ACT_LOOK_BACK][0] = (ControlSource){ SRC_BUTTON, 20, 0, 0 };
    RawPad r = wheel(11, 4);                 /* a smaller device than the file names */
    memset(r.button, 1, sizeof r.button);    /* the arrays past its counts hold anything */
    memset(r.axis, 0x7f, sizeof r.axis);
    memset(r.hat, 0xff, sizeof r.hat);
    const VirtualPad v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.buttons & 1, 0);          /* button 14 does not exist */
    CHECK_EQ_INT(v.axis[0], MIDDLE);
    CHECK_EQ_INT(v.axis[2], TOP);
    CHECK_EQ_INT(v.keys, 0);
}

static void test_dead_zone_and_sensitivity_stay_in_range(void)
{
    PortControls c = port_controls_defaults();
    c.deadzone = 0, c.sensitivity = 200;
    RawPad r = pad();
    r.axis[LEFTX] = 32767;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    r.axis[LEFTX] = -32768;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], 0);
    r.axis[LEFTX] = 20000;                   /* twice the push, past the end: clipped */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    c.deadzone = 50, c.sensitivity = 50;
    r.axis[LEFTX] = 10000;                   /* inside the dead zone */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE);
    r.axis[LEFTX] = 32767;                   /* the end of the travel: full lock all the same */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    c.deadzone = 20, c.sensitivity = 100;    /* the drift of a worn stick is not a steer */
    r.axis[LEFTX] = 3000;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE);
    r.axis[LEFTX] = 32767;                   /* and the full push is still the full steer */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
}

/* below 100 % the sensitivity softens the centre and a full push is still full lock; from 100 % up it is a gain */
static void test_low_sensitivity_keeps_full_lock(void)
{
    PortControls c = port_controls_defaults();
    c.sensitivity = 50;
    RawPad r = pad();
    r.axis[LEFTX] = 32767;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    r.axis[LEFTX] = -32768;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], 0);
    r.axis[LEFTX] = 16384;                   /* half a push: half of 50 % plus half of its cube, 31.25 % */
    CHECK(abs(control_map_apply(&c, &r).axis[0] - (MIDDLE + 10240)) <= 2);
    c.deadzone = 20, c.endstop = 80;
    r.axis[LEFTX] = 32767;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    c.deadzone = 0, c.endstop = 100, c.sensitivity = 100;
    r.axis[LEFTX] = 16384;
    CHECK(abs(control_map_apply(&c, &r).axis[0] - (MIDDLE + 16384)) <= 2);
}

/* the end stop: the part of the travel that is the full steer; 100 (or none) is today's */
static void test_the_end_stop_is_the_full_steer(void)
{
    PortControls c = port_controls_defaults();
    RawPad r = pad();
    c.endstop = 50;
    r.axis[LEFTX] = 16384;                   /* half the travel */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    r.axis[LEFTX] = -16384;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], 0);
    r.axis[LEFTX] = 8192;                    /* a quarter of the travel is half the steer */
    CHECK(abs(control_map_apply(&c, &r).axis[0] - (MIDDLE + 16384)) <= 2);
    r.axis[LEFTX] = 32767;                   /* past the stop stays the full steer */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    c.deadzone = 20;                         /* the dead zone first, then the rest of the travel up to the stop */
    r.axis[LEFTX] = 6000;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE);
    r.axis[LEFTX] = 16384;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    c.deadzone = 50, c.endstop = 50;         /* a stop at the dead zone's edge: anything past it is the full steer */
    r.axis[LEFTX] = 16385;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    for (int e = 0; e <= 100; e += 100) {    /* 0 (zero-initialised) and 100 leave the travel whole */
        PortControls d = port_controls_defaults();
        d.endstop = e;
        r.axis[LEFTX] = 16384;
        const int half = control_map_apply(&d, &r).axis[0];
        CHECK(half > MIDDLE + 15000 && half < MIDDLE + 17000);
    }
}

/* W4 (#549): a wheel's rotation. The full steer is at rotation / 2 of the wheel's own turn (900 degrees when the device does not say): a wheel turned 180 degrees
 * of 900 is at the full steer on a rotation of 360. A pad's and a stick's steering do not read it. */
static RawPad real_wheel(void)
{
    RawPad r = wheel(12, 4);
    r.wheel = 1;
    return r;
}

/* port (wheel fine steering): a wheel's turn also leaves as VirtualPad.fine, its steering axis in full resolution (what the car steers by); a gamepad, a
 * stick that is not a wheel, and a wheel steered by a held button or hat leave "none", and the 16-bit axis is as before. */
static void test_a_wheel_leaves_its_fine_steering(void)
{
    PortControls c = port_controls_defaults();
    RawPad r = real_wheel();
    r.axis[0] = 100;   /* a hair to the right: inside one step of the car's 6 bit word, where the 16 bit axis reads 0 */
    VirtualPad v = control_map_apply(&c, &r);
    CHECK(v.fine > 0 && v.fine < 400);
    r.axis[0] = -32768;
    CHECK_EQ_INT(control_map_apply(&c, &r).fine, -32767);   /* the end is -32767: -32768 is "none" */
    r.axis[0] = 8000;
    const int linear = control_map_apply(&c, &r).fine;
    c.curve = CURVE_SOFT;
    const int soft = control_map_apply(&c, &r).fine;
    c.curve = CURVE_VERY_SOFT;
    const int very_soft = control_map_apply(&c, &r).fine;
    CHECK(linear > soft && soft > very_soft && very_soft > 0);   /* each curve eases the middle of the turn more */
    c.curve = CURVE_ORIGINAL;
    CHECK_EQ_INT(control_map_apply(&c, &r).fine, linear);        /* a wheel has no Original: Linear */
    c.curve = CURVE_AUTO;
    CHECK_EQ_INT(control_map_apply(&c, &r).fine, linear);
    c.custom = 1;   /* a controls.cfg: the steering from the bindings */
    r.axis[0] = 100;
    CHECK(control_map_apply(&c, &r).fine > 0);
    c.bind[ACT_STEER_LEFT][0] = (ControlSource){ SRC_BUTTON, 3, 0, 0 };
    r.button[3] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).fine, VIRTUAL_NO_FINE);   /* a held button is the full lock the keys give */
    RawPad p = pad();
    p.axis[LEFTX] = 4000;
    CHECK_EQ_INT(control_map_apply(&c, &p).fine, VIRTUAL_NO_FINE);
    RawPad stick = wheel(12, 4);   /* SDL does not call it a wheel */
    stick.axis[0] = 4000;
    c = port_controls_defaults();
    CHECK_EQ_INT(control_map_apply(&c, &stick).fine, VIRTUAL_NO_FINE);
}

static void test_the_rotation_is_the_software_end_stop_of_a_wheel(void)
{
    PortControls c = port_controls_defaults();   /* no controls.cfg: the wheel's axes pass through */
    c.curve = CURVE_ORIGINAL, c.wheel_rotation = 360;
    CHECK_EQ_INT(control_map_wheel_rotation(&c), 360);
    RawPad r = real_wheel();
    const int at = 32767 * 360 / 900;            /* rotation / 2 of the 900 degrees' half */
    CHECK_EQ_INT(control_map_wheel_stop(&c, &r), at);
    r.axis[0] = (int16_t)at;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    r.axis[0] = (int16_t)(at / 2);
    CHECK(abs(control_map_apply(&c, &r).axis[0] - (MIDDLE + 16383)) <= 2);
    r.axis[0] = (int16_t)-at;
    CHECK(control_map_apply(&c, &r).axis[0] <= 1);
    r.axis[0] = 32767;                            /* past the stop: no more than the full steer */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    c.wheel_rotation = 900;                       /* the wheel's whole turn: as it came */
    r.axis[0] = 5000;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + 5000);
    CHECK_EQ_INT(control_map_wheel_stop(&c, &r), 32767);
    PortControls z;                               /* zero-initialised: 360 */
    memset(&z, 0, sizeof z);
    CHECK_EQ_INT(control_map_wheel_rotation(&z), 360);
}

static void test_the_rotation_reaches_a_wheel_with_bindings_too(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1, c.curve = CURVE_ORIGINAL, c.wheel_rotation = 450;   /* 450 of 900: the half */
    c.bind[ACT_STEER_LEFT][0] = (ControlSource){ SRC_AXIS_NEG, 0, 0, 0 };
    c.bind[ACT_STEER_RIGHT][0] = (ControlSource){ SRC_AXIS_POS, 0, 0, 0 };
    c.bind[ACT_STEER_LEFT][1] = c.bind[ACT_STEER_RIGHT][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    RawPad r = real_wheel();
    r.axis[0] = 16383;
    CHECK(control_map_apply(&c, &r).axis[0] >= TOP - 2);
    r.axis[0] = -16384;
    CHECK(control_map_apply(&c, &r).axis[0] <= 2);
    r.axis[0] = 8000;
    const int quarter = control_map_apply(&c, &r).axis[0];
    CHECK(quarter > MIDDLE + 15000 && quarter < MIDDLE + 17000);
}

static void test_a_wheels_own_turn_is_used_as_it_reports(void)
{
    PortControls c = port_controls_defaults();
    c.curve = CURVE_ORIGINAL, c.wheel_rotation = 360;
    RawPad r = real_wheel();
    r.wheel_turn = 360;                           /* SDL set the wheel's own range to the rotation: the axis is already the rotation */
    CHECK_EQ_INT(control_map_wheel_stop(&c, &r), 32767);
    r.axis[0] = 5000;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + 5000);
    r.wheel_turn = 1080;                          /* a wheel that says it turns 1080: a third of the turn is the stop */
    CHECK_EQ_INT(control_map_wheel_stop(&c, &r), 32767 * 360 / 1080);
}

/* #549: at 360 degrees (the default) and above, a pad's and a plain stick's steering is as without the row */
static void test_a_pad_and_a_stick_at_the_default_rotation_steer_as_before(void)
{
    PortControls a = port_controls_defaults(), b = port_controls_defaults();
    a.wheel_rotation = 360, b.wheel_rotation = 900;
    for (int curve = 0; curve < CURVE_COUNT; curve++) {
        a.curve = b.curve = curve;
        for (int x = -32768; x <= 32767; x += 997) {
            RawPad g = pad();
            g.axis[LEFTX] = (int16_t)x;
            g.button[DPAD_LEFT] = x < -30000;
            CHECK_EQ_INT(control_map_apply(&a, &g).axis[0], control_map_apply(&b, &g).axis[0]);
            CHECK_EQ_INT(control_map_apply(&a, &g).buttons, control_map_apply(&b, &g).buttons);
            RawPad s = wheel(12, 4);              /* a stick that SDL does not call a wheel */
            s.axis[0] = (int16_t)x;
            CHECK_EQ_INT(control_map_apply(&a, &s).axis[0], control_map_apply(&b, &s).axis[0]);
        }
    }
    const RawPad g = pad();
    CHECK_EQ_INT(control_map_wheel_stop(&a, &g), 32767);
}

/* #549: turned below 360, the row acts on a stick too: the full steer comes at that share of its travel */
static void test_the_rotation_below_360_reaches_a_stick_too(void)
{
    PortControls c = port_controls_defaults();
    c.curve = CURVE_ORIGINAL, c.wheel_rotation = 180;
    RawPad s = wheel(12, 4);
    CHECK_EQ_INT(control_map_wheel_stop(&c, &s), 32767 / 2);
    s.axis[0] = 16383;
    CHECK(control_map_apply(&c, &s).axis[0] >= TOP - 2);
    RawPad g = pad();
    CHECK_EQ_INT(control_map_wheel_stop(&c, &g), 32767 / 2);
}

/* #549: the player's Device type says what the device is; Auto keeps what SDL says */
static void test_the_device_type_overrides_sdls(void)
{
    PortControls c = port_controls_defaults();
    CHECK_EQ_INT(c.device_type, DEVICE_AUTO);
    CHECK_EQ_INT(control_map_is_wheel(&c, 1), 1);
    CHECK_EQ_INT(control_map_is_wheel(&c, 0), 0);
    c.device_type = DEVICE_WHEEL;
    CHECK_EQ_INT(control_map_is_wheel(&c, 0), 1);
    c.device_type = DEVICE_GAMEPAD;
    CHECK_EQ_INT(control_map_is_wheel(&c, 1), 0);
}

/* SDL's own wheels: the Logitech ones its hidapi driver covers */
static void test_which_wheels_sdl_sets_the_range_of(void)
{
    CHECK(control_map_wheel_sets_range(0x046d, 0xc298));   /* Driving Force Pro */
    CHECK(control_map_wheel_sets_range(0x046d, 0xc29a));   /* Driving Force GT */
    CHECK(control_map_wheel_sets_range(0x046d, 0xc299));   /* G25 */
    CHECK(control_map_wheel_sets_range(0x046d, 0xc29b));   /* G27 */
    CHECK(control_map_wheel_sets_range(0x046d, 0xc24f));   /* G29 */
    CHECK(!control_map_wheel_sets_range(0x046d, 0xc294));  /* the old wheel: no range setting */
    CHECK(!control_map_wheel_sets_range(0x0eb7, 0x0e03));  /* another make */
}

static void test_the_end_stop_reaches_a_wheel_without_a_file(void)
{
    PortControls c = port_controls_defaults();   /* custom 0 */
    c.endstop = 50, c.curve = CURVE_ORIGINAL;
    RawPad r = wheel(12, 4);
    r.axis[0] = 16384;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], TOP);
    r.axis[0] = -8192;
    CHECK(abs(control_map_apply(&c, &r).axis[0] - (MIDDLE - 16384)) <= 2);
    r.axis[1] = 7;                           /* the other axes pass as they came */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[1], MIDDLE + 7);
    c.endstop = 100;
    r.axis[0] = -500;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE - 500);
}

/* the steering curve (steer_curve.h): Linear, Soft and Very soft put the stick onto the car's own steps; Original is the stick as it was; Auto is Linear for a wheel and Original for a gamepad */
static void test_the_named_curves_steer_through_their_linearity(void)
{
    static const struct { int curve, linearity; } NAMED[] = { { CURVE_LINEAR, 100 }, { CURVE_SOFT, 180 }, { CURVE_VERY_SOFT, 250 } };
    for (int k = 0; k < 3; k++) {
        PortControls c = port_controls_defaults();
        c.curve = NAMED[k].curve;
        RawPad r = pad();
        for (int x = -32768; x <= 32767; x += 1013) {
            r.axis[LEFTX] = (int16_t)x;
            CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + steer_curve(x, NAMED[k].linearity));
        }
        c.deadzone = 20, c.endstop = 80;     /* the dead zone and the end stop come first, as they do for Original */
        r.axis[LEFTX] = 3000;
        CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE);
        r.axis[LEFTX] = -32768;
        CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + steer_curve(-32768, NAMED[k].linearity));
    }
}

static void test_auto_is_linear_for_a_wheel_and_original_for_a_pad(void)
{
    PortControls c = port_controls_defaults();
    c.wheel_rotation = WHEEL_ROTATION_MAX;   /* the curve is what is looked at here: the wheel's whole turn */
    CHECK_EQ_INT(c.curve, CURVE_AUTO);
    RawPad p = pad();
    p.axis[LEFTX] = 16384;
    const int pad_plain = control_map_apply(&c, &p).axis[0];
    CHECK(pad_plain > MIDDLE + 15000 && pad_plain < MIDDLE + 17000);
    p.wheel = 1;                             /* a wheel SDL also maps as a gamepad is still a wheel */
    CHECK_EQ_INT(control_map_apply(&c, &p).axis[0], MIDDLE + steer_curve(16384, 100));
    RawPad w = wheel(12, 4);
    w.axis[0] = 16384;
    CHECK_EQ_INT(control_map_apply(&c, &w).axis[0], MIDDLE + steer_curve(16384, 100));   /* a wheel without a file */
    c.custom = 1;                            /* and with one: the axis its Steer action is bound to */
    c.bind[ACT_STEER][0] = (ControlSource){ SRC_AXIS_FULL, 0, 0, 0 };
    CHECK_EQ_INT(control_map_apply(&c, &w).axis[0], MIDDLE + steer_curve(16384, 100));
}

static void test_a_chosen_curve_is_kept_on_either_device(void)
{
    PortControls c = port_controls_defaults();
    RawPad p = pad(), w = wheel(12, 4);
    p.axis[LEFTX] = 16384, w.axis[0] = 16384;
    c.curve = CURVE_SOFT;
    CHECK_EQ_INT(control_map_apply(&c, &p).axis[0], MIDDLE + steer_curve(16384, 180));
    c.curve = CURVE_ORIGINAL;
    CHECK_EQ_INT(control_map_apply(&c, &w).axis[0], MIDDLE + 16384);
}

/* port (speed sensitivity): the stick counts for less the faster the car goes, by speedsteer % at the reference speed (60 m/s) and more, on any device and curve */
static void test_speed_sensitivity_eases_any_device_and_curve(void)
{
    enum { REFERENCE = 60 << 16 };
    PortControls c = port_controls_defaults();
    c.curve = CURVE_LINEAR, c.speedsteer = 50;
    RawPad r = pad();
    r.axis[LEFTX] = 20000;
    control_map_set_speed(0);
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + steer_curve(20000, 100));
    control_map_set_speed(REFERENCE);
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + steer_curve(10000, 100));   /* half the stick at the reference speed */
    control_map_set_speed(REFERENCE * 3);
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + steer_curve(10000, 100));   /* faster is no less */
    control_map_set_speed(-REFERENCE);
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + steer_curve(10000, 100));   /* reversing counts by its size */
    control_map_set_speed(REFERENCE / 2);
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + steer_curve(15000, 100));   /* half way there, a quarter off */
    c.speedsteer = 100;                      /* all of it: no steering at the reference speed */
    control_map_set_speed(REFERENCE);
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE);
    c.speedsteer = 50, c.curve = CURVE_ORIGINAL;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE + 10000);
    RawPad w = wheel(12, 4);
    w.axis[0] = 20000;
    CHECK_EQ_INT(control_map_apply(&c, &w).axis[0], MIDDLE + 10000);                     /* a wheel without a file */
    control_map_set_speed(0);
    CHECK_EQ_INT(control_map_apply(&c, &w).axis[0], MIDDLE + 20000);
}

/* port (pad-only play, slice 1): by default Start is the race menu's virtual key and Back / Select the pause's, and nothing else presses them */
static void test_race_menu_and_pause_defaults(void)
{
    const PortControls c = port_controls_defaults();
    RawPad r = pad();
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 0);
    r.button[6] = 1;   /* Start */
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 1u << ACT_RACE_MENU);
    r.button[6] = 0, r.button[4] = 1;   /* Back */
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 1u << ACT_PAUSE);
    CHECK(strcmp(control_map_action_name(ACT_RACE_MENU), "Race menu") == 0);
}

/* pad-only play, slice 3: every in-race hotkey is an action with no default button; once bound, its source down is its virtual key alone */
static void test_hotkeys_have_no_default_button(void)
{
    static const char *const NAME[] = { "Rear-view mirror", "Police radar", "View distance", "Sound on and off", "Rival markers",
                                        "HUD", "Top row", "Replay", "3D stats", "Dash map", "Next car view", "Previous car view", "Rev counter" };
    const PortControls c = port_controls_defaults();
    RawPad r = pad();
    for (int b = 0; b < 16; b++) r.button[b] = 1;
    for (int a = ACT_MIRROR; a < ACT_MENU_ACCEPT; a++) {
        CHECK_EQ_INT(c.bind[a][0].kind, SRC_NONE);
        CHECK_EQ_INT(c.bind[a][1].kind, SRC_NONE);
        CHECK_EQ_INT(control_map_apply(&c, &r).keys & (1u << a), 0);   /* every button down: still none of them */
        CHECK(strcmp(control_map_action_name((PortAction)a), NAME[a - ACT_MIRROR]) == 0);
    }
    for (int a = ACT_MIRROR; a < ACT_MENU_ACCEPT; a++) {
        const PortControls bound = control_map_assign(&c, (PortAction)a, 0, (ControlSource){ SRC_BUTTON, 7, 0, 0 });
        RawPad one = pad();
        one.button[7] = 1;
        CHECK_EQ_INT(control_map_apply(&bound, &one).keys, 1u << a);
    }
}

static void test_virtual_keys(void)
{
    PortControls c = port_controls_defaults();
    c.bind[ACT_PAUSE][0] = (ControlSource){ SRC_BUTTON, 6, 0, 0 };
    c.bind[ACT_RACE_MENU][0] = (ControlSource){ SRC_NONE, 0, 0, 0 };   /* Start is the pause here */
    c.bind[ACT_HORN][0] = (ControlSource){ SRC_HAT, 0, 1, 0 };
    c.bind[ACT_NITRO][0] = (ControlSource){ SRC_AXIS_POS, 3, 0, 0 };
    RawPad r = pad();
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 0);
    r.button[6] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 1u << ACT_PAUSE);
    r.hat[0] = 1, r.hats = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 1u << ACT_PAUSE | 1u << ACT_HORN);
    r.axis[3] = 30000;                       /* an axis past half its travel is a press */
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 1u << ACT_PAUSE | 1u << ACT_HORN | 1u << ACT_NITRO);
}

/* Nitro is a virtual key of the pad's right shoulder by default: the four face buttons are taken. */
static void test_nitro_is_a_virtual_key(void)
{
    const PortControls c = port_controls_defaults();
    RawPad r = pad();
    CHECK_EQ_INT(control_map_apply(&c, &r).keys & (1u << ACT_NITRO), 0);
    r.button[RIGHT_SHOULDER] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 1u << ACT_NITRO);
    CHECK(strcmp(control_map_action_name(ACT_NITRO), "Nitro") == 0);
}

/* Look back is a virtual key of the pad's left shoulder by default (the 360 camera's, race_follow.h), away from the others' */
static void test_look_back_is_a_virtual_key(void)
{
    const PortControls c = port_controls_defaults();
    RawPad r = pad();
    CHECK_EQ_INT(control_map_apply(&c, &r).keys & (1u << ACT_LOOK_BACK), 0);
    r.button[LEFT_SHOULDER] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 1u << ACT_LOOK_BACK);
    CHECK(strcmp(control_map_action_name(ACT_LOOK_BACK), "Look back") == 0);
    const PortControls moved = control_map_assign(&c, ACT_LOOK_BACK, 0, (ControlSource){ SRC_BUTTON, NORTH, 0, 0 });
    CHECK_EQ_INT(moved.bind[ACT_HANDBRAKE][0].kind, SRC_NONE);   /* a button belongs to one action: the handbrake gave it up */
    CHECK_EQ_INT(moved.bind[ACT_LOOK_BACK][0].index, NORTH);
}

static void test_a_wheel_without_a_file_passes_through(void)
{
    PortControls c = port_controls_defaults();   /* custom 0 */
    c.curve = CURVE_ORIGINAL;                /* the axes as they came (Auto steers a wheel through the Modern curve) */
    RawPad r = wheel(12, 4);
    r.button[0] = 1, r.button[5] = 1, r.button[11] = 1;
    r.axis[0] = -500, r.axis[1] = 7, r.axis[2] = 32767, r.axis[3] = -32768;
    const VirtualPad v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.buttons, 1u << 0 | 1u << 5 | 1u << 11);
    CHECK_EQ_INT(v.axis[0], MIDDLE - 500);
    CHECK_EQ_INT(v.axis[1], MIDDLE + 7);
    CHECK_EQ_INT(v.axis[2], TOP);
    CHECK_EQ_INT(v.axis[3], 0);
    r = wheel(3, 2);                         /* fewer axes than four: the middle */
    const VirtualPad w = control_map_apply(&c, &r);
    CHECK_EQ_INT(w.axis[2], MIDDLE);
    CHECK_EQ_INT(w.axis[3], MIDDLE);
}

static void test_a_wheel_with_a_file_keeps_its_other_buttons(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1;
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 8, 0, 0 };
    RawPad r = wheel(12, 4);
    r.button[8] = 1, r.button[9] = 1;
    const VirtualPad v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.buttons & 1, 1);          /* button 8 is gear up now */
    CHECK_EQ_INT(v.buttons & (1u << 9), 1u << 9);   /* the others as they were, for the controls screen */
}

static void test_invert_two_sources_and_thresholds(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1, c.curve = CURVE_ORIGINAL;
    c.bind[ACT_STEER][0] = (ControlSource){ SRC_AXIS_FULL, 0, 0, 1 };      /* inverted */
    c.bind[ACT_STEER][1] = (ControlSource){ SRC_AXIS_FULL, 2, 0, 0 };      /* a second stick */
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_AXIS_POS, 5, 0, 0 };
    c.bind[ACT_GAS][1] = (ControlSource){ SRC_BUTTON, 0, 0, 0 };
    c.bind[ACT_PAUSE][0] = (ControlSource){ SRC_AXIS_POS, 3, 0, 0 };
    RawPad r = wheel(12, 6);
    r.axis[0] = 5000;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE - 5000);        /* the other way */
    r.axis[2] = -9000;                                                     /* the larger push wins */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[0], MIDDLE - 9000);
    r.axis[5] = 0x2000, r.button[0] = 1;                                   /* the button's all, over the trigger's */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[2], TOP - 2 * 0x7fff);
    r.axis[3] = 100;                                                       /* a hair of an axis is not a press */
    CHECK_EQ_INT(control_map_apply(&c, &r).keys, 0);
    c.bind[ACT_BRAKE][0] = (ControlSource){ SRC_AXIS_POS, 4, 0, 1 };       /* a pedal that reads backwards */
    r.axis[4] = -20000;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[3], TOP - 2 * 20000);
}

static void test_a_wheel_with_a_file_keeps_the_second_axis(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1;
    RawPad r = wheel(12, 4);
    r.axis[1] = 7;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[1], MIDDLE + 7);
}

/* A wheel's second axis is often a pedal that rests at an end: the menus read it as up or down held all the time, which starves their clicks and Enter (#549).
 * A wheel's menu vertical is its hat instead; a two-axis one keeps the axis, which is the race's pedals. */
static void test_a_wheels_menu_vertical_is_its_hat(void)
{
    PortControls c = port_controls_defaults();
    for (int custom = 0; custom < 2; custom++) {
        c.custom = custom;
        RawPad r = wheel(12, 4);
        r.wheel = 1, r.hats = 1;
        r.axis[1] = -32768;                              /* the pedal at rest */
        CHECK_EQ_INT(control_map_apply(&c, &r).axis[1], MIDDLE);
        r.hat[0] = 1;                                    /* up */
        CHECK_EQ_INT(control_map_apply(&c, &r).axis[1], 0);
        r.hat[0] = 4;                                    /* down */
        CHECK_EQ_INT(control_map_apply(&c, &r).axis[1], TOP);
        r.hats = 0;
        CHECK_EQ_INT(control_map_apply(&c, &r).axis[1], MIDDLE);
        r.axes = 2;
        r.axis[1] = 7;
        CHECK_EQ_INT(control_map_apply(&c, &r).axis[1], MIDDLE + 7);
    }
}

/* the same for a stick SDL does not call a wheel whose second axis is bound to a pedal */
static void test_a_pedal_axis_is_not_the_menus_vertical(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1;
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_AXIS_FULL, 1, -32768, 0 };
    RawPad r = wheel(12, 4);
    r.axis[1] = -32768;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[1], MIDDLE);
}

static void test_detect_a_wheel_pedal_resting_at_an_end(void)
{
    RawPad rest = wheel(12, 4), now = wheel(12, 4);
    rest.axis[2] = -32768, now.axis[2] = 32767;                       /* pressed to the floor */
    ControlSource s = control_map_detect(&rest, &now, false);
    CHECK_EQ_INT(s.kind, SRC_AXIS_FULL);
    CHECK_EQ_INT(s.index, 2);
    CHECK_EQ_INT(s.rest, -32768);
    rest.axis[2] = 32767, now.axis[2] = -32768;                       /* one that rests at the top */
    s = control_map_detect(&rest, &now, false);
    CHECK_EQ_INT(s.kind, SRC_AXIS_FULL);
    CHECK_EQ_INT(s.rest, 32767);
    rest.axis[2] = -32768, now.axis[2] = -32768 + 20000;              /* not half way yet */
    CHECK_EQ_INT(control_map_detect(&rest, &now, false).kind, SRC_NONE);
}

static void test_detect_a_gamepad_trigger_and_steering(void)
{
    RawPad rest = pad(), now = pad();
    now.axis[RIGHT_TRIGGER] = 30000;
    ControlSource s = control_map_detect(&rest, &now, false);
    CHECK_EQ_INT(s.kind, SRC_AXIS_POS);
    CHECK_EQ_INT(s.index, RIGHT_TRIGGER);
    now = pad(), now.axis[LEFTX] = -30000;                            /* a stick that rests in the middle */
    s = control_map_detect(&rest, &now, false);
    CHECK_EQ_INT(s.kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(s.index, LEFTX);
    s = control_map_detect(&rest, &now, true);                        /* asked for an axis to steer with */
    CHECK_EQ_INT(s.kind, SRC_AXIS_FULL);
    CHECK_EQ_INT(s.index, LEFTX);
}

static void test_detect_ignores_drift_and_needs_a_press(void)
{
    RawPad rest = pad(), now = pad();
    now.axis[LEFTX] = 3000, now.axis[RIGHTY] = -2500;                 /* a worn stick's drift */
    CHECK_EQ_INT(control_map_detect(&rest, &now, false).kind, SRC_NONE);
    now = pad(), now.button[NORTH] = 1;
    ControlSource s = control_map_detect(&rest, &now, false);
    CHECK_EQ_INT(s.kind, SRC_BUTTON);
    CHECK_EQ_INT(s.index, NORTH);
    CHECK_EQ_INT(control_map_detect(&rest, &now, true).kind, SRC_NONE);   /* a button cannot steer */
    rest.button[NORTH] = 1;                                           /* held when the capture began */
    CHECK_EQ_INT(control_map_detect(&rest, &now, false).kind, SRC_NONE);
}

static void test_detect_a_hat_and_the_most_moved_axis(void)
{
    RawPad rest = wheel(12, 4), now = wheel(12, 4);
    rest.hats = now.hats = 1;
    now.hat[0] = 8;
    ControlSource s = control_map_detect(&rest, &now, false);
    CHECK_EQ_INT(s.kind, SRC_HAT);
    CHECK_EQ_INT(s.index, 0);
    CHECK_EQ_INT(s.rest, 8);
    CHECK_EQ_INT(control_map_detect(&rest, &now, true).kind, SRC_NONE);
    rest.hat[0] = 8;                                                  /* held when the capture began */
    CHECK_EQ_INT(control_map_detect(&rest, &now, false).kind, SRC_NONE);
    now.hat[0] = 8 | 1;                                               /* up pressed too: that one */
    s = control_map_detect(&rest, &now, false);
    CHECK_EQ_INT(s.rest, 1);
    now = wheel(12, 4);
    now.axis[0] = 20000, now.axis[3] = 32000;                         /* two moved: the larger travel */
    s = control_map_detect(&rest, &now, false);
    CHECK_EQ_INT(s.index, 3);
}

static void test_swap_gives_the_taker_what_the_action_gave_up(void)
{
    PortControls c = port_controls_defaults();
    c.bind[ACT_STEER][0] = (ControlSource){ SRC_AXIS_FULL, LEFTX, 0, 0 };   /* a controls.cfg of before: its whole axis */
    const ControlSource south = c.bind[ACT_GEAR_UP][0], east = c.bind[ACT_GEAR_DOWN][0];
    /* gear down takes A (gear up's) and gives up B: gear up gets B, so neither is left bare */
    PortControls base = c;
    base.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    PortControls d = control_map_swap(&base, ACT_GEAR_DOWN, 0, south, east);
    CHECK_EQ_INT(d.bind[ACT_GEAR_DOWN][0].index, SOUTH);
    CHECK_EQ_INT(d.bind[ACT_GEAR_UP][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(d.bind[ACT_GEAR_UP][0].index, EAST);
    /* nothing given up: the one that had it loses it, as assign does */
    d = control_map_swap(&base, ACT_GEAR_DOWN, 0, south, (ControlSource){ SRC_NONE, 0, 0, 0 });
    CHECK_EQ_INT(d.bind[ACT_GEAR_UP][0].kind, SRC_NONE);
    /* a button is no use to the steering axis: Steering takes gear up's button and gear up is left bare */
    PortControls s = c;
    s.bind[ACT_STEER][0] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    d = control_map_swap(&s, ACT_STEER, 0, south, c.bind[ACT_STEER][0]);   /* gives up its axis: gear up may take it */
    CHECK_EQ_INT(d.bind[ACT_GEAR_UP][0].kind, SRC_AXIS_FULL);
    d = control_map_swap(&c, ACT_GEAR_DOWN, 0, c.bind[ACT_STEER][0], south);   /* the axis taken from Steering */
    CHECK_EQ_INT(d.bind[ACT_STEER][0].kind, SRC_NONE);                         /* a button does not steer */
}

static void test_assign_takes_the_source_from_the_other_action(void)
{
    PortControls c = port_controls_defaults();
    const ControlSource a = { SRC_BUTTON, SOUTH, 0, 0 };              /* gear up's today */
    PortControls d = control_map_assign(&c, ACT_HORN, 0, a);
    CHECK_EQ_INT(d.bind[ACT_HORN][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(d.bind[ACT_HORN][0].index, SOUTH);
    CHECK_EQ_INT(d.bind[ACT_GEAR_UP][0].kind, SRC_NONE);              /* gone from where it was */
    CHECK_EQ_INT(d.bind[ACT_GEAR_DOWN][0].index, EAST);               /* the others untouched */
    CHECK_EQ_INT(c.bind[ACT_GEAR_UP][0].kind, SRC_BUTTON);            /* and the input is not changed */
}

/* Menu accept and Menu back are a wheel's menus only: they share their buttons with the race, never with each other */
static void test_a_menu_button_may_be_a_race_button_too(void)
{
    PortControls c = port_controls_defaults();
    const ControlSource a = { SRC_BUTTON, SOUTH, 0, 0 };              /* gear up's today */
    PortControls d = control_map_assign(&c, ACT_MENU_ACCEPT, 0, a);
    CHECK_EQ_INT(d.bind[ACT_GEAR_UP][0].index, SOUTH);
    CHECK_EQ_INT(d.bind[ACT_MENU_ACCEPT][0].index, SOUTH);
    d = control_map_assign(&d, ACT_HORN, 0, a);                       /* a race action takes it from the race only */
    CHECK_EQ_INT(d.bind[ACT_GEAR_UP][0].kind, SRC_NONE);
    CHECK_EQ_INT(d.bind[ACT_MENU_ACCEPT][0].index, SOUTH);
    d = control_map_assign(&d, ACT_MENU_BACK, 0, a);                  /* the two menu actions never share one */
    CHECK_EQ_INT(d.bind[ACT_MENU_ACCEPT][0].kind, SRC_NONE);
    CHECK_EQ_INT(d.bind[ACT_HORN][0].index, SOUTH);
    /* and no swap across the two: gear up is not given what Menu accept gave up */
    const ControlSource b = { SRC_BUTTON, 9, 0, 0 };
    d = control_map_swap(&c, ACT_MENU_ACCEPT, 0, a, b);
    CHECK_EQ_INT(d.bind[ACT_GEAR_UP][0].index, SOUTH);
}

/* a button given to one menu action means only that in the menus, whatever the other one's default or gear paddle says */
static void test_a_menu_button_of_its_own_wins_over_the_other_default(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1;
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 13, 0, 0 };
    c.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_BUTTON, 12, 0, 0 };
    RawPad r = wheel(14, 3);
    r.wheel = 1;
    MenuInput m;
    const int taken[4] = { 1, 12, 0, 13 };
    for (int k = 0; k < 4; k++) {
        const int accepts = k < 2;
        PortControls d = control_map_assign(&c, accepts ? ACT_MENU_ACCEPT : ACT_MENU_BACK, 0, (ControlSource){ SRC_BUTTON, taken[k], 0, 0 });
        memset(r.button, 0, sizeof r.button), r.button[taken[k]] = 1;
        CHECK_EQ_INT(control_map_menu(&d, &r, &m), 1);
        CHECK_EQ_INT(m.accept, accepts);
        CHECK_EQ_INT(m.back, !accepts);
    }
}

static void test_assign_slots_compact_and_keep_two(void)
{
    PortControls c = port_controls_defaults();
    c.bind[ACT_STEER_LEFT][1] = (ControlSource){ SRC_HAT, 0, 8, 0 };  /* the d-pad's button and a hat */
    PortControls d = control_map_assign(&c, ACT_PAUSE, 0, c.bind[ACT_STEER_LEFT][0]);   /* the button leaves */
    CHECK_EQ_INT(d.bind[ACT_STEER_LEFT][0].kind, SRC_HAT);            /* the hat moved up to slot 0 */
    CHECK_EQ_INT(d.bind[ACT_STEER_LEFT][1].kind, SRC_NONE);
    d = control_map_assign(&d, ACT_STEER_LEFT, 1, (ControlSource){ SRC_BUTTON, 5, 0, 0 });
    CHECK_EQ_INT(d.bind[ACT_STEER_LEFT][0].kind, SRC_HAT);
    CHECK_EQ_INT(d.bind[ACT_STEER_LEFT][1].index, 5);
    d = control_map_assign(&d, ACT_STEER_LEFT, 0, (ControlSource){ SRC_BUTTON, 5, 0, 0 });   /* the same one again */
    CHECK_EQ_INT(d.bind[ACT_STEER_LEFT][0].index, 5);                 /* in slot 0; the copy in slot 1 is gone */
    CHECK_EQ_INT(d.bind[ACT_STEER_LEFT][1].kind, SRC_NONE);
    d = control_map_assign(&d, ACT_GAS, 0, (ControlSource){ SRC_AXIS_POS, 5, 0, 0 });   /* the one it already has */
    CHECK_EQ_INT(d.bind[ACT_GAS][0].index, 5);
    CHECK_EQ_INT(d.bind[ACT_GAS][1].kind, SRC_NONE);
    d = control_map_assign(&d, ACT_PAUSE, 0, (ControlSource){ SRC_NONE, 0, 0, 0 });   /* clearing */
    CHECK_EQ_INT(d.bind[ACT_PAUSE][0].kind, SRC_NONE);
}

static void test_assign_hats_differ_by_direction(void)
{
    PortControls c = port_controls_defaults();
    c.bind[ACT_STEER_LEFT][0] = (ControlSource){ SRC_HAT, 0, 8, 0 };
    c.bind[ACT_STEER_RIGHT][0] = (ControlSource){ SRC_HAT, 0, 2, 0 };
    const PortControls d = control_map_assign(&c, ACT_HORN, 0, (ControlSource){ SRC_HAT, 0, 1, 0 });   /* up */
    CHECK_EQ_INT(d.bind[ACT_STEER_LEFT][0].kind, SRC_HAT);            /* left and right stay */
    CHECK_EQ_INT(d.bind[ACT_STEER_RIGHT][0].kind, SRC_HAT);
}

static void test_source_names(void)
{
    char t[40];
    control_map_source_name(&(ControlSource){ SRC_BUTTON, 0, 0, 0 }, 1, t, sizeof t);
    CHECK(strcmp(t, "A") == 0);
    control_map_source_name(&(ControlSource){ SRC_BUTTON, 5, 0, 0 }, 0, t, sizeof t);
    CHECK(strcmp(t, "Button 5") == 0);                                  /* a wheel's own number */
    control_map_source_name(&(ControlSource){ SRC_AXIS_POS, 5, 0, 0 }, 1, t, sizeof t);
    CHECK(strcmp(t, "RT") == 0);
    control_map_source_name(&(ControlSource){ SRC_AXIS_FULL, 0, 0, 0 }, 1, t, sizeof t);
    CHECK(strcmp(t, "Left X") == 0);
    control_map_source_name(&(ControlSource){ SRC_AXIS_NEG, 2, 0, 0 }, 0, t, sizeof t);
    CHECK(strcmp(t, "Axis 2-") == 0);
    control_map_source_name(&(ControlSource){ SRC_AXIS_FULL, 1, 0, 1 }, 0, t, sizeof t);
    CHECK(strcmp(t, "Axis 1 inv") == 0);
    control_map_source_name(&(ControlSource){ SRC_HAT, 0, 8, 0 }, 0, t, sizeof t);
    CHECK(strcmp(t, "Hat 0 Left") == 0);
    control_map_source_name(&(ControlSource){ SRC_NONE, 0, 0, 0 }, 0, t, sizeof t);
    CHECK(strcmp(t, "-") == 0);
    control_map_source_name(&(ControlSource){ SRC_BUTTON, 40, 0, 0 }, 1, t, sizeof t);
    CHECK(strcmp(t, "Button 40") == 0);                                 /* past the gamepad's names */
    control_map_source_name(&(ControlSource){ SRC_BUTTON, 5, 0, 0 }, 0, t, 4);
    CHECK(strcmp(t, "But") == 0);                                       /* cut, not overrun */
}

static void test_binding_text_joins_the_sources(void)
{
    char t[64];
    PortControls c = port_controls_defaults();
    control_map_binding_text(&c, ACT_STEER_LEFT, 1, t, sizeof t);
    CHECK(strcmp(t, "Left X-, Left") == 0);   /* the stick's left half and the d-pad */
    c.bind[ACT_GAS][1] = (ControlSource){ SRC_BUTTON, 7, 0, 0 };
    control_map_binding_text(&c, ACT_GAS, 1, t, sizeof t);
    CHECK(strcmp(t, "RT, L3") == 0);
    control_map_binding_text(&c, ACT_HORN, 1, t, sizeof t);
    CHECK(strcmp(t, "-") == 0);                                         /* nothing bound */
    CHECK(strcmp(control_map_action_name(ACT_HANDBRAKE), "Handbrake") == 0);
    CHECK(strcmp(control_map_action_name(ACT_STEER), "Analog steering") == 0);
}

/* a gear wheel does not move under a small force: the minimum force lifts every non-zero level to it, the rest keeps its order up to the full level */
static void test_the_minimum_force_lifts_the_weak_levels(void)
{
    CHECK_EQ_INT(control_map_min_force(0, 20, 1000), 0);        /* nothing stays nothing */
    CHECK_EQ_INT(control_map_min_force(1, 0, 1000), 1);         /* no minimum: as it is */
    CHECK_EQ_INT(control_map_min_force(-500, 0, 1000), -500);
    CHECK_EQ_INT(control_map_min_force(1, 20, 1000), 200);
    CHECK_EQ_INT(control_map_min_force(-1, 20, 1000), -200);    /* the side stays */
    CHECK_EQ_INT(control_map_min_force(500, 20, 1000), 600);
    CHECK_EQ_INT(control_map_min_force(1000, 20, 1000), 1000);  /* the top stays the top */
    CHECK_EQ_INT(control_map_min_force(-1000, 20, 1000), -1000);
}

/* the wheel adds its forces up: the screen warns when the steering force and a vibration together pass the wheel's top */
static void test_strong_forces_hide_each_other(void)
{
    PortControls c = port_controls_defaults();
    CHECK(!control_map_forces_clip(&c));
    c.ffb_strength = 60;
    CHECK(!control_map_forces_clip(&c));              /* 60 steering + 30 shoulder */
    c.ffb_strength = 100;
    CHECK(control_map_forces_clip(&c));
    c.ffb_slip = c.ffb_road = 0;
    CHECK(!control_map_forces_clip(&c));              /* the steering alone never passes the top */
    c.ffb_slip = 100;
    CHECK(control_map_forces_clip(&c));
}

static void test_force_strength_scales_the_games_level(void)
{
    CHECK_EQ_INT(control_map_force(80, 100), 80);     /* 100 % leaves the level as it is */
    CHECK_EQ_INT(control_map_force(100, 100), 100);
    CHECK_EQ_INT(control_map_force(80, 0), 0);        /* 0 % is nothing */
    CHECK_EQ_INT(control_map_force(80, 50), 40);
    CHECK_EQ_INT(control_map_force(-80, 50), -40);    /* a force's direction stays */
    CHECK_EQ_INT(control_map_force(150, 100), 100);   /* never past 100 */
    CHECK_EQ_INT(control_map_force(-150, 100), -100);
    /* a gain past 100 % lifts the weak effects at once and presses the strong ones toward the top softly (never past it, never a flat clip) */
    CHECK_EQ_INT(control_map_force(20, 200), 40);     /* under the knee (50 at 200 %): exactly the gain */
    CHECK_EQ_INT(control_map_force(-20, 200), -40);
    CHECK_EQ_INT(control_map_force(100, 200), 100);   /* the top stays the top (200 would clip, the curve's 87 is under its own value) */
    CHECK_EQ_INT(control_map_force(90, 200), 90);
    CHECK_EQ_INT(control_map_force(70, 200), 82);     /* between: the curve, 50 + 90 * 50 / 140 */
    CHECK_EQ_INT(control_map_force(50, 200), 75);
    CHECK_EQ_INT(control_map_force(-70, 200), -82);
    CHECK_EQ_INT(control_map_force(90, 300), control_map_force(90, 200));   /* 200 % is the most */
    int last = -1;
    for (int p = 0; p <= 100; p++) {                  /* rising with the effect, and never past 100 */
        const int o = control_map_force(p, 200);
        CHECK(o >= last && o <= 100);
        last = o;
    }
    for (int k = 100; k <= 200; k += 10) CHECK(control_map_force(100, k) >= control_map_force(100, k - 10));   /* and with the gain */
    CHECK_EQ_INT(control_map_force(100, 100), 100);   /* up to 100 % nothing is pressed */
    CHECK_EQ_INT(control_map_force(90, -5), 0);       /* and one below 0 is 0 */
    CHECK_EQ_INT(control_map_force(1, 50), 0);        /* cut toward zero */
}

/* The CD's files are not read by this test (the tables start as the built-in defaults). */
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path; (void)size; return NULL; }

/* a wheel's pedals as they came: released at the top of the axis, the floor at the bottom */
static int released_axis_at(int share_percent)
{
    return 32767 - (int)(65535LL * share_percent / 100);
}

static void test_a_wheel_pedal_dead_zone_end_stop_and_linearity(void)
{
    PortControls c = port_controls_defaults();
    c.curve = CURVE_LINEAR;
    c.pedal[PEDAL_GAS] = (PedalTune){ 10, 80, 100, 0 };
    RawPad r = wheel(12, 4);
    r.axis[2] = r.axis[3] = 32767;
    VirtualPad v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[2], TOP);
    r.axis[2] = (int16_t)released_axis_at(9);                 /* inside the dead zone */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[2], TOP);
    r.axis[2] = (int16_t)released_axis_at(45);                /* half way between the dead zone and the end stop */
    CHECK(abs(control_map_apply(&c, &r).axis[2] - 0x8001) < 8);
    r.axis[2] = (int16_t)released_axis_at(81);                /* past the end stop: the floor */
    CHECK(control_map_apply(&c, &r).axis[2] <= 2);
    r.axis[3] = (int16_t)released_axis_at(45);                /* the brake has its own: untouched */
    v = control_map_apply(&c, &r);
    CHECK(abs(v.axis[3] - (TOP - 2 * (int)(32767LL * 45 / 100))) < 8);
    c.pedal[PEDAL_GAS] = (PedalTune){ 0, 100, 200, 0 };       /* linearity 2: a quarter at half the travel */
    r.axis[2] = (int16_t)released_axis_at(50);
    CHECK(abs(control_map_apply(&c, &r).axis[2] - (TOP - 2 * 8192)) < 16);
}

static void test_a_pedals_tuning_applies_under_any_curve(void)
{
    PortControls c = port_controls_defaults();
    c.curve = CURVE_ORIGINAL;                                 /* the curve is the steering's: the pedals have their own */
    c.pedal[PEDAL_GAS] = (PedalTune){ 10, 80, 100, 1 };
    RawPad r = wheel(12, 4);
    r.axis[2] = -32768;                                       /* an inverted pedal rests at the bottom */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[2], TOP);
    r.axis[2] = 32767;
    CHECK(control_map_apply(&c, &r).axis[2] <= 2);
    c.pedal[PEDAL_GAS].invert = 0;
    r.axis[2] = (int16_t)released_axis_at(5);                 /* inside the dead zone */
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[2], TOP);
}

static void test_a_bound_pedal_axis_is_shaped_too(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1, c.curve = CURVE_LINEAR;
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_AXIS_FULL, 2, 32767, 0 };
    c.pedal[PEDAL_GAS] = (PedalTune){ 10, 80, 100, 0 };
    RawPad r = wheel(12, 4);
    r.axis[2] = 32767;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[2], TOP);
    r.axis[2] = (int16_t)released_axis_at(45);
    CHECK(abs(control_map_apply(&c, &r).axis[2] - 0x8001) < 8);
    r.axis[2] = (int16_t)released_axis_at(81);
    CHECK(control_map_apply(&c, &r).axis[2] <= 2);
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 0, 0, 0 };   /* a button is all or nothing: not shaped */
    r.button[0] = 1;
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[2], TOP - 2 * 0x7fff);
}

/* `gas_invert` is a raw wheel pedal's fact: a binding already counts from its own rest, so there it changes nothing (released never reads as full gas) */
static void test_invert_leaves_a_bound_pedal_alone(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1, c.curve = CURVE_LINEAR;
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_AXIS_POS, 2, 0, 0 };      /* a trigger: rest 0 */
    c.bind[ACT_BRAKE][0] = (ControlSource){ SRC_AXIS_FULL, 3, 32767, 0 };   /* a wheel's pedal */
    c.pedal[PEDAL_GAS].invert = c.pedal[PEDAL_BRAKE].invert = 1;
    RawPad r = wheel(12, 4);
    r.axis[2] = 0, r.axis[3] = 32767;                                   /* both released */
    VirtualPad v = control_map_apply(&c, &r);
    CHECK_EQ_INT(v.axis[2], TOP);
    CHECK_EQ_INT(v.axis[3], TOP);
    r.axis[2] = 32767, r.axis[3] = -32768;                              /* both floored */
    v = control_map_apply(&c, &r);
    CHECK(v.axis[2] <= 2);
    CHECK(v.axis[3] <= 2);
}

static void test_a_pads_trigger_is_shaped_too(void)
{
    PortControls c = port_controls_defaults();
    RawPad r = pad();
    r.axis[RIGHT_TRIGGER] = (int16_t)(32767 * 10 / 100);
    CHECK(control_map_apply(&c, &r).axis[2] < TOP);
    c.pedal[PEDAL_GAS] = (PedalTune){ 20, 100, 100, 0 };
    CHECK_EQ_INT(control_map_apply(&c, &r).axis[2], TOP);    /* inside the dead zone */
}

static void test_the_default_pedal_tuning_changes_nothing(void)
{
    PortControls c = port_controls_defaults();
    c.curve = CURVE_LINEAR;
    RawPad r = wheel(12, 4);
    for (int raw = -32768; raw <= 32767; raw += 4097) {
        r.axis[2] = r.axis[3] = (int16_t)raw;
        const VirtualPad v = control_map_apply(&c, &r);
        CHECK_EQ_INT(v.axis[2], MIDDLE + raw);
        CHECK_EQ_INT(v.axis[3], MIDDLE + raw);
    }
    PortControls zero;                                        /* a zero-initialised setup counts as the identity too */
    memset(&zero, 0, sizeof zero);
    zero.curve = CURVE_LINEAR;
    r.axis[2] = 12345;
    CHECK_EQ_INT(control_map_apply(&zero, &r).axis[2], MIDDLE + 12345);
}

/* #549: a wheel's directional forces run mirrored unless the player says otherwise; a pad's stay as they were */
static void test_a_wheels_forces_are_mirrored_by_default(void)
{
    PortControls c = port_controls_defaults();
    CHECK_EQ_INT(control_map_ffb_x(&c, 1, 40), -40);
    CHECK_EQ_INT(control_map_ffb_x(&c, 0, 40), 40);
    CHECK_EQ_INT(control_map_ffb_degrees(&c, 1, 90), 270);
    CHECK_EQ_INT(control_map_ffb_degrees(&c, 1, 0), 0);
    CHECK_EQ_INT(control_map_ffb_degrees(&c, 0, 90), 90);
    c.ffb_invert = 0;
    CHECK_EQ_INT(control_map_ffb_x(&c, 1, 40), 40);
    c.ffb_invert = 1;
    CHECK_EQ_INT(control_map_ffb_x(&c, 0, 40), -40);
    CHECK_EQ_INT(control_map_ffb_degrees(&c, 0, 270), 90);
}

/* #549: the bases seen as plain joysticks in PlayStation compatibility mode, by their IDs; a maker's other parts (pedals) are not wheels */
static void test_known_wheels_by_id(void)
{
    CHECK_EQ_INT(control_map_known_wheel(0x0eb7, 0x0e07), 1);
    CHECK_EQ_INT(control_map_known_wheel(0x0eb7, 0x0e04), 1);
    CHECK_EQ_INT(control_map_known_wheel(0x0eb7, 0x6204), 0);
    CHECK_EQ_INT(control_map_known_wheel(0x046d, 0x0e07), 0);
    CHECK_EQ_INT(control_map_known_wheel(0, 0), 0);
}

int main(void)
{
    test_the_minimum_force_lifts_the_weak_levels();
    test_strong_forces_hide_each_other();
    test_force_strength_scales_the_games_level();
    test_source_names();
    test_binding_text_joins_the_sources();
    test_detect_a_wheel_pedal_resting_at_an_end();
    test_detect_a_gamepad_trigger_and_steering();
    test_detect_ignores_drift_and_needs_a_press();
    test_detect_a_hat_and_the_most_moved_axis();
    test_assign_takes_the_source_from_the_other_action();
    test_a_menu_button_may_be_a_race_button_too();
    test_a_menu_button_of_its_own_wins_over_the_other_default();
    test_assign_slots_compact_and_keep_two();
    test_assign_hats_differ_by_direction();
    test_swap_gives_the_taker_what_the_action_gave_up();
    test_invert_two_sources_and_thresholds();
    test_a_wheel_with_a_file_keeps_the_second_axis();
    test_a_wheels_menu_vertical_is_its_hat();
    test_a_pedal_axis_is_not_the_menus_vertical();
    test_defaults_are_the_pad_as_it_was();
    test_defaults_buttons();
    test_a_wheel_pedal_resting_at_an_end();
    test_a_pedal_axis_not_yet_reported_is_released();
    test_a_wheel_leaves_its_fine_steering();
    test_a_wheel_in_the_menus();
    test_half_axes_steer_in_proportion();
    test_the_default_stick_is_two_halves();
    test_a_pushed_half_binds_the_other_side();
    test_sources_the_device_lacks_are_ignored();
    test_dead_zone_and_sensitivity_stay_in_range();
    test_low_sensitivity_keeps_full_lock();
    test_the_end_stop_is_the_full_steer();
    test_the_rotation_is_the_software_end_stop_of_a_wheel();
    test_the_rotation_reaches_a_wheel_with_bindings_too();
    test_a_wheels_own_turn_is_used_as_it_reports();
    test_a_pad_and_a_stick_at_the_default_rotation_steer_as_before();
    test_the_rotation_below_360_reaches_a_stick_too();
    test_the_device_type_overrides_sdls();
    test_known_wheels_by_id();
    test_which_wheels_sdl_sets_the_range_of();
    test_the_end_stop_reaches_a_wheel_without_a_file();
    test_the_named_curves_steer_through_their_linearity();
    test_auto_is_linear_for_a_wheel_and_original_for_a_pad();
    test_a_chosen_curve_is_kept_on_either_device();
    test_speed_sensitivity_eases_any_device_and_curve();
    test_a_wheel_pedal_dead_zone_end_stop_and_linearity();
    test_a_pedals_tuning_applies_under_any_curve();
    test_a_bound_pedal_axis_is_shaped_too();
    test_a_pads_trigger_is_shaped_too();
    test_invert_leaves_a_bound_pedal_alone();
    test_the_default_pedal_tuning_changes_nothing();
    test_virtual_keys();
    test_hotkeys_have_no_default_button();
    test_race_menu_and_pause_defaults();
    test_nitro_is_a_virtual_key();
    test_look_back_is_a_virtual_key();
    test_a_wheel_without_a_file_passes_through();
    test_a_wheel_with_a_file_keeps_its_other_buttons();
    test_a_wheels_forces_are_mirrored_by_default();
    return TEST_REPORT();
}
