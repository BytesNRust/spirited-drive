/* The controls screen's port pages (controls_plus.c): how the pages are drawn, the tuning pages' bars and the feedback test. */
#include "controls_plus_fake.h"

/* the pages are drawn over the clean configuration background, with the title and the group headers as the other
 * configuration screens draw theirs: no black panel and no red frame, and no key hint under the rows */
static void test_no_panel_and_no_key_hint(void)
{
    Run r = { .port = port_controls_defaults() };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(r.fake.panels, 0);
    CHECK(!shown(&r.fake, "Enter: set   Insert: add   Delete: clear"));
    /* room under each separator of the hub */
    CHECK_EQ_INT(y_of_word(&r.fake, "Assignments", SMOOTH) > 0, 1);
    CHECK_EQ_INT(y_of_word(&r.fake, "Device", SMOOTH) - y_of_word(&r.fake, "Controller", HEADER), 21);
}

static int panels_of(const Fake *f, int style)
{
    int n = 0;
    for (int i = 0; i < f->panels && i < 64; i++) n += f->panel[i].style == style;
    return n;
}

/* with no pad to read, the bars are drawn as they are with one at rest: empty, no red fill, no focus frame */
static void test_the_bars_are_drawn_empty_without_a_pad(void)
{
    for (int pedals = 0; pedals < 2; pedals++) {
        Run with = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
        Run without = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
        with.finish = without.finish = 1;
        if (pedals) {
            run(&with, KEYS(OPEN_PEDALS, 0), PADS(idle()));
            run(&without, KEYS(OPEN_TUNING_BARS, UP, 0, RIGHT, 0, ENTER, 0), NULL, 0);
            CHECK(shown(&without.fake, "Throttle"));
            CHECK(shown(&without.fake, "Brake"));
        } else {
            run(&with, KEYS(OPEN_TUNING, 0), PADS(idle()));
            run(&without, KEYS(OPEN_TUNING, 0), NULL, 0);
            CHECK(shown(&without.fake, "Steering"));
        }
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_SLIDER), 1 + pedals);
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_SLIDER), panels_of(&with.fake, PANEL_SLIDER));
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_OUTLINE), 1 + pedals);
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_MARK), panels_of(&with.fake, PANEL_MARK));
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_FILL), 0);
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_FOCUS), 0);
    }
}

/* the tuning page shows a slider for each bar (as tall as the Audio screen's), with its ends, steering's centre marked, and a solid fill over it where the pad is
 * moved (a darkened fill could not be seen on the dark track) */
static void test_the_tuning_page_draws_the_bars_with_a_pad(void)
{
    Run r = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, 0), PADS(idle()));
    CHECK_EQ_INT(panels_of(&r.fake, PANEL_SLIDER), 1);
    CHECK_EQ_INT(panels_of(&r.fake, PANEL_FILL), 0);   /* nothing is pressed */
    CHECK_EQ_INT(panels_of(&r.fake, PANEL_MARK), 1);   /* steering's centre */
    CHECK(shown(&r.fake, "Steering"));
    for (int i = 0; i < r.fake.panels && i < 64; i++)
        if (r.fake.panel[i].style == PANEL_SLIDER) CHECK(r.fake.panel[i].y1 - r.fake.panel[i].y0 >= 22 && r.fake.panel[i].y1 <= 440);
    Run m = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    m.finish = 1;
    run(&m, KEYS(OPEN_PEDALS, 0, 0), PADS(idle(), with_axis(5, 32767)));
    int full = 0;
    for (int i = 0; i < m.fake.panels && i < 64; i++)
        if (m.fake.panel[i].style == PANEL_FILL) full = m.fake.panel[i].x1 - m.fake.panel[i].x0;
    CHECK(full >= 270);   /* the throttle's fill, the whole inside of the 290 wide slider */
}

/* Controller tuning is three pages with the page number between Done and Cancel */
static void test_the_tuning_has_three_pages(void)
{
    Run a = { .port = port_controls_defaults() };
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING, 0), PADS(idle()));
    CHECK(shown(&a.fake, "Speed sensitivity (gamepad)"));
    CHECK(shown(&a.fake, "Steering curve"));
    CHECK(shown(&a.fake, "Auto (Original)"));
    CHECK(!shown(&a.fake, "Gas dead zone"));
    Run b = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    b.finish = 1;
    run(&b, KEYS(OPEN_PEDALS, 0), PADS(idle()));
    CHECK(shown(&b.fake, "Gas dead zone"));
    CHECK(shown(&b.fake, "Brake end stop"));
    CHECK_EQ_INT(panels_of(&b.fake, PANEL_SLIDER), 2);
    Run c = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    c.finish = 1;
    run(&c, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&c.fake, "Force feedback"));
    CHECK(shown(&c.fake, "Test"));
    CHECK(!shown(&c.fake, "Test feedback"));
    CHECK_EQ_INT(panels_of(&c.fake, PANEL_TRACK), 0);
    Run d = { .port = port_controls_defaults() };
    d.finish = 1;
    run(&d, KEYS(OPEN_TUNING_BARS, NEXT_PAGE, ENTER, 0, ENTER, 0, 0), PADS(idle()));   /* round again */
    CHECK(shown(&d.fake, "Steering curve"));
}

