/* The controls screen's port pages (controls_plus.c): the Force feedback page, the hotkeys' pages and the gaps above Defaults. */
#include "controls_plus_fake.h"

/* ---- the hub's Keyboard hotkeys row and its page, the keys of a race (fixed, read only) ---- */
#define OPEN_HELP DOWN, 0, ENTER, 0   /* the keyboard's Hotkeys row is the second */
#define STYLE_DIMMED 4                                                       /* text.h's TEXT_DIM */
#define STYLE_WHITE_TEXT 3                                                   /* text.h's TEXT_WHITE */

/* ---- the Feedback page: Force and Rumble, off the steering page ---- */
static void test_the_feedback_page_has_force_and_rumble(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    r.port.ffb_strength = 40, r.port.rumble_strength = 60;
    run(&r, KEYS(OPEN_FEEDBACK, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* Force 40 -> 45, Rumble 60 -> 50, Done */
    CHECK_EQ_INT(r.port.ffb_strength, 45);
    CHECK_EQ_INT(r.port.rumble_strength, 50);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    Run c = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&c, KEYS(OPEN_FEEDBACK, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* Done, the page number, Cancel */
    CHECK_EQ_INT(c.port.ffb_strength, 30);                     /* Cancel puts both back */
    CHECK_EQ_INT(c.port.rumble_strength, 100);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.ffb_strength = 70, d.port.rumble_strength = 20, d.port.deadzone = 15, d.port.custom = 1, d.port.ffb_weight = 40, d.port.ffb_min = 7;
    run(&d, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* the page's own Defaults: only its own values */
    CHECK_EQ_INT(d.port.ffb_strength, 30);
    CHECK_EQ_INT(d.port.rumble_strength, 100);
    CHECK_EQ_INT(d.port.ffb_weight, 100);
    CHECK_EQ_INT(d.port.ffb_min, 0);
    CHECK_EQ_INT(d.port.deadzone, 15);
    Run t = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    t.port.ffb_strength = 70, t.port.rumble_strength = 20, t.port.deadzone = 15, t.port.custom = 1;
    run(&t, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* the steering page's Defaults leave the feedback page's values */
    CHECK_EQ_INT(t.port.deadzone, 0);
    CHECK_EQ_INT(t.port.ffb_strength, 70);
    CHECK_EQ_INT(t.port.rumble_strength, 20);
}

/* Road and Impacts: two rows of their own, 5 % a step, reset by the page's Defaults */
static void test_the_feedback_page_warns_of_forces_past_the_top(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(!shown(&a.fake, "Strong forces hide each other"));
    Run b = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    b.port.ffb_strength = 100;
    b.finish = 1;
    run(&b, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&b.fake, "Strong forces hide each other"));
}

static void test_the_feedback_page_has_road_and_impacts(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, DOWN, 0, LEFT, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));
    CHECK(shown(&r.fake, "Road effects"));
    CHECK(shown(&r.fake, "Impacts"));
    CHECK_EQ_INT(r.port.ffb_road, 95);
    CHECK_EQ_INT(r.port.ffb_impacts, 90);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.ffb_road = 30, d.port.ffb_impacts = 0, d.port.custom = 1;
    run(&d, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));
    CHECK_EQ_INT(d.port.ffb_road, 100);
    CHECK_EQ_INT(d.port.ffb_impacts, 100);
}

/* Invert FFB: its own row on the Feedback page, On for a wheel and Off for a pad until the player says, put back by Defaults */
static void test_the_feedback_page_inverts_a_wheels_forces(void)
{
    RawPad wheel = idle();
    wheel.wheel = 1;
    Run a = { .port = port_controls_defaults() };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&a.fake, "Invert FFB"));
    CHECK(shown(&a.fake, "Off"));
    Run b = { .port = port_controls_defaults() };
    b.finish = 1;
    run(&b, KEYS(OPEN_FEEDBACK, 0), PADS(wheel));
    CHECK(shown(&b.fake, "On"));
    Run c = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&c, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(wheel));   /* a wheel's Invert FFB is two rows lower... */
    CHECK_EQ_INT(c.port.ffb_invert, 0);
    /* a wheel SDL does not handle as a gamepad, with no bindings of its own, is read as before: its pedals stay on their axes */
    CHECK_EQ_INT(c.port.custom, 0);
    RawPad pedals = wheel;
    pedals.axes = 6, pedals.axis[2] = 20000, pedals.axis[3] = -20000;
    const PortControls untouched = port_controls_defaults();
    const VirtualPad was = control_map_apply(&untouched, &pedals), is = control_map_apply(&c.port, &pedals);
    CHECK(memcmp(was.axis, is.axis, sizeof was.axis) == 0);
    Run e = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&e, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, HUB_DONE_FROM_TUNING), PADS(idle()));
    CHECK_EQ_INT(e.port.ffb_invert, 1);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.ffb_invert = 1, d.port.custom = 1;
    run(&d, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(wheel));   /* ...and so is its Defaults (the Rumble row is a pad's) */
    CHECK_EQ_INT(d.port.ffb_invert, -1);
}

