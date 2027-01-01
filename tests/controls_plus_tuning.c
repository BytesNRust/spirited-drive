/* The controls screen's port pages (controls_plus.c): the tuning rows and the capture of a binding. */
#include "controls_plus_fake.h"

/* the live bars: what the game would read from the pad now, as percentages */
static void test_the_input_bars_read_what_the_game_would(void)
{
    PortControls c = port_controls_defaults();
    RawPad rest = idle();
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_STEER), 0);
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_GAS), 0);
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_BRAKE), 0);
    RawPad right = with_axis(0, 32767), left = with_axis(0, -32768);
    CHECK(controls_plus_bar(&c, &right, BAR_STEER) >= 99);
    CHECK(controls_plus_bar(&c, &left, BAR_STEER) <= -99);
    RawPad gas = with_axis(5, 32767), brake = with_axis(4, 32767);
    CHECK(controls_plus_bar(&c, &gas, BAR_GAS) >= 99);
    CHECK_EQ_INT(controls_plus_bar(&c, &gas, BAR_BRAKE), 0);
    CHECK(controls_plus_bar(&c, &brake, BAR_BRAKE) >= 99);
    /* inside the dead zone nothing shows: the bar is the game's reading, not the stick's */
    c.deadzone = 50;
    RawPad nudge = with_axis(0, 3000);
    CHECK_EQ_INT(controls_plus_bar(&c, &nudge, BAR_STEER), 0);
    CHECK_EQ_INT(controls_plus_bar(&c, NULL, BAR_STEER), 0);
}

static void test_tuning_stays_in_range(void)
{
    PortControls c = port_controls_defaults();
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_DEADZONE, -1), 0);   /* 0 is the bottom */
    CHECK_EQ_INT(c.deadzone, 0);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_DEADZONE, 1), 1);
    CHECK_EQ_INT(c.deadzone, 5);
    for (int i = 0; i < 30; i++) controls_plus_tune(&c, TUNE_DEADZONE, 1);
    CHECK_EQ_INT(c.deadzone, 50);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_SENSITIVITY, 1);
    CHECK_EQ_INT(c.sensitivity, 200);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_SENSITIVITY, -1);
    CHECK_EQ_INT(c.sensitivity, 50);
    for (int i = 0; i < 60; i++) controls_plus_tune(&c, TUNE_FORCE, 1);
    CHECK_EQ_INT(c.ffb_strength, 200);                         /* the wheel's gain goes past 100 %, to 200 */
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_RUMBLE, 1);
    CHECK_EQ_INT(c.rumble_strength, 200);                      /* and every effect with it */
    const int effects[] = { TUNE_STEER, TUNE_CENTRING, TUNE_SLIP, TUNE_ROAD, TUNE_IMPACTS, TUNE_WEIGHT };
    for (int e = 0; e < 6; e++)
        for (int i = 0; i < 40; i++) controls_plus_tune(&c, effects[e], 1);
    CHECK(c.ffb_steer == 200 && c.ffb_centring == 200 && c.ffb_slip == 200 && c.ffb_road == 200 && c.ffb_impacts == 200 && c.ffb_weight == 200);
    CHECK_EQ_INT(c.ffb_min, 0);                                /* the minimum force: 0 to 20 %, a step of 1 */
    controls_plus_tune(&c, TUNE_MIN_FORCE, 1); CHECK_EQ_INT(c.ffb_min, 1);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_MIN_FORCE, 1);
    CHECK_EQ_INT(c.ffb_min, 20);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_MIN_FORCE, -1);
    CHECK_EQ_INT(c.ffb_min, 0);
    c.ffb_strength = 25;                                       /* 1 % steps below 20 %, 5 % from there */
    controls_plus_tune(&c, TUNE_FORCE, -1); CHECK_EQ_INT(c.ffb_strength, 20);
    controls_plus_tune(&c, TUNE_FORCE, -1); CHECK_EQ_INT(c.ffb_strength, 19);
    for (int i = 0; i < 30; i++) controls_plus_tune(&c, TUNE_FORCE, -1);
    CHECK_EQ_INT(c.ffb_strength, 0);
    for (int i = 0; i < 20; i++) controls_plus_tune(&c, TUNE_FORCE, 1);
    CHECK_EQ_INT(c.ffb_strength, 20);
    controls_plus_tune(&c, TUNE_FORCE, 1); CHECK_EQ_INT(c.ffb_strength, 25);
    c.ffb_strength = 100;
    char t[16];
    controls_plus_tune_text(&c, TUNE_FORCE, t);
    CHECK(strcmp(t, "100%") == 0);
}