/* one visit: Cancel puts back what any of the three pages changed, Done keeps it */
static void test_the_three_tuning_pages_are_one_visit(void)
{
    Run a = { .port = port_controls_defaults() };
    run(&a, KEYS(OPEN_PEDALS, RIGHT, 0, UP, 0, RIGHT, 0, ENTER, 0, DOWN, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(a.port.pedal[PEDAL_GAS].deadzone, 5);
    CHECK_EQ_INT(a.port.ffb_strength, 25);
    Run b = { .port = port_controls_defaults() };
    run(&b, KEYS(OPEN_PEDALS, RIGHT, 0, UP, 0, RIGHT, 0, RIGHT, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* Up is Done, Right the page number, Right Cancel */
    CHECK_EQ_INT(b.port.pedal[PEDAL_GAS].deadzone, 0);
}

/* the page opens on its bars, the test area: a gamepad's stick moves the bar and nothing else; the D-pad leaves it */
static void test_the_stick_moves_nothing_on_the_bars(void)
{
    Run a = { .port = port_controls_defaults() };
    run(&a, KEYS(OPEN_TUNING_BARS, DOWN, 0, RIGHT, 0, ESCAPE, 0, HUB_DONE_FROM_TUNING), PADS(idle(), with_axis(0, 32767)));
    CHECK_EQ_INT(a.port.deadzone, 0);   /* the stick's Down stayed on the bar: its Right changed no row */
}

/* a feedback row's Enter tries that row's effect alone, at the value on the screen; the value stays */
static void try_row(Run *a, int row, RawPad pad)
{
    int keys[64] = { OPEN_FEEDBACK };
    const int open = (int)(sizeof((const int[]){ OPEN_FEEDBACK }) / sizeof(int));
    int n = open;
    for (int i = 0; i < row; i++) keys[n++] = DOWN, keys[n++] = 0;
    keys[n++] = ENTER, keys[n++] = 0, keys[n++] = 0;
    a->finish = 1;
    run(a, keys, n, &pad, 1);
}

static void test_each_feedback_row_tries_its_own_effect(void)
{
    RawPad wheel = idle();
    wheel.wheel = 1;
    /* the steps (drive_joy_forces_test's), ending with 2: Force and Steering push both ways; -1: nothing to try on that device */
    static const int WHEEL[8][3] = { { 0, 1, 2 }, { 0, 1, 2 }, { 3, 2, -1 }, { 4, 2, -1 }, { 5, 2, -1 }, { 6, 2, -1 }, { -1, -1, -1 }, { 7, 2, -1 } };
    static const int PAD[8][3] = { { 0, 1, 2 }, { -1, -1, -1 }, { -1, -1, -1 }, { -1, -1, -1 }, { 5, 2, -1 }, { 6, 2, -1 }, { 0, 1, 2 }, { -1, -1, -1 } };   /* Road effects shakes a pad too */
    for (int dev = 0; dev < 2; dev++)
        for (int row = 0; row < 8; row++) {
            const int (*want)[3] = dev == 0 ? WHEEL : PAD;
            Run a = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };   /* drawn[] is short for a long script */
            try_row(&a, row, dev == 0 ? wheel : idle());
            int count = 0;
            while (count < 3 && want[row][count] >= 0) count++;
            CHECK_EQ_INT(a.fake.nforces, count);
            for (int i = 0; i < count && i < a.fake.nforces; i++) CHECK_EQ_INT(a.fake.forces[i], want[row][i]);
            CHECK_EQ_INT(shown(&a.fake, "Wheel only"), dev == 1 && count == 0);
            CHECK_EQ_INT(shown(&a.fake, "Gamepad only"), dev == 0 && count == 0);
            const PortControls d = port_controls_defaults();
            CHECK(a.port.ffb_strength == d.ffb_strength && a.port.ffb_slip == d.ffb_slip && a.port.ffb_impacts == d.ffb_impacts);
        }
}

static void test_the_feedback_test_uses_the_screen_s_value(void)
{
    Run a = { .port = port_controls_defaults() };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, RIGHT, 0, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(a.fake.nforces, 3);
    CHECK_EQ_INT(a.fake.forces_ffb, 35);
    CHECK(!shown(&a.fake, "Not supported"));
    Run b = { .port = port_controls_defaults() };
    b.finish = 1;
    b.fake.forces_none = 1;
    run(&b, KEYS(OPEN_FEEDBACK, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(b.fake.nforces, 1);
    CHECK(shown(&b.fake, "Not supported"));
}

/* the mouse: a click on "Test" tries the row, a click elsewhere on it steps its value */
static void test_the_mouse_tries_a_row_on_its_test_word(void)
{
    const int open = (int)(sizeof((const int[]){ OPEN_FEEDBACK }) / sizeof(int));
    Run a = { .port = port_controls_defaults(), .fake = { .track_pointer = 1, .click_at = open, .click_x = 480 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, 0, 0, 0), PADS(idle()));
    CHECK_EQ_INT(a.fake.nforces, 3);
    CHECK_EQ_INT(a.port.ffb_strength, port_controls_defaults().ffb_strength);
    Run b = { .port = port_controls_defaults(), .fake = { .track_pointer = 1, .click_at = open, .click_x = 100 } };
    b.finish = 1;
    run(&b, KEYS(OPEN_FEEDBACK, 0, 0, 0), PADS(idle()));
    CHECK_EQ_INT(b.fake.nforces, 0);
    CHECK_EQ_INT(b.port.ffb_strength, port_controls_defaults().ffb_strength + 5);
}

enum { VALUES_END = 600 };   /* VALUE_RIGHT */
/* the wheel's name as the game sees it, under the title, on the three tuning pages; a long one is cut */
static const Text *drawn_text(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i].text, text) == 0) return &f->drawn[i];
    return NULL;
}

static void test_the_tuning_pages_name_the_device_under_the_title(void)
{
    static const int PAGES_KEYS[3][40] = { { OPEN_TUNING, 0 }, { OPEN_PEDALS, 0 }, { OPEN_FEEDBACK, 0 } };
    static const int COUNT[3] = { sizeof((const int[]){ OPEN_TUNING, 0 }) / sizeof(int), sizeof((const int[]){ OPEN_PEDALS, 0 }) / sizeof(int), sizeof((const int[]){ OPEN_FEEDBACK, 0 }) / sizeof(int) };
    static const char *const HEADER_OF[3] = { "Steering", "Pedals", "Feedback" };
    for (int page = 0; page < 3; page++) {
        Run a = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
        a.fake.ndevs = 1;
        a.fake.devs[0].in_use = 1;
        snprintf(a.fake.devs[0].name, sizeof a.fake.devs[0].name, "Logitech Driving Force Pro");
        a.finish = 1;
        const RawPad pad = idle();
        run(&a, PAGES_KEYS[page], COUNT[page], &pad, 1);
        const Text *const name = drawn_text(&a.fake, "Game controller: Logitech Driving Force Pro");
        const Text *const header = drawn_text(&a.fake, HEADER_OF[page]);
        CHECK(name != NULL && header != NULL);
        if (name != NULL && header != NULL) {
            CHECK_EQ_INT(name->kind, NOTE);           /* the small shaded letters */
            CHECK_EQ_INT(name->x, 8);                 /* the title's left edge */
            CHECK(name->y >= 84);                     /* air under the title's letters (to y 83) */
            CHECK(header->y >= name->y + 22);         /* and before the section's separator */
        }
        CHECK(!shown_as(&a.fake, "Game controller", SUBTITLE));   /* the label is on the name's line */
    }
    Run b = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
    b.fake.ndevs = 1;
    b.fake.devs[0].in_use = 1;
    snprintf(b.fake.devs[0].name, sizeof b.fake.devs[0].name, "Logitech G923 Racing Wheel for PlayStation and PC");
    b.finish = 1;
    run(&b, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&b.fake, "Game controller: Logitech G923 Racing Wheel for PlayStation and PC"));   /* small: it fits whole */
    Run c = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
    c.fake.ndevs = 1;
    c.fake.devs[0].in_use = 1;
    snprintf(c.fake.devs[0].name, sizeof c.fake.devs[0].name, "A wheel whose maker put far too many words into the name of the device here");
    c.finish = 1;
    char_width = 14;
    run(&c, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    const Text *cut = NULL;
    for (int i = 0; i < c.fake.drawn_count; i++)
        if (strncmp(c.fake.drawn[i].text, "Game controller: A wheel", 24) == 0) cut = &c.fake.drawn[i];
    CHECK(cut != NULL);
    if (cut != NULL) {   /* cut with "...", inside the rows' right edge at the note's three fifths */
        const size_t n = strlen(cut->text);
        CHECK(n > 16 && strcmp(cut->text + n - 3, "...") == 0);
        CHECK(8 + f_text_width(NULL, cut->text) * 3 / 5 <= 600);
    }
    char_width = 10;
}

/* each row: the percentage first, its "Test" to the right of it; the values' column and the words stay apart and on screen */
static void test_the_test_word_follows_the_values(void)
{
    Run a = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
    a.finish = 1;
    a.port.ffb_road = 200;
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    int words = 0;
    for (int i = 0; i < a.fake.drawn_count; i++) {
        if (strcmp(a.fake.drawn[i].text, "Test") != 0) continue;
        words++;
        CHECK(a.fake.drawn[i].x + 4 * 10 <= VALUES_END);
        for (int k = 0; k < a.fake.drawn_count; k++) {
            const Text *const t = &a.fake.drawn[k];
            if (t->y == a.fake.drawn[i].y && strchr(t->text, '%') != NULL) CHECK(t->x + (int32_t)strlen(t->text) * 10 < a.fake.drawn[i].x);
        }
    }
    CHECK_EQ_INT(words, 8);
    CHECK(shown(&a.fake, "Weight when slow"));
    CHECK(shown(&a.fake, "Minimum force"));
}

/* Defaults apart from the settings, a blank row below them; no Copy settings: a device's file is what is shared */
static void test_defaults_is_its_own_block(void)
{
    Run a = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    const Text *const last = drawn_text(&a.fake, "Minimum force"), *const defaults = drawn_text(&a.fake, "Defaults");
    CHECK(last != NULL && defaults != NULL);
    if (last == NULL || defaults == NULL) return;
    CHECK(!shown(&a.fake, "Copy settings"));
    CHECK(defaults->y - last->y >= 2 * 22);
    CHECK(defaults->y + 21 <= 430);
}

/* after the test the screen stays: its pushes' deadline is not the screen's idle one */
static void test_the_screen_stays_after_the_feedback_test(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, ENTER, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, 0), PADS(idle()));
    CHECK_EQ_INT(a.fake.nforces, 3);
    CHECK_EQ_INT(a.port.ffb_impacts, port_controls_defaults().ffb_impacts - 5);
}