/* W5c: a wheel's Feedback page: Steering force, Centring and Tyre slip beside the strength, Road and Impacts; #549: and Rumble; a pad sees the same rows */
static void test_a_wheels_feedback_page_has_the_force_rows(void)
{
    RawPad wheel = idle();
    wheel.wheel = 1;
    Run a = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(wheel));
    CHECK(shown(&a.fake, "Force feedback") && shown(&a.fake, "Steering force") && shown(&a.fake, "Centring") && shown(&a.fake, "Tyre slip"));
    CHECK(shown(&a.fake, "Road effects") && shown(&a.fake, "Impacts") && shown(&a.fake, "Invert FFB") && shown(&a.fake, "Defaults"));
    CHECK(shown(&a.fake, "Rumble"));
    Run p = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&p, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&p.fake, "Rumble") && shown(&p.fake, "Steering force") && shown(&p.fake, "Centring") && shown(&p.fake, "Tyre slip"));
    Run b = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&b, KEYS(OPEN_FEEDBACK, DOWN, 0, LEFT, 0, DOWN, 0, LEFT, 0, LEFT, 0, DOWN, 0, LEFT, 0, LEFT, 0, LEFT, 0, DOWN, 0, LEFT, 0, DOWN, 0, LEFT, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(wheel));   /* then down to Done */
    CHECK_EQ_INT(b.port.ffb_strength, 30);      /* the strength row is not the one that moved */
    CHECK_EQ_INT(b.port.ffb_steer, 95);
    CHECK_EQ_INT(b.port.ffb_centring, 90);
    CHECK_EQ_INT(b.port.ffb_slip, 85);
    CHECK_EQ_INT(b.port.ffb_road, 95);
    CHECK_EQ_INT(b.port.ffb_impacts, 90);
    CHECK_EQ_INT(b.port.custom, 1);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.ffb_steer = 10, d.port.ffb_centring = 20, d.port.ffb_slip = 30, d.port.custom = 1;
    run(&d, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, ENTER, 0), PADS(wheel));   /* the page's Defaults, then Done */
    CHECK_EQ_INT(d.port.ffb_steer, 100);
    CHECK_EQ_INT(d.port.ffb_centring, 100);
    CHECK_EQ_INT(d.port.ffb_slip, 100);
    CHECK_EQ_INT(d.port.custom, 0);             /* nothing of the player's is left */
}