static void test_the_end_stop_row_steps_between_50_and_100(void)
{
    PortControls c = port_controls_defaults();
    char t[16];
    controls_plus_tune_text(&c, TUNE_ENDSTOP, t);
    CHECK(strcmp(t, "100%") == 0);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_ENDSTOP, 1), 0);   /* the top: no step */
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_ENDSTOP, -1);
    CHECK_EQ_INT(c.endstop, 50);
    CHECK_EQ_INT(c.custom, 1);
    PortControls z;   /* zero-initialised: the whole travel, and the first step down is from it */
    memset(&z, 0, sizeof z);
    controls_plus_tune_text(&z, TUNE_ENDSTOP, t);
    CHECK(strcmp(t, "100%") == 0);
    controls_plus_tune(&z, TUNE_ENDSTOP, -1);
    CHECK_EQ_INT(z.endstop, 95);
}

static void test_the_curve_row_cycles_the_named_curves(void)
{
    static const char *const NAME[] = { "Auto", "Linear", "Original", "Soft", "Very soft" };
    PortControls c = port_controls_defaults();
    char t[16];
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_CURVE, -1), 0);   /* the bottom */
    for (int k = 0; k < CURVE_COUNT; k++) {
        controls_plus_tune_text(&c, TUNE_CURVE, t);
        CHECK(strcmp(t, NAME[k]) == 0);
        CHECK_EQ_INT(controls_plus_tune(&c, TUNE_CURVE, 1), k + 1 < CURVE_COUNT);
    }
    PortControls z = port_controls_defaults();
    z.curve = 99;
    controls_plus_tune_text(&z, TUNE_CURVE, t);
    CHECK(strcmp(t, "Auto") == 0);
}

/* W4 (#549): the Wheel rotation row, 180..900 degrees in steps of 10, 360 as it starts; only a wheel is shown it */
static void test_the_wheel_rotation_row_steps_between_180_and_900(void)
{
    PortControls c = port_controls_defaults();
    char t[16];
    controls_plus_tune_text(&c, TUNE_ROTATION, t);
    CHECK(strcmp(t, "360 deg") == 0);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_ROTATION, 1), 1);
    CHECK_EQ_INT(c.wheel_rotation, 370);
    CHECK_EQ_INT(c.custom, 1);
    for (int i = 0; i < 80; i++) controls_plus_tune(&c, TUNE_ROTATION, 1);
    CHECK_EQ_INT(c.wheel_rotation, 900);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_ROTATION, 1), 0);   /* the top: no step */
    for (int i = 0; i < 100; i++) controls_plus_tune(&c, TUNE_ROTATION, -1);
    CHECK_EQ_INT(c.wheel_rotation, 180);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_ROTATION, -1), 0);
    PortControls z;   /* zero-initialised: 360, and the first step is from it */
    memset(&z, 0, sizeof z);
    controls_plus_tune_text(&z, TUNE_ROTATION, t);
    CHECK(strcmp(t, "360 deg") == 0);
    controls_plus_tune(&z, TUNE_ROTATION, -1);
    CHECK_EQ_INT(z.wheel_rotation, 350);
}