/* the same when a capture waited in vain */
static void test_the_screen_stays_after_a_capture_timed_out(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .capture_times_out = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_KEYBOARD, ENTER, 0, DOWN, 0, DOWN, 0), PADS(idle()));
    CHECK(a.fake.key_next >= 8);   /* the screen read the keys after the capture */
}

/* Enter on the page indicator, the pointer parked where the keys leave it, goes to the next page; a mouse on the left triangle goes back */
static void test_the_page_indicator_advances(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .track_pointer = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING_BARS, NEXT_PAGE, 0), PADS(idle()));
    CHECK(shown(&a.fake, "Gas dead zone"));
    const int walked = (int)(sizeof((const int[]){ OPEN_TUNING_BARS }) / sizeof(int));
    for (int side = 0; side < 2; side++) {
        Run m = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .track_pointer = 1, .fixed_pointer = 1, .rest_from = walked, .px = side ? 345 : 290, .py = 450 } };
        m.finish = 1;
        run(&m, KEYS(OPEN_TUNING_BARS, ENTER, 0, 0), PADS(idle()));
        CHECK(shown(&m.fake, side ? "Gas dead zone" : "Force feedback"));
    }
}

/* the mouse going from one triangle of the page indicator to the other lights the one it is on: the row stays, the picture does not */
static void test_each_page_triangle_lights_under_the_mouse(void)
{
    const int walked = (int)(sizeof((const int[]){ OPEN_TUNING_BARS }) / sizeof(int));
    for (int from = 0; from < 2; from++) {
        Run m = { .port = port_controls_defaults(), .fake = { .track_pointer = 1, .fixed_pointer = 1, .rest_from = walked, .px = from ? 345 : 290, .py = 450,
                                                             .move_at = walked + 2, .px_then = from ? 290 : 345 } };
        m.finish = 1;
        run(&m, KEYS(OPEN_TUNING_BARS, 0, 0, 0, 0, 0), PADS(idle()));
        CHECK_EQ_INT(m.fake.arrow_lit[from ? 0 : 1], 1);
        CHECK_EQ_INT(m.fake.arrow_lit[from ? 1 : 0], 0);
    }
}