/* each pedal's response curve, Linear / Soft / Very soft as the steering's, on its own row under that pedal's end stop */
static void test_each_pedal_has_its_curve(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_PEDALS), PADS(idle()));
    CHECK(drawn_as(&r.fake, "Gas curve") != NULL && drawn_as(&r.fake, "Brake curve") != NULL);
    CHECK(shown(&r.fake, "Linear"));
    Run s = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&s, KEYS(OPEN_PEDALS, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));
    CHECK_EQ_INT(s.port.pedal[PEDAL_GAS].linearity, VERY_SOFT_AT);   /* it stops at the softest */
    CHECK_EQ_INT(s.port.pedal[PEDAL_BRAKE].linearity, SOFT_AT);
    CHECK_EQ_INT(s.port.custom, 1);
    Run w = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    w.port.pedal[PEDAL_GAS].linearity = VERY_SOFT_AT, w.port.pedal[PEDAL_BRAKE].linearity = 150, w.port.custom = 1;
    run(&w, KEYS(OPEN_PEDALS, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* Enter goes round */
    CHECK_EQ_INT(w.port.pedal[PEDAL_GAS].linearity, LINEAR_AT);
    char text[16];
    controls_plus_tune_text(&w.port, TUNE_BRAKE_CURVE, text);
    CHECK(strcmp(text, "Soft") == 0);   /* a file's own number reads as the nearest name, and stays */
    CHECK_EQ_INT(w.port.pedal[PEDAL_BRAKE].linearity, 150);
}

static void test_the_pedals_page_has_dead_zone_and_end_stop(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_PEDALS), PADS(idle()));
    CHECK(drawn_as(&r.fake, "Gas dead zone") != NULL && drawn_as(&r.fake, "Gas end stop") != NULL);
    CHECK(drawn_as(&r.fake, "Brake dead zone") != NULL && drawn_as(&r.fake, "Brake end stop") != NULL);
    Run s = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    s.port.pedal[PEDAL_BRAKE].deadzone = 10, s.port.pedal[PEDAL_GAS].linearity = 150;
    run(&s, KEYS(OPEN_PEDALS, RIGHT, 0, DOWN, 0, LEFT, 0, DOWN, 0, DOWN, 0, RIGHT, 0, DOWN, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* past Defaults and both pedals' sliders to Done */
    CHECK_EQ_INT(s.port.pedal[PEDAL_GAS].deadzone, 5);           /* a dead zone steps up from 0 */
    CHECK_EQ_INT(s.port.pedal[PEDAL_GAS].endstop, 95);           /* an end stop from the whole travel (0 counted as 100) down a step */
    CHECK_EQ_INT(s.port.pedal[PEDAL_BRAKE].deadzone, 15);
    CHECK_EQ_INT(s.port.pedal[PEDAL_BRAKE].endstop, 95);
    CHECK_EQ_INT(s.port.custom, 1);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.pedal[PEDAL_GAS].deadzone = 20, d.port.pedal[PEDAL_BRAKE].endstop = 70, d.port.pedal[PEDAL_BRAKE].invert = 1, d.port.deadzone = 15, d.port.custom = 1;
    run(&d, KEYS(OPEN_PEDALS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* the page's Defaults put the pedals back, not the steering; then the bars and Done */
    CHECK_EQ_INT(d.port.pedal[PEDAL_GAS].deadzone, 0);
    CHECK_EQ_INT(d.port.pedal[PEDAL_BRAKE].invert, 0);
    CHECK(d.port.pedal[PEDAL_BRAKE].endstop == 100 || d.port.pedal[PEDAL_BRAKE].endstop == 0);
    CHECK_EQ_INT(d.port.deadzone, 15);
    Run t = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    t.port.pedal[PEDAL_GAS].deadzone = 20, t.port.deadzone = 15, t.port.custom = 1;
    run(&t, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* the steering page's Defaults leave the pedals */
    CHECK_EQ_INT(t.port.deadzone, 0);
    CHECK_EQ_INT(t.port.pedal[PEDAL_GAS].deadzone, 20);
    char text[16];
    PortControls c = port_controls_defaults();
    controls_plus_tune_text(&c, TUNE_GAS_ENDSTOP, text);
    CHECK(strcmp(text, "100%") == 0);                              /* a zero-initialised end stop reads as the whole travel */
}

static void test_the_tuning_page_no_longer_lists_force(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_TUNING), PADS(idle()));
    CHECK(drawn_as(&r.fake, "Rumble") == NULL);   /* Rumble is the feedback page's */
    CHECK(drawn_as(&r.fake, "Speed sensitivity (gamepad)") != NULL);
    Run f = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&f, KEYS(OPEN_FEEDBACK), PADS(idle()));
    CHECK(drawn_as(&f.fake, "Force feedback") != NULL && drawn_as(&f.fake, "Rumble") != NULL);
}

static void test_the_hub_has_keyboard_hotkeys_after_keyboard_keys_and_a_fixed_line(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK(!shown(&r.fake, "Help"));                                /* no Help section any more */
    CHECK(!shown(&r.fake, "In-race hotkeys") && !shown(&r.fake, "Hotkey buttons"));
    CHECK_EQ_INT(count_shown(&r.fake, "Default"), 5);              /* the five page rows read Default, the keyboard hotkeys' always */
    CHECK(!shown(&r.fake, "Keyboard still works with a controller selected"));   /* no footnote */
    CHECK(drawn_as(&r.fake, "Force feedback") == NULL);   /* force feedback is Controller tuning's third page */
}

static void test_keys_in_a_race_opens_the_help_page_and_done_goes_back(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .restomod = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown_as(&r.fake, "In-race hotkeys", HEADER));
    CHECK(shown(&r.fake, "Sound on and off") && shown(&r.fake, "F5") && shown(&r.fake, "Pause") && shown(&r.fake, "Esc"));
    CHECK(shown(&r.fake, "Full screen") && shown(&r.fake, "Race menu"));
    CHECK(!shown(&r.fake, "Follow car 1 to 8") && !shown(&r.fake, "Alt+Ctrl+1-8"));   /* docs/keys.md has it, this page does not */
    CHECK(!shown(&r.fake, "< 1/2 >") && !shown(&r.fake, "< 2/2 >"));
    Run d = { .port = port_controls_defaults(), .three = 1 };
    d.finish = 1;
    run(&d, KEYS(OPEN_HELP, ENTER, 0), PADS(idle()));   /* Done on the page: back at the hub */
    CHECK(count_shown(&d.fake, "Restore all defaults") >= 2);
    Run c = { .port = port_controls_defaults(), .three = 1 };
    c.finish = 1;
    run(&c, KEYS(OPEN_HELP, ESCAPE, 0), PADS(idle()));   /* Esc is the page's Cancel: back at the hub too */
    CHECK(count_shown(&c.fake, "Restore all defaults") >= 2);
}

static void test_the_help_page_rows_are_not_selectable_and_its_keys_are_dimmed(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .restomod = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HELP, DOWN, 0, UP, 0), PADS(idle()));
    const char *const keys[] = { "F1", "F2", "F3", "F5", "F6", "F7", "F8", "F9", "F12", "M", "P", "Esc", FULL_SCREEN_KEY_TEXT };
    for (size_t k = 0; k < sizeof keys / sizeof keys[0]; k++) {
        const Text *w = drawn_as(&r.fake, keys[k]);
        CHECK(w != NULL);
        if (w != NULL) CHECK_EQ_INT(w->style, STYLE_DIMMED);          /* never yellow: nothing here looks editable */
    }
    for (int i = 0; i < r.fake.drawn_count; i++)   /* no label is ever lit: Up and Down move between Done and Cancel only */
        if (strcmp(r.fake.drawn[i].text, "Sound on and off") == 0 || strcmp(r.fake.drawn[i].text, "Pause") == 0) CHECK_EQ_INT(r.fake.drawn[i].style, 0);
    CHECK(shown(&r.fake, "Sound on and off"));
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
}

static void test_the_f7_row_is_in_every_mode_with_its_label_by_mode(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .restomod = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown(&r.fake, "F7") && shown(&r.fake, "Cycle HUDs and dials on and off") && !shown(&r.fake, "Top HUD on and off"));   /* Restomod '26 */
    Run o = { .port = port_controls_defaults(), .three = 1, .hide_look_back = 0, .restomod = 0 };   /* Stock '96 or Restored '96; hide_look_back says nothing of the mode */
    o.finish = 1;
    run(&o, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown(&o.fake, "F7") && shown(&o.fake, "Top HUD on and off") && !shown(&o.fake, "Cycle HUDs and dials on and off"));   /* Stock '96 and Restored '96 */
}