static void test_every_device_sees_the_rotation_row(void)
{
    Run w = { .port = port_controls_defaults() };
    w.finish = 1;
    run(&w, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, RIGHT, 0, LEFT, 0, UP, 0), PADS(idle_wheel()));
    CHECK(shown(&w.fake, "Wheel rotation"));
    CHECK(shown(&w.fake, "End stop"));
    CHECK(shown(&w.fake, "Sensitivity"));
    CHECK_EQ_INT(w.port.wheel_rotation, 380);   /* three steps up and one down, from 360 */
    Run p = { .port = port_controls_defaults() };
    p.finish = 1;
    run(&p, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0), PADS(idle()));
    CHECK(shown(&p.fake, "Wheel rotation"));
    CHECK_EQ_INT(p.port.wheel_rotation, 350);
    Run n = { .port = port_controls_defaults() };
    n.finish = 1;
    run(&n, KEYS(OPEN_TUNING, 0), NULL, 0);
    CHECK(shown(&n.fake, "Wheel rotation"));
}

/* #549: the hub's Device type row, Auto as it starts; a plain joystick forced to Wheel has the wheel's menu rows */
static void test_the_device_type_row(void)
{
    RawPad stick = idle_wheel();
    stick.wheel = 0;
    Run a = { .port = port_controls_defaults() };
    a.finish = 1;
    run(&a, KEYS(ESCAPE), PADS(stick));
    CHECK(shown(&a.fake, "Device type") && shown(&a.fake, "Auto"));
    Run w = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&w, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(stick));   /* Device type: Wheel; then Controller Assignments */
    CHECK_EQ_INT(w.port.device_type, DEVICE_WHEEL);
    CHECK(shown(&w.fake, "Menu accept"));
    Run g = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&g, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, ESCAPE), PADS(idle_wheel()));   /* left from Auto wraps to Gamepad */
    CHECK_EQ_INT(g.port.device_type, DEVICE_GAMEPAD);
}

/* W3 (#549): a wheel's Steering curve row is Linear, Soft or Very soft (Original and Auto, which a saved file may hold, read as Linear); a pad's row keeps its five names */
static void test_a_wheels_curve_row_is_linear_soft_very_soft(void)
{
    Run w = { .port = port_controls_defaults() };   /* Auto from the start: a wheel reads it as Linear */
    w.finish = 1;
    run(&w, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0), PADS(idle_wheel()));
    CHECK(shown(&w.fake, "Linear"));
    CHECK(!shown(&w.fake, "Auto (Linear)"));
    Run s = { .port = port_controls_defaults() };
    s.finish = 1;
    run(&s, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle_wheel()));
    CHECK_EQ_INT(s.port.curve, CURVE_SOFT);
    CHECK(shown(&s.fake, "Soft"));
    Run v = { .port = port_controls_defaults() };
    v.finish = 1;
    run(&v, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, RIGHT, 0), PADS(idle_wheel()));
    CHECK_EQ_INT(v.port.curve, CURVE_VERY_SOFT);   /* the last: no further */
    Run b = { .port = port_controls_defaults() };
    b.finish = 1;
    run(&b, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, LEFT, 0), PADS(idle_wheel()));
    CHECK_EQ_INT(b.port.curve, CURVE_LINEAR);
    Run o = { .port = port_controls_defaults() };   /* a saved Original: shown Linear, one step up is Soft (not Linear to Original) */
    o.port.curve = CURVE_ORIGINAL;
    o.finish = 1;
    run(&o, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0), PADS(idle_wheel()));
    CHECK(shown(&o.fake, "Linear") && !shown(&o.fake, "Original"));
    Run o2 = { .port = port_controls_defaults() };
    o2.port.curve = CURVE_ORIGINAL;
    o2.finish = 1;
    run(&o2, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle_wheel()));
    CHECK_EQ_INT(o2.port.curve, CURVE_SOFT);
    Run p = { .port = port_controls_defaults() };   /* a pad: the five names, as before */
    p.finish = 1;
    run(&p, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle()));
    CHECK_EQ_INT(p.port.curve, CURVE_LINEAR);
}