/* the end stop keeps at least 10 above the dead zone: a dead zone at the end stop is on or off */
static void test_the_end_stop_stays_above_the_dead_zone(void)
{
    static const struct { int dead, end; } PAIR[] = { { TUNE_DEADZONE, TUNE_ENDSTOP }, { TUNE_GAS_DEADZONE, TUNE_GAS_ENDSTOP }, { TUNE_BRAKE_DEADZONE, TUNE_BRAKE_ENDSTOP } };
    for (int k = 0; k < 3; k++) {
        PortControls c = port_controls_defaults();
        int *dead = k == 0 ? &c.deadzone : &c.pedal[k - 1].deadzone, *end = k == 0 ? &c.endstop : &c.pedal[k - 1].endstop;
        for (int i = 0; i < 20; i++) controls_plus_tune(&c, PAIR[k].dead, 1);
        for (int i = 0; i < 20; i++) controls_plus_tune(&c, PAIR[k].end, -1);
        CHECK_EQ_INT(*dead, 50);
        CHECK_EQ_INT(*end, 60);
        *dead = 0, *end = 50;
        for (int i = 0; i < 20; i++) controls_plus_tune(&c, PAIR[k].dead, 1);
        CHECK_EQ_INT(*dead, 40);
    }
    Run a = { .port = port_controls_defaults() };   /* Enter on the end stop wraps to its floor */
    a.port.deadzone = 50;
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(a.port.endstop, 60);
}