static void test_the_help_page_leaves_out_the_restomod_keys_in_other_modes(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .restomod = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown(&r.fake, "Rear-view mirror") && shown(&r.fake, "Police radar") && shown(&r.fake, "3D render stats"));
    Run o = { .port = port_controls_defaults(), .three = 1, .restomod = 0 };
    o.finish = 1;
    run(&o, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown(&o.fake, "Sound on and off"));
    CHECK(!shown(&o.fake, "Rear-view mirror") && !shown(&o.fake, "Police radar") && !shown(&o.fake, "3D render stats"));
}

/* the keys are right aligned at the value column's edge, as "Default" and "Auto: ..." are, and clear of the labels */
static void test_the_race_keys_are_right_aligned_and_clear_of_the_labels(void)
{
    enum { VALUE_EDGE = 600, GAP = 24 };
    const int saved = char_width;
    char_width = 13;   /* the font's real width is nearer 13 a letter than the tests' 10 */
    for (int mode = 0; mode < 2; mode++) {
        Run r = { .port = port_controls_defaults(), .three = 1, .restomod = mode };
        r.finish = 1;
        run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
        int from = 0;
        for (int i = 0; i < r.fake.drawn_count; i++)
            if (strcmp(r.fake.drawn[i].text, "In-race hotkeys") == 0) from = i;
        int rows = 0;
        for (int i = from; i < r.fake.drawn_count; i++) {
            const Text *k = &r.fake.drawn[i];
            if (k->style != STYLE_DIMMED || (k->kind != PLAIN && k->kind != SMOOTH)) continue;   /* a key; its label is the cream word at the same y (the other kinds keep the last text's style) */
            rows++;
            CHECK_EQ_INT(k->x + (int32_t)strlen(k->text) * char_width, VALUE_EDGE);   /* right aligned */
            for (int j = from; j < r.fake.drawn_count; j++) {
                const Text *w = &r.fake.drawn[j];
                if (w->style == STYLE_DIMMED || w->y != k->y || w->kind == TITLE || w->kind == SUBTITLE) continue;
                CHECK(w->x + (int32_t)strlen(w->text) * char_width + GAP <= k->x);   /* a clear gap between the label and its key */
            }
        }
        CHECK(rows >= 10);
    }
    char_width = saved;
}

static void test_the_help_rows_stay_in_the_band(void)
{
    Run t = { .port = port_controls_defaults(), .three = 1 };
    t.finish = 1;
    run(&t, KEYS(OPEN_HELP, 0), PADS(idle()));
    int from = 0;   /* the hub was drawn first: the page's words start at its header */
    for (int i = 0; i < t.fake.drawn_count; i++)
        if (strcmp(t.fake.drawn[i].text, "In-race hotkeys") == 0) from = i;
    CHECK(from > 0);
    for (int i = from; i < t.fake.drawn_count; i++) {
        const Text *w = &t.fake.drawn[i];
        if (w->kind == TITLE || w->kind == SUBTITLE) continue;
        CHECK(w->y >= BAND_TOP && w->y + 21 <= BAND_BOTTOM);
    }
}

static void test_keyboard_keys_is_one_page_again(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, RIGHT, 0, LEFT, 0), PADS(idle()));
    CHECK(!shown(&r.fake, "< 1/2 >") && !shown(&r.fake, "< 2/2 >"));
    CHECK(!shown(&r.fake, "In-race hotkeys") && !shown(&r.fake, "Sound on and off"));   /* nothing of the race's keys here */
    CHECK(shown(&r.fake, "Steer left"));
}

static void test_f8_is_top_hud_layout_in_every_mode(void)
{
    for (int mode = 0; mode < 2; mode++) {
        Run r = { .port = port_controls_defaults(), .three = 1, .restomod = mode };
        r.finish = 1;
        run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
        CHECK(shown(&r.fake, "F8") && shown(&r.fake, "Top HUD layout") && !shown(&r.fake, "Top row layout"));
    }
}

/* the race's newer keys are on the keyboard hotkeys page: T (Restomod's rev counter) and Alt + Ctrl + 1 to 8 (follow a car) */
static void test_help_lists_t_and_follow_car_keys(void)
{
    for (int mode = 0; mode < 2; mode++) {
        Run r = { .port = port_controls_defaults(), .three = 1, .restomod = mode };
        r.finish = 1;
        run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
        CHECK(shown(&r.fake, "Alt+Ctrl+1 to 8") && shown(&r.fake, "Follow a car"));
        CHECK_EQ_INT(shown(&r.fake, "Rev counter gauge on and off") && shown(&r.fake, "T"), mode);   /* Restomod only: the key does nothing elsewhere */
        CHECK_EQ_INT(shown(&r.fake, "Ghost car on and off") && shown(&r.fake, "G"), mode);     /* the time trial's ghost, Restomod only too */
        const Text *last = drawn_as(&r.fake, "Race menu");
        CHECK(last != NULL && last->y <= 424);              /* the last row ends above DONE and CANCEL (their art from y 440) */
    }
}