/* #549: the rotation row is every device's: a pad steps it too (its default, 360, leaves a stick as it was) */
static void test_a_pad_steps_the_rotation(void)
{
    Run p = { .port = port_controls_defaults() };
    run(&p, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, TUNE_PAGE_LEAVE), PADS(idle()));
    CHECK_EQ_INT(p.port.wheel_rotation, 380);
}

static void test_the_speed_sensitivity_row_steps_between_0_and_100(void)
{
    PortControls c = port_controls_defaults();
    char t[16];
    controls_plus_tune_text(&c, TUNE_SPEED, t);
    CHECK(strcmp(t, "0%") == 0);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_SPEED, 1);
    CHECK_EQ_INT(c.speedsteer, 100);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_SPEED, 1), 0);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_SPEED, -1);
    CHECK_EQ_INT(c.speedsteer, 0);
}

static void test_enter_captures_a_stick_for_both_ways_of_steering(void)
{
    /* Steer left is the first row: a stick pushed left binds its left half there and the right half to Steer right, over the default stick's */
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_axis(2, -30000)));   /* start, rest, then moved */
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].index, 2);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_POS);                 /* the other half of the same axis */
    CHECK_EQ_INT(r.port.bind[ACT_STEER_RIGHT][0].index, 2);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_RIGHT][1].index, 14);                          /* the d-pad stays */
    CHECK_EQ_INT(r.port.bind[ACT_STEER][0].kind, SRC_NONE);                           /* no whole axis any more */
    /* pushed the other way, Steer left takes that half (the stick set up backwards) and the mirror follows */
    Run b = { .port = port_controls_defaults() };
    b.finish = 1;
    run(&b, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_axis(2, 30000)));
    CHECK_EQ_INT(b.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(b.port.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_NEG);
    /* Steer right on its own: the second row captures the half its stick is pushed and mirrors it to Steer left */
    Run c = { .port = port_controls_defaults() };
    c.finish = 1;
    run(&c, KEYS(OPEN_BUTTONS, DOWN, 0, ENTER, 0, 0), PADS(idle(), idle(), with_axis(2, 30000)));
    CHECK_EQ_INT(c.port.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(c.port.bind[ACT_STEER_RIGHT][0].index, 2);
    CHECK_EQ_INT(c.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(c.port.bind[ACT_STEER_LEFT][0].index, 2);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    CHECK(shown(&r.fake, "Press a button or move an axis..."));
}

/* the long prompt must not run into the label: with a wide font the steering's (Analog steering) asks for the shorter one */
static void test_the_prompt_gives_way_to_a_long_label(void)
{
    char_width = 18;
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_axis(2, 30000)));
    char_width = 10;
    CHECK(shown(&r.fake, "Press a button or axis..."));
    CHECK(!shown(&r.fake, "Press a button or move an axis..."));
}

static void test_escape_in_a_capture_assigns_nothing(void)
{
    Run r = { .port = port_controls_defaults() };
    const PortControls before = r.port;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, ESCAPE, 0), PADS(idle(), idle(), with_button(4)));
    CHECK(memcmp(&r.port, &before, sizeof before) == 0);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);   /* the second Escape, the page's */
}

static void test_nothing_for_a_while_assigns_nothing(void)
{
    Run r = { .port = port_controls_defaults() };
    const PortControls before = r.port;
    r.fake.deadline_calls = 11;   /* the hub's six keys, then the capture's five */
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0, 0, 0), PADS(idle()));
    CHECK(memcmp(&r.port, &before, sizeof before) == 0);
}

static void test_a_held_button_is_not_a_press(void)
{
    Run r = { .port = port_controls_defaults() };
    const PortControls before = r.port;
    r.fake.deadline_calls = 10;
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0, 0), PADS(with_button(4)));   /* already down when the capture began */
    CHECK(memcmp(&r.port, &before, sizeof before) == 0);
}