/* the bars show the pedal's or stick's own travel, the dead zone shaded and the end stop marked, with what the game reads in words */
static void test_the_bars_show_travel_dead_zone_and_end_stop(void)
{
    PortControls c = port_controls_defaults();
    c.deadzone = 20, c.endstop = 50, c.curve = CURVE_SOFT;
    RawPad half = with_axis(0, 16384);
    CHECK_EQ_INT(controls_plus_travel(&c, &half, BAR_STEER), 50);
    CHECK(controls_plus_bar(&c, &half, BAR_STEER) != 50);
    Run a = { .port = c, .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING, 0, 0), PADS(idle(), half));
    CHECK_EQ_INT(panels_of(&a.fake, PANEL_DEAD), 1);
    CHECK_EQ_INT(panels_of(&a.fake, PANEL_MARK), 3);   /* the centre and an end stop each way */
    char game[16];
    snprintf(game, sizeof game, "%d%%", controls_plus_bar(&c, &half, BAR_STEER));
    CHECK(shown(&a.fake, game));
    for (int i = 0; i < a.fake.drawn_count; i++) CHECK(strstr(a.fake.drawn[i].text, "game:") == NULL);
}

/* the steering reads -100 at full left, 0 at the centre and 100 at full right */
static void test_full_lock_reads_one_hundred(void)
{
    PortControls c = port_controls_defaults();
    RawPad right = with_axis(0, 32767), left = with_axis(0, -32768), rest = idle();
    CHECK_EQ_INT(controls_plus_bar(&c, &right, BAR_STEER), 100);
    CHECK_EQ_INT(controls_plus_travel(&c, &right, BAR_STEER), 100);
    CHECK_EQ_INT(controls_plus_bar(&c, &left, BAR_STEER), -100);
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_STEER), 0);
    RawPad pressed = with_axis(5, 32767);
    CHECK_EQ_INT(controls_plus_bar(&c, &pressed, BAR_GAS), 100);   /* a trigger to the floor */
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_GAS), 0);
}

/* how far right of its left end (from its centre for the steering) the red fill of a tuning page's one moved slider goes, -1 with no fill */
static int filled_to(const PortControls *c, const char *keys_page, RawPad moved, int from_centre)
{
    Run a = { .port = *c, .fake = { .last_frame = 1 } };
    a.finish = 1;
    if (keys_page == NULL) run(&a, KEYS(OPEN_TUNING, 0, 0), PADS(idle(), moved));
    else run(&a, KEYS(OPEN_PEDALS, 0, 0), PADS(idle(), moved));
    int x0 = -1, x1 = -1, fill = -1;
    for (int i = 0; i < a.fake.panels && i < 64; i++) {
        if (a.fake.panel[i].style == PANEL_SLIDER && x0 < 0) x0 = a.fake.panel[i].x0, x1 = a.fake.panel[i].x1;
        if (a.fake.panel[i].style == PANEL_FILL) fill = i;
    }
    if (fill < 0 || x0 < 0) return -1;
    const int from = from_centre ? (x0 + x1) / 2 : x0, span = from_centre ? (x1 - x0) / 2 : x1 - x0;
    return (a.fake.panel[fill].x1 - from) * 100 / span;   /* percent of the slider */
}