/* the hotkey buttons page has a row for the rev counter, its Defaults after it */
static void test_the_hotkey_page_has_the_rev_counter_row(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HOTKEYS, 0), PADS(idle()));
    CHECK(shown(&r.fake, "Rev counter gauge"));
    /* the page's words keep to the band, from its heading down: higher, the heading is under the title "Controls Setup" */
    const Text *head = NULL, *defaults = drawn_as(&r.fake, "Defaults");
    for (int i = 0; i < r.fake.drawn_count; i++)   /* drawn_as leaves headers out */
        if (r.fake.drawn[i].kind == HEADER && strcmp(r.fake.drawn[i].text, "In-race hotkeys") == 0) head = &r.fake.drawn[i];
    CHECK(head != NULL && defaults != NULL);
    if (head != NULL && defaults != NULL) {
        CHECK(head->y >= BAND_TOP);
        CHECK(defaults->y + 21 <= BAND_BOTTOM);
    }
}

/* one blank row before Defaults on Keyboard keys, as the hub has before Restore all defaults (the extra gap is not the rows' pitch) */
static void test_keyboard_keys_has_a_gap_before_defaults(void)
{
    for (int hide = 0; hide < 2; hide++) {
        Run r = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        r.finish = 1;
        run(&r, KEYS(OPEN_KEYBOARD, 0), PADS(idle()));
        const Text *last = drawn_as(&r.fake, hide ? "Nitro" : "Look back"), *defaults = drawn_as(&r.fake, "Defaults");
        CHECK(last != NULL && defaults != NULL);
        if (last != NULL && defaults != NULL) {
            CHECK(defaults->y - last->y >= 21 + 10);          /* more than a row apart: the blank row */
            CHECK(defaults->y + 21 <= BAND_BOTTOM);          /* and still inside the page's band */
        }
    }
}

/* the pointer over Keyboard keys' Defaults row, or Down onto it, lights Defaults and not Done: the row's band is inside the band Done takes (y 405 on), and Done won the pointer. Enter on it
 * restores the keys and stays on the page */
static void test_defaults_on_the_keyboard_page_is_not_done(void)
{
    for (int hide = 0; hide < 2; hide++) {
        Run probe = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        probe.finish = 1;
        run(&probe, KEYS(OPEN_KEYBOARD, 0), PADS(idle()));
        const Text *defaults = drawn_as(&probe.fake, "Defaults");
        CHECK(defaults != NULL);
        if (defaults == NULL) continue;
        /* the mouse rests on the row */
        Run m = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        m.finish = 1;
        m.fake.track_pointer = 1, m.fake.fixed_pointer = 1, m.fake.px = 200, m.fake.py = defaults->y + 17;   /* the row's lower part: its band reaches y + 19, and Done's starts at 405 */
        run(&m, KEYS(OPEN_KEYBOARD, 0, 0, 0), PADS(idle()));
        CHECK(m.fake.defaults_lit);
        CHECK(!m.fake.done_lit);
        /* Down walks onto it (the pointer follows the selection) */
        Run d = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        d.finish = 1;
        d.fake.track_pointer = 1;
        const int rows = PKEY_COUNT - hide;
        int keys[64], n = 0;
        keys[n++] = ENTER, keys[n++] = 0;   /* open the keyboard's Assignments, the first row */
        for (int i = 0; i < rows; i++) keys[n++] = DOWN, keys[n++] = 0;
        run(&d, keys, n, PADS(idle()));
        CHECK(d.fake.defaults_lit);
        CHECK(!d.fake.done_lit);
        /* Enter there restores the keys, and the page stays: it is not Done */
        d.port.key[PKEY_NITRO] = 'Q', d.port.keys_custom = 1;
        keys[n++] = ENTER, keys[n++] = 0;
        d.fake.key_next = 0, d.fake.pad_next = 0;   /* the script again, from its start */
        run(&d, keys, n, PADS(idle()));
        CHECK(d.fake.in_page);
        CHECK(d.port.key[PKEY_NITRO] != 'Q');
    }
}

/* a page opens and closes through black, as the other menus' screens do: the screen's own opening, then one fade out and in for each change of page (the hub, a page, the hub...), and none
 * for a change inside a page */
static void test_the_pages_fade_through_black(void)
{
    Run hub = { .port = port_controls_defaults(), .three = 1 };
    hub.finish = 1;
    run(&hub, KEYS(DOWN, 0, DOWN, 0, UP, 0), PADS(idle()));
    CHECK_EQ_INT(hub.fake.fades_out, 1);   /* the opening only: a move on the hub does not fade */
    CHECK_EQ_INT(hub.fake.fades_in, 1);
    Run in = { .port = port_controls_defaults(), .three = 1 };
    in.finish = 1;
    run(&in, KEYS(OPEN_KEYBOARD, DOWN, 0, DOWN, 0), PADS(idle()));
    CHECK_EQ_INT(in.fake.fades_out, 2);    /* the opening and the page; the rows inside the page do not fade */
    CHECK_EQ_INT(in.fake.fades_in, 2);
    Run back = { .port = port_controls_defaults(), .three = 1 };
    back.finish = 1;
    run(&back, KEYS(OPEN_KEYBOARD, ESCAPE, 0), PADS(idle()));
    CHECK_EQ_INT(back.fake.fades_out, 3);  /* and back to the hub */
    CHECK_EQ_INT(back.fake.fades_in, 3);
    Run help = { .port = port_controls_defaults(), .three = 1 };
    help.finish = 1;
    run(&help, KEYS(OPEN_HELP, ENTER, 0), PADS(idle()));   /* Keyboard hotkeys, then its Done */
    CHECK_EQ_INT(help.fake.fades_out, 3);
}