static void test_no_pad_waits_and_says_so(void)
{
    Run r = { .port = port_controls_defaults() };
    const PortControls before = r.port;
    r.fake.deadline_calls = 13;
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0), NULL, 0);
    CHECK(memcmp(&r.port, &before, sizeof before) == 0);
    CHECK(shown(&r.fake, "No controller found"));
}

static void test_a_source_moves_from_the_action_that_had_it(void)
{
    Run r = { .port = port_controls_defaults() };   /* gas is axis 5+ */
    /* down to Brake (row 3), capture the right trigger there */
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0),
        PADS(idle(), idle(), with_axis(5, 32000)));
    CHECK_EQ_INT(r.port.bind[ACT_BRAKE][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(r.port.bind[ACT_BRAKE][0].index, 5);
    CHECK_EQ_INT(r.port.bind[ACT_GAS][0].kind, SRC_AXIS_POS);   /* swapped: gas gets the left trigger Brake gave up */
    CHECK_EQ_INT(r.port.bind[ACT_GAS][0].index, 4);
}

static void test_enter_replaces_and_insert_adds(void)
{
    Run r = { .port = port_controls_defaults() };
    r.port.bind[ACT_STEER_LEFT][1] = (ControlSource){ SRC_BUTTON, 7, 0, 0 };
    /* Steer left is row 0: Enter replaces both with button 4 */
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_button(4)));
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].index, 4);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][1].kind, SRC_NONE);
    Run s = { .port = port_controls_defaults() };
    s.finish = 1;
    run(&s, KEYS(OPEN_BUTTONS, INSERT, 0, 0), PADS(idle(), idle(), with_button(4)));
    CHECK_EQ_INT(s.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);   /* the stick's half stays */
    CHECK_EQ_INT(s.port.bind[ACT_STEER_LEFT][1].index, 4);              /* the d-pad's slot is taken by the new one: the second source */
}

static void test_an_edit_makes_the_pad_custom(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_button(4)));
    CHECK_EQ_INT(r.port.custom, 1);
    Run d = { .port = port_controls_defaults() };
    d.finish = 1;
    run(&d, KEYS(OPEN_BUTTONS, DELETE, 0), PADS(idle()));
    CHECK_EQ_INT(d.port.custom, 1);
    Run t = { .port = port_controls_defaults() };
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING, RIGHT, 0), PADS(idle()));
    CHECK_EQ_INT(t.port.custom, 1);
    Run u = { .port = port_controls_defaults() };
    run(&u, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(u.port.custom, 0);   /* nothing touched */
}

static void test_delete_clears(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, DELETE, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].kind, SRC_NONE);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_POS);   /* the others stay */
}

int controls_plus_tuning_tests(int *checks)
{
    test_tuning_stays_in_range();
    test_the_input_bars_read_what_the_game_would();
    test_the_end_stop_row_steps_between_50_and_100();
    test_the_curve_row_cycles_the_named_curves();
    test_the_speed_sensitivity_row_steps_between_0_and_100();
    test_the_wheel_rotation_row_steps_between_180_and_900();
    test_every_device_sees_the_rotation_row();
    test_the_device_type_row();
    test_a_pad_steps_the_rotation();
    test_a_wheels_curve_row_is_linear_soft_very_soft();
    test_enter_captures_a_stick_for_both_ways_of_steering();
    test_the_prompt_gives_way_to_a_long_label();
    test_escape_in_a_capture_assigns_nothing();
    test_nothing_for_a_while_assigns_nothing();
    test_a_held_button_is_not_a_press();
    test_no_pad_waits_and_says_so();
    test_a_source_moves_from_the_action_that_had_it();
    test_enter_replaces_and_insert_adds();
    test_delete_clears();
    test_an_edit_makes_the_pad_custom();
    *checks += test_checks;
    return test_failures;
}