/* the fill follows the pad inside the dead zone, then what the game gets between the dead zone and the end stop, where it stops */
/* the fill follows the pad inside the dead zone, then is what the game gets laid between the dead zone and the end stop */
static void test_the_fill_moves_as_configured_and_stops_at_the_end_stop(void)
{
    PortControls c = port_controls_defaults();
    c.deadzone = 20, c.endstop = 80, c.curve = CURVE_ORIGINAL;
    c.pedal[PEDAL_GAS].deadzone = 20, c.pedal[PEDAL_GAS].endstop = 80;
    CHECK(abs(filled_to(&c, NULL, with_axis(0, 32767), 1) - 80) <= 1);
    CHECK(abs(filled_to(&c, NULL, with_axis(0, 3277), 1) - 10) <= 1);   /* a drift: seen, inside the dead zone */
    CHECK(abs(filled_to(&c, "pedals", with_axis(5, 32767), 0) - 80) <= 1);
    c.sensitivity = 200;
    CHECK(abs(filled_to(&c, NULL, with_axis(0, 16384), 1) - 80) <= 1);   /* half a push is full steer: at the stop */
    for (int sens = 50; sens <= 200; sens += 75)   /* a full push ends on the end stop's mark, whatever the sensitivity and curve */
        for (int curve = CURVE_LINEAR; curve <= CURVE_VERY_SOFT; curve++) {
            c.sensitivity = sens, c.curve = curve;
            CHECK(abs(filled_to(&c, NULL, with_axis(0, 32767), 1) - 80) <= 1);
        }
    c.sensitivity = 100, c.curve = CURVE_ORIGINAL;   /* a part push moves with them */
    const int plain = filled_to(&c, NULL, with_axis(0, 16384), 1);
    c.sensitivity = 50;
    CHECK(filled_to(&c, NULL, with_axis(0, 16384), 1) < plain);
    c.sensitivity = 100, c.curve = CURVE_VERY_SOFT;
    CHECK(filled_to(&c, NULL, with_axis(0, 16384), 1) < plain);
}

/* the two pedals are apart */
static void test_the_pedal_sliders_do_not_touch(void)
{
    Run b = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    b.finish = 1;
    run(&b, KEYS(OPEN_PEDALS, 0), PADS(idle()));
    int frame[2] = { -1, -1 }, n = 0;
    for (int i = 0; i < b.fake.panels && i < 64; i++)
        if (b.fake.panel[i].style == PANEL_OUTLINE && n < 2) frame[n++] = i;
    CHECK_EQ_INT(n, 2);
    if (n == 2) CHECK(b.fake.panel[frame[1]].y0 - b.fake.panel[frame[0]].y1 >= 6);
}

/* each pedal has its own focus: Up from the first row goes to Done, to the brake, then to the throttle */
static void test_each_pedal_slider_has_its_own_focus(void)
{
    int lit_y[2] = { 0, 0 };
    for (int k = 0; k < 2; k++) {
        Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
        a.finish = 1;
        if (k == 0) run(&a, KEYS(OPEN_PEDALS, UP, 0, UP, 0, UP, 0), PADS(idle()));
        else run(&a, KEYS(OPEN_PEDALS, UP, 0, UP, 0), PADS(idle()));
        CHECK_EQ_INT(panels_of(&a.fake, PANEL_FOCUS), 1);
        CHECK_EQ_INT(panels_of(&a.fake, PANEL_OUTLINE), 1);
        for (int i = 0; i < a.fake.panels && i < 64; i++)
            if (a.fake.panel[i].style == PANEL_FOCUS) lit_y[k] = a.fake.panel[i].y0;
    }
    CHECK(lit_y[0] < lit_y[1]);   /* the throttle's is above the brake's */
}


/* the mouse over a pedal's slider gives it the focus, at its top edge and at its bottom one; the pointer the keys park on the bars is on the first */
static void test_the_mouse_reaches_each_pedal_slider(void)
{
    int top[2] = { 0, 0 }, sliders = 0;
    Run look = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .track_pointer = 1 } };
    look.finish = 1;
    run(&look, KEYS(OPEN_PEDALS, UP, 0, UP, 0, UP, 0), PADS(idle()));
    for (int i = 0; i < look.fake.panels && i < 64; i++)
        if (look.fake.panel[i].style == PANEL_SLIDER && sliders < 2) top[sliders++] = look.fake.panel[i].y0;
    CHECK_EQ_INT(sliders, 2);
    CHECK(look.fake.py >= top[0] && look.fake.py < top[0] + 22);
    for (int k = 0; k < 2; k++)
        for (int edge = 0; edge < 2; edge++) {
            const int walked = (int)(sizeof((const int[]){ OPEN_PEDALS }) / sizeof(int));
            Run m = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .track_pointer = 1, .fixed_pointer = 1, .px = 200, .rest_from = walked } };
            m.fake.py = top[k] + (edge ? 21 : 0);
            m.finish = 1;
            run(&m, KEYS(OPEN_PEDALS, 0, 0, 0, 0), PADS(idle()));
            int lit = -1;
            for (int i = 0; i < m.fake.panels && i < 64; i++)
                if (m.fake.panel[i].style == PANEL_FOCUS) lit = m.fake.panel[i].y0;
            CHECK_EQ_INT(lit, top[k] - 8);
        }
}

/* the input test is a group of its own, well under Defaults; each slider has the Audio screen's outline around it, yellow while it has the focus,
 * and its fill is as tall as its track */