/* Test is a row: four Downs from the first row land on it, and with the focus there a controller's accept and cancel (Enter and Escape with a pad button held) change nothing and do not leave, so every
 * button can be tried; the keyboard's own Escape still leaves, and Enter there opens nothing */
static void test_the_test_row_takes_the_focus_and_the_pad_buttons_do_nothing_there(void)
{
    Run on = { .port = port_controls_defaults(), .three = 1 };
    on.finish = 1;
    on.fake.hub_pads = 1;
    run(&on, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0), PADS(idle()));
    const Text *test = drawn_as(&on.fake, "Test");
    CHECK(test != NULL && test->style == 1);   /* lit: it has the focus */
    /* a pad button held: its accept (Enter) and cancel (Escape, Space) do nothing on Test, and the screen is still the hub's */
    Run held = { .port = port_controls_defaults(), .three = 1 };
    held.finish = 1;
    held.fake.hub_pads = 1;
    snprintf(held.port.pad_guid, sizeof held.port.pad_guid, "%s", "guid-a");
    run(&held, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, ESCAPE, 0, ' ', 0), PADS(idle(), with_button(0)));
    CHECK_EQ_INT(held.result, CONTROLS_PAGE_DONE);   /* only the end of the script left it (quit), the Escape did not cancel */
    CHECK_EQ_INT(held.fake.chose_calls, 0);
    CHECK(strcmp(held.port.pad_guid, "guid-a") == 0);
    CHECK(!held.fake.in_page);
    /* the same keys with no pad button down: Escape is the keyboard's, and leaves; Enter on Test opens nothing */
    Run kb = { .port = port_controls_defaults(), .three = 1 };
    run(&kb, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ESCAPE), PADS(idle()));
    CHECK_EQ_INT(kb.result, CONTROLS_PAGE_CANCEL);
    Run en = { .port = port_controls_defaults(), .three = 1 };
    en.finish = 1;
    run(&en, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(en.result, CONTROLS_PAGE_DONE);
    CHECK(!en.fake.in_page);
    /* on another row the pad's Escape still cancels, as before */
    Run other = { .port = port_controls_defaults(), .three = 1 };
    other.fake.hub_pads = 1;
    run(&other, KEYS(0, ESCAPE), PADS(idle(), with_button(0)));
    CHECK_EQ_INT(other.result, CONTROLS_PAGE_CANCEL);
}

/* the hub is the same in every mode: Stock '96, Restored '96 and Restomod '26 draw the same words in the same places */
static void test_the_hub_is_the_same_in_every_mode(void)
{
    Run a = { .port = port_controls_defaults(), .three = 1, .restomod = 0 }, b = { .port = port_controls_defaults(), .three = 1, .restomod = 1, .hide_look_back = 1 };
    run(&a, KEYS(ESCAPE), PADS(idle()));
    run(&b, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(a.fake.drawn_count, b.fake.drawn_count);
    for (int i = 0; i < a.fake.drawn_count && i < b.fake.drawn_count; i++) {
        CHECK(strcmp(a.fake.drawn[i].text, b.fake.drawn[i].text) == 0);
        CHECK(a.fake.drawn[i].x == b.fake.drawn[i].x && a.fake.drawn[i].y == b.fake.drawn[i].y && a.fake.drawn[i].style == b.fake.drawn[i].style);
    }
}

/* the hub's triangles sit on the text of their rows: the middle of a triangle is the middle of the letters (graver18's capitals are y 5..21 of the line, middle 13) */
static void test_the_triangles_are_level_with_their_rows(void)
{
    enum { LETTERS_MIDDLE = 13 };
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    const char *const rows[] = { "Assignments", "Hotkeys", "Assignments", "Tuning", "Hotkeys" };   /* from the top */
    int above = 0;
    CHECK_EQ_INT(r.fake.arrows, 5);
    for (int i = 0; i < 5 && i < r.fake.arrows; i++) {
        const Text *w = row_between(&r.fake, rows[i], above, 420);
        CHECK(w != NULL);
        if (w == NULL) return;
        above = w->y;
        CHECK_EQ_INT(r.fake.arrow_y[i] + r.fake.arrow_h[i] / 2, w->y + LETTERS_MIDDLE);
    }
}

/* the tuning page's Defaults: a blank row before it, more than the group's gap alone */
/* pad-only play, slice 3: the hotkey buttons page, a row for each in-race hotkey with no default button */
static void test_the_hotkey_page_binds_a_hotkey_and_the_hub_says_changed(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HOTKEYS, DOWN, 0, ENTER, 0, 0), PADS(idle(), idle(), with_button(7)));   /* the second row, Police radar: a button pressed */
    CHECK_EQ_INT(r.port.bind[ACT_RADAR][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.bind[ACT_RADAR][0].index, 7);
    CHECK_EQ_INT(r.port.bind[ACT_MIRROR][0].kind, SRC_NONE);
    CHECK_EQ_INT(r.port.custom, 1);
    CHECK(shown(&r.fake, "Rear-view mirror") && shown(&r.fake, "Police radar") && shown(&r.fake, "Dash map") && shown(&r.fake, "In-race hotkeys"));
    CHECK(shown(&r.fake, "Pause") && shown(&r.fake, "Race menu"));   /* the race's keys, not the car's */
    Run h = { .port = port_controls_defaults(), .three = 1 };
    h.port.bind[ACT_REPLAY][0] = (ControlSource){ SRC_BUTTON, 7, 0, 0 }, h.port.custom = 1;
    run(&h, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&h.fake, "Changed"), 1);   /* the hotkey buttons only: Controller buttons stay Default */
    CHECK_EQ_INT(count_shown(&h.fake, "Default"), 4);
}

