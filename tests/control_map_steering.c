/* control_map: the defaults, a wheel's and a pad's steering, dead zone, end stop, rotation and curves. */
#include "control_map_test.h"

void test_defaults_are_the_pad_as_it_was(void)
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

void test_defaults_buttons(void)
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

void test_a_wheel_pedal_resting_at_an_end(void)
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
void test_a_pedal_axis_not_yet_reported_is_released(void)
{
    PortControls c = port_controls_defaults();
    c.custom = 1;
    c.bind[ACT_GAS][0] = (ControlSource){ SRC_AXIS_FULL, 1, 32767, 0 };    /* a wheel whose pedals both rest at +32767 */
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
void test_a_wheel_in_the_menus(void)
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
    c.custom = 1;                                           /* a wheel whose paddles are its gear buttons 13 (up) and 12 (down) */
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
void test_half_axes_steer_in_proportion(void)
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
void test_a_pushed_half_binds_the_other_side(void)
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

void test_the_default_stick_is_two_halves(void)
{
    const PortControls c = port_controls_defaults();
    CHECK_EQ_INT(c.bind[ACT_STEER][0].kind, SRC_NONE);
    CHECK_EQ_INT(c.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(c.bind[ACT_STEER_LEFT][0].index, LEFTX);
    CHECK_EQ_INT(c.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(c.bind[ACT_STEER_LEFT][1].index, DPAD_LEFT);
    CHECK_EQ_INT(c.bind[ACT_STEER_RIGHT][1].index, DPAD_RIGHT);
}

void test_sources_the_device_lacks_are_ignored(void)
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

void test_dead_zone_and_sensitivity_stay_in_range(void)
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
void test_low_sensitivity_keeps_full_lock(void)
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
void test_the_end_stop_is_the_full_steer(void)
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
void test_a_wheel_leaves_its_fine_steering(void)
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

void test_the_rotation_is_the_software_end_stop_of_a_wheel(void)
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

void test_the_rotation_reaches_a_wheel_with_bindings_too(void)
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

void test_a_wheels_own_turn_is_used_as_it_reports(void)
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
void test_a_pad_and_a_stick_at_the_default_rotation_steer_as_before(void)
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
void test_the_rotation_below_360_reaches_a_stick_too(void)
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
void test_the_device_type_overrides_sdls(void)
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
void test_which_wheels_sdl_sets_the_range_of(void)
{
    CHECK(control_map_wheel_sets_range(0x046d, 0xc298));   /* Driving Force Pro */
    CHECK(control_map_wheel_sets_range(0x046d, 0xc29a));   /* Driving Force GT */
    CHECK(control_map_wheel_sets_range(0x046d, 0xc299));   /* G25 */
    CHECK(control_map_wheel_sets_range(0x046d, 0xc29b));   /* G27 */
    CHECK(control_map_wheel_sets_range(0x046d, 0xc24f));   /* G29 */
    CHECK(!control_map_wheel_sets_range(0x046d, 0xc294));  /* the old wheel: no range setting */
    CHECK(!control_map_wheel_sets_range(0x0eb7, 0x0e03));  /* another make */
}

void test_the_end_stop_reaches_a_wheel_without_a_file(void)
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
void test_the_named_curves_steer_through_their_linearity(void)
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

void test_auto_is_linear_for_a_wheel_and_original_for_a_pad(void)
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

void test_a_chosen_curve_is_kept_on_either_device(void)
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
void test_speed_sensitivity_eases_any_device_and_curve(void)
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

void control_map_steering_tally(int *checks, int *failures)
{
    *checks += test_checks, *failures += test_failures;
}