static void test_the_input_test_looks_like_the_audio_sliders(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING_BARS, 0, 0), PADS(idle(), with_axis(0, 32767)));
    CHECK_EQ_INT(panels_of(&a.fake, PANEL_FOCUS), 1);
    CHECK_EQ_INT(panels_of(&a.fake, PANEL_OUTLINE), 0);
    int track = -1, fill = -1, outline = -1;
    for (int i = 0; i < a.fake.panels && i < 64; i++) {
        if (a.fake.panel[i].style == PANEL_SLIDER) track = i;   /* a plain shade, the fill's own size */
        if (a.fake.panel[i].style == PANEL_FILL) fill = i;
        if (a.fake.panel[i].style == PANEL_FOCUS) outline = i;
    }
    CHECK(track >= 0 && fill >= 0 && outline >= 0);
    if (track >= 0 && fill >= 0 && outline >= 0) {
        CHECK_EQ_INT(a.fake.panel[fill].y0, a.fake.panel[track].y0);
        CHECK_EQ_INT(a.fake.panel[fill].y1, a.fake.panel[track].y1);
        CHECK(a.fake.panel[track].y0 - a.fake.panel[outline].y0 >= 4 && a.fake.panel[outline].y1 - a.fake.panel[track].y1 >= 4);
    }
    const Text *const defaults = drawn_as(&a.fake, "Defaults");
    const Text *header = NULL;
    for (int i = 0; i < a.fake.drawn_count; i++)
        if (strcmp(a.fake.drawn[i].text, "Input test: D-pad leaves") == 0) header = &a.fake.drawn[i];
    CHECK(defaults != NULL && header != NULL);
    if (defaults != NULL && header != NULL) CHECK(header->y - defaults->y >= 34);
    Run b = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    b.finish = 1;
    run(&b, KEYS(OPEN_PEDALS, 0), PADS(idle()));
    CHECK_EQ_INT(panels_of(&b.fake, PANEL_OUTLINE), 2);
    CHECK_EQ_INT(panels_of(&b.fake, PANEL_FOCUS), 0);
    CHECK(shown(&b.fake, "Input test"));
    for (int i = 0; i < b.fake.panels && i < 64; i++) CHECK(b.fake.panel[i].y1 <= 432);   /* above the page number */
}

static void test_the_clean_background_and_the_title(void)
{
    Run r = { .port = port_controls_defaults() };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(r.fake.composed, 1);
    CHECK(r.fake.put >= 1);
    CHECK_EQ_INT(r.fake.legacy_bgnd, 0);   /* the controls' own picture is not what shows */
    CHECK(shown_as(&r.fake, "Controls Setup", TITLE));
}

static void test_headers_and_labels_use_the_port_ops(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, DONE_ROW, DOWN, 0, ENTER, 0), PADS(idle()));   /* both pages are looked at */
    CHECK(shown_as(&r.fake, "Driving", HEADER));
    CHECK(shown_as(&r.fake, "Other", HEADER));
    CHECK(shown_as(&r.fake, "Steer left", SMOOTH));
    CHECK(shown_as(&r.fake, "Nitro", SMOOTH));
    CHECK(!shown_as(&r.fake, "Steer left", PLAIN));   /* the labels go over the background, not onto the picture */
    Run t = { .port = port_controls_defaults() };
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING, RIGHT, 0), PADS(idle()));
    CHECK(shown_as(&t.fake, "Steering", HEADER));
    CHECK(shown_as(&t.fake, "Defaults", SMOOTH));
    CHECK(shown_as(&t.fake, "Dead zone", SMOOTH));
}

/* every row, header and title sits between the band the configuration screens leave to their words: 96 to 430 */
static void test_the_rows_stay_in_their_band(void)
{
    Run r = { .port = port_controls_defaults() };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    Run t = { .port = port_controls_defaults() };
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING, RIGHT, 0), PADS(idle()));
    const Run *runs[2] = { &r, &t };
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < runs[k]->fake.drawn_count; i++) {
            const Text *w = &runs[k]->fake.drawn[i];
            if (w->kind == TITLE || w->kind == SUBTITLE || strchr(w->text, '/') != NULL) continue;   /* the title, its subtitle and the page indicator */
            CHECK(w->y >= BAND_TOP && w->y <= BAND_BOTTOM);
        }
}

static void test_the_tuning_page(void)
{
    Run r = { .port = port_controls_defaults() };
    /* Right on Dead zone is 5 %, Down to Sensitivity, Left is 95 % */
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, RIGHT, 0, DOWN, 0, LEFT, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.deadzone, 5);
    CHECK_EQ_INT(r.port.sensitivity, 95);
    CHECK(shown(&r.fake, "Speed sensitivity (gamepad)"));
}