static void test_the_hotkey_page_defaults_and_cancel(void)
{
    Run d = { .port = port_controls_defaults(), .three = 1 };
    d.finish = 1;
    d.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
    d.port.bind[ACT_DASH_MAP][0] = (ControlSource){ SRC_BUTTON, 7, 0, 0 }, d.port.custom = 1;
    int keys[80], n = 0;
    for (int i = 0; i < 7; i++) keys[n++] = DOWN, keys[n++] = 0;
    keys[n++] = ENTER, keys[n++] = 0;
    for (int i = 0; i < ACT_MENU_ACCEPT - ACT_MIRROR + 2; i++) keys[n++] = DOWN, keys[n++] = 0;   /* Pause and Race menu are here too */
    keys[n++] = ENTER, keys[n++] = 0;   /* Defaults, the row after the hotkeys */
    run(&d, keys, n, PADS(idle()));
    CHECK_EQ_INT(d.port.bind[ACT_DASH_MAP][0].kind, SRC_NONE);
    CHECK_EQ_INT(d.port.bind[ACT_GAS][0].kind, SRC_BUTTON);   /* the driving buttons are the other page's */
    CHECK_EQ_INT(d.port.custom, 1);
    Run c = { .port = port_controls_defaults(), .three = 1 };
    c.finish = 1;
    run(&c, KEYS(OPEN_HOTKEYS, ENTER, 0, 0, DONE_ROW, HUB_DONE_FROM_HOTKEYS), PADS(idle(), idle(), with_button(7)));
    CHECK_EQ_INT(c.port.bind[ACT_MIRROR][0].index, 7);   /* Done keeps it */
    Run x = { .port = port_controls_defaults(), .three = 1 };
    x.finish = 1;
    run(&x, KEYS(OPEN_HOTKEYS, ENTER, 0, 0, CANCEL_ROW, HUB_DONE_FROM_HOTKEYS), PADS(idle(), idle(), with_button(7)));
    CHECK_EQ_INT(x.port.bind[ACT_MIRROR][0].kind, SRC_NONE);   /* Cancel puts it back */
}

static void test_the_hotkey_rows_stay_in_their_band(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HOTKEYS, 0), PADS(idle()));
    const Text *const first = drawn_as(&r.fake, "Rear-view mirror"), *const last = drawn_as(&r.fake, "Rev counter gauge"), *const defaults = drawn_as(&r.fake, "Defaults");
    CHECK(first != NULL && last != NULL && defaults != NULL);
    if (first != NULL && last != NULL && defaults != NULL) CHECK(first->y >= 100 && last->y > first->y && defaults->y > last->y && defaults->y + 21 <= 430);
}

static void test_the_tuning_page_has_a_gap_before_defaults(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, 0), PADS(idle()));
    const Text *last = drawn_as(&r.fake, "Speed sensitivity (gamepad)"), *defaults = drawn_as(&r.fake, "Defaults");
    CHECK(last != NULL && defaults != NULL);
    if (last != NULL && defaults != NULL) {
        CHECK(defaults->y - last->y >= 28 + 8 + 10);   /* the pitch, the group's gap and the blank row */
        CHECK(defaults->y + 21 <= BAND_BOTTOM);
    }
}

/* Controller buttons has its own Defaults row after the actions, a blank row's worth below the last one and inside the band; the pointer on it lights it and not Done (as the keyboard's:
 * its band is inside the one Done takes). Enter on it puts the bindings back, and only them: the tuning, the keyboard's keys and the device stay as they are. The page stays */