/* graver18's '%' reaches y 5..21 of its line and its shadow falls below that: the tuning page's rows stand 28 apart, clear of it */
static void test_the_tuning_rows_clear_the_percent_sign(void)
{
    enum { PERCENT_ROW = 28 };
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING_BARS), PADS(idle()));
    int last = -1, seen = 0;
    for (int i = 0; i < r.fake.drawn_count; i++) {
        const Text *w = &r.fake.drawn[i];
        const size_t n = strlen(w->text);
        if (n == 0 || w->text[n - 1] != '%') continue;
        if (last >= 0) CHECK(w->y - last >= PERCENT_ROW);
        last = w->y;
        seen++;
    }
    CHECK_EQ_INT(seen, 5);   /* four rows and what the game reads */
}


/* the keyboard's keys and the controller's buttons are the same list: the same names, order, places and group headers */
static void test_the_keyboard_and_buttons_pages_match(void)
{
    static const char *const NAME[] = { "Steer left", "Steer right", "Accelerate", "Brake", "Gear up", "Gear down",
                                        "Handbrake", "Horn", "Camera", "Nitro", "Look back", "Defaults" };
    Run k = { .port = port_controls_defaults(), .three = 1 };
    k.finish = 1;
    run(&k, KEYS(OPEN_KEYBOARD, 0), PADS(idle()));
    Run b = { .port = port_controls_defaults(), .three = 1 };
    b.finish = 1;
    run(&b, KEYS(OPEN_BUTTONS, 0), PADS(idle()));
    for (size_t i = 0; i < sizeof NAME / sizeof NAME[0]; i++) {
        const Text *const key = drawn_as(&k.fake, NAME[i]), *const pad = drawn_as(&b.fake, NAME[i]);
        CHECK(key != NULL && pad != NULL);
        if (key != NULL && pad != NULL) CHECK_EQ_INT(pad->y, key->y);
    }
    CHECK(!shown(&b.fake, "Pause") && !shown(&b.fake, "Race menu"));
    CHECK(shown(&k.fake, "Driving") && shown(&b.fake, "Driving") && shown(&k.fake, "Other") && shown(&b.fake, "Other"));
}

/* a tuning page's Defaults are its own values: what is bound stays; with nothing else of the player's left, as without a controls.cfg */
static void test_tuning_defaults_leave_the_bindings(void)
{
    Run r = { .port = port_controls_defaults() };
    r.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
    r.port.deadzone = 20;
    r.port.custom = 1;
    /* six rows, then Defaults */
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.bind[ACT_GAS][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.deadzone, 0);
    CHECK_EQ_INT(r.port.custom, 1);
    Run t = { .port = port_controls_defaults() };
    t.port.deadzone = 20, t.port.custom = 1;
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(t.port.custom, 0);   /* a wheel passes straight through again */
}

static void test_a_wheel_shows_its_own_numbers(void)
{
    Run r = { .port = port_controls_defaults() };
    RawPad wheel = idle();
    wheel.gamepad = 0;
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS), PADS(wheel));
    CHECK(shown(&r.fake, "Button 13, Axis 5+") == 0);
    CHECK(shown(&r.fake, "Axis 0-, Button 13"));
    CHECK(shown(&r.fake, "Axis 5+"));
}

int controls_plus_drawing_tests(int *checks)
{
    test_the_tuning_page();
    test_the_tuning_rows_clear_the_percent_sign();
    test_the_keyboard_and_buttons_pages_match();
    test_tuning_defaults_leave_the_bindings();
    test_a_wheel_shows_its_own_numbers();
    test_no_panel_and_no_key_hint();
    test_the_tuning_page_draws_the_bars_with_a_pad();
    test_the_tuning_has_three_pages();
    test_the_three_tuning_pages_are_one_visit();
    test_the_stick_moves_nothing_on_the_bars();
    test_each_feedback_row_tries_its_own_effect();
    test_the_feedback_test_uses_the_screen_s_value();
    test_the_mouse_tries_a_row_on_its_test_word();
    test_the_tuning_pages_name_the_device_under_the_title();
    test_the_test_word_follows_the_values();
    test_defaults_is_its_own_block();
    test_the_bars_show_travel_dead_zone_and_end_stop();
    test_full_lock_reads_one_hundred();
    test_the_input_test_looks_like_the_audio_sliders();
    test_the_fill_moves_as_configured_and_stops_at_the_end_stop();
    test_the_screen_stays_after_the_feedback_test();
    test_the_screen_stays_after_a_capture_timed_out();
    test_the_page_indicator_advances();
    test_each_page_triangle_lights_under_the_mouse();
    test_the_bars_are_drawn_empty_without_a_pad();
    test_the_end_stop_stays_above_the_dead_zone();
    test_the_pedal_sliders_do_not_touch();
    test_each_pedal_slider_has_its_own_focus();
    test_the_mouse_reaches_each_pedal_slider();
    test_the_clean_background_and_the_title();
    test_headers_and_labels_use_the_port_ops();
    test_the_rows_stay_in_their_band();
    *checks += test_checks;
    return test_failures;
}