static void test_controller_buttons_has_a_defaults_row(void)
{
    for (int hide = 0; hide < 2; hide++) {
        Run probe = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        probe.finish = 1;
        run(&probe, KEYS(OPEN_BUTTONS, 0), PADS(idle()));
        const Text *last = drawn_as(&probe.fake, hide ? "Nitro" : "Look back"), *defaults = drawn_as(&probe.fake, "Defaults");
        CHECK(last != NULL && defaults != NULL);
        if (last == NULL || defaults == NULL) continue;
        CHECK(defaults->y - last->y >= 21 + 10);   /* more than a row apart: the blank row */
        CHECK(defaults->y + 21 <= BAND_BOTTOM);
        Run m = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        m.finish = 1;
        m.fake.track_pointer = 1, m.fake.fixed_pointer = 1, m.fake.px = 200, m.fake.py = defaults->y + 17;
        run(&m, KEYS(OPEN_BUTTONS, 0, 0, 0), PADS(idle()));
        CHECK(m.fake.defaults_lit);
        CHECK(!m.fake.done_lit);
        /* Down from the first action reaches it, and Enter restores the bindings alone */
        Run d = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        d.finish = 1;
        d.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
        d.port.deadzone = 20, d.port.keys_custom = 1, d.port.key[PKEY_LEFT] = SC_Q, d.port.custom = 1;
        snprintf(d.port.pad_guid, sizeof d.port.pad_guid, "AA");
        int keys[80], n = 0;
        const int rows = ACT_MIRROR - 3 - hide;   /* not Analog steering, Pause or Race menu */
        for (int i = 0; i < 5; i++) keys[n++] = DOWN, keys[n++] = 0;   /* the hub's Buttons row, with Device type, Test and Keyboard hotkeys before it */
        keys[n++] = ENTER, keys[n++] = 0;
        for (int i = 0; i < rows; i++) keys[n++] = DOWN, keys[n++] = 0;
        keys[n++] = ENTER, keys[n++] = 0;
        run(&d, keys, n, PADS(idle()));
        CHECK(d.fake.in_page);
        CHECK_EQ_INT(d.port.bind[ACT_GAS][0].kind, SRC_AXIS_POS);   /* the default gas again */
        CHECK_EQ_INT(d.port.deadzone, 20);
        CHECK_EQ_INT(d.port.keys_custom, 1);
        CHECK_EQ_INT(d.port.key[PKEY_LEFT], SC_Q);
        CHECK(strcmp(d.port.pad_guid, "AA") == 0);
        CHECK_EQ_INT(d.port.custom, 1);   /* the tuning is still the player's */
        /* with the tuning at its defaults too, nothing of the player's is left */
        Run c = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        c.finish = 1;
        c.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
        c.port.custom = 1;
        run(&c, keys, n, PADS(idle()));
        CHECK_EQ_INT(c.port.bind[ACT_GAS][0].kind, SRC_AXIS_POS);
        CHECK_EQ_INT(c.port.custom, 0);
    }
}

/* a wheel turned a few degrees from the centre moves the input bar in proportion: the bar reads the wheel's fine steering, not the car's 33 steps (which left it at 0 until the turn
 * caught the first step and then jumped) */
static void test_a_small_wheel_turn_moves_the_steering_bar_in_proportion(void)
{
    PortControls c = port_controls_defaults();
    RawPad w = idle_wheel();
    w.wheel_turn = 360;   /* the wheel's own turn is the player's rotation: the whole axis is the full steer */
    for (int i = 0; i < 4; i++) {
        static const int PERCENT[4] = { 2, 4, 8, 20 };
        w.axis[0] = (int16_t)(32767 * PERCENT[i] / 100);
        const int right = controls_plus_bar(&c, &w, BAR_STEER);
        CHECK(right >= PERCENT[i] - 1 && right <= PERCENT[i] + 1);
        w.axis[0] = (int16_t)(-32768 * PERCENT[i] / 100);
        const int left = controls_plus_bar(&c, &w, BAR_STEER);
        CHECK(left <= -(PERCENT[i] - 1) && left >= -(PERCENT[i] + 1));
    }
}

int controls_plus_help_tests(int *checks)
{
    test_a_small_wheel_turn_moves_the_steering_bar_in_proportion();
    test_the_hub_has_keyboard_hotkeys_after_keyboard_keys_and_a_fixed_line();
    test_the_feedback_page_has_force_and_rumble();
    test_the_feedback_page_warns_of_forces_past_the_top();
    test_the_feedback_page_has_road_and_impacts();
    test_the_feedback_page_inverts_a_wheels_forces();
    test_a_wheels_feedback_page_has_the_force_rows();
    test_the_tuning_page_no_longer_lists_force();
    test_each_pedal_has_its_curve();
    test_the_pedals_page_has_dead_zone_and_end_stop();
    test_keys_in_a_race_opens_the_help_page_and_done_goes_back();
    test_the_help_page_rows_are_not_selectable_and_its_keys_are_dimmed();
    test_the_f7_row_is_in_every_mode_with_its_label_by_mode();
    test_the_help_page_leaves_out_the_restomod_keys_in_other_modes();
    test_the_race_keys_are_right_aligned_and_clear_of_the_labels();
    test_the_help_rows_stay_in_the_band();
    test_keyboard_keys_is_one_page_again();
    test_f8_is_top_hud_layout_in_every_mode();
    test_keyboard_keys_has_a_gap_before_defaults();
    test_the_hub_is_the_same_in_every_mode();
    test_the_triangles_are_level_with_their_rows();
    test_the_tuning_page_has_a_gap_before_defaults();
    test_controller_buttons_has_a_defaults_row();
    test_the_hotkey_page_binds_a_hotkey_and_the_hub_says_changed();
    test_the_hotkey_page_defaults_and_cancel();
    test_the_hotkey_rows_stay_in_their_band();
    test_help_lists_t_and_follow_car_keys();
    test_the_hotkey_page_has_the_rev_counter_row();
    test_defaults_on_the_keyboard_page_is_not_done();
    test_the_pages_fade_through_black();
    test_the_test_row_takes_the_focus_and_the_pad_buttons_do_nothing_there();
    *checks += test_checks;
    return test_failures;
}
