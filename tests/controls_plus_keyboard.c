/* The controls screen's port pages (controls_plus.c): the keyboard page, a wheel's menu rows, the hub and the Device row. */
#include "controls_plus_fake.h"

/* ---- the keyboard page: its keys are config.dat's until the player assigns one ---- */


static void test_the_keyboard_page_shows_the_exe_keys_and_says_so(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD), PADS(idle()));
    CHECK(shown_as(&r.fake, "Keyboard", SUBTITLE));
    CHECK(!shown_as(&r.fake, "Game controller", SUBTITLE));   /* each page sets its own device */
    CHECK(shown_as(&r.fake, "Steer left", SMOOTH));
    CHECK(shown_as(&r.fake, "K4b", SMOOTH));   /* Left arrow: config.dat's */
    CHECK(shown_as(&r.fake, "K1e", SMOOTH));   /* A: gear up */
    CHECK(shown_as(&r.fake, "K23", SMOOTH));   /* H: the horn */
    CHECK_EQ_INT(r.port.keys_custom, 0);       /* looking changes nothing */
    Run p = { .port = port_controls_defaults() };
    p.finish = 1;
    run(&p, KEYS(OPEN_BUTTONS), PADS(idle()));
    CHECK(shown_as(&p.fake, "Game controller", SUBTITLE));
    Run t = { .port = port_controls_defaults() };
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING), PADS(idle()));
    CHECK(shown_as(&t.fake, "Game controller", SUBTITLE));
}

/* W1 (#549): a wheel's buttons page has two more rows, Menu accept and Menu back (a pad's and the keyboard's stay as they were); with no source of their own they show the
 * button they default to; a source captured for one is kept; the page's Defaults takes it back; and the last row still fits above Done and Cancel. */
static RawPad a_wheel(void)
{
    RawPad p = idle();
    p.gamepad = 0, p.wheel = 1, p.buttons = 14, p.axes = 3, p.hats = 1;
    return p;
}

static int y_of(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (f->drawn[i].kind == SMOOTH && strcmp(f->drawn[i].text, text) == 0) return f->drawn[i].y;
    return -1;
}

static void test_a_wheel_has_the_menu_rows(void)
{
    Run pad_run = { .port = port_controls_defaults() };
    pad_run.finish = 1;
    run(&pad_run, KEYS(OPEN_BUTTONS), PADS(idle()));
    CHECK(!shown(&pad_run.fake, "Menu accept"));
    CHECK(!shown(&pad_run.fake, "Menu back"));
    Run w = { .port = port_controls_defaults() };
    w.finish = 1;
    run(&w, KEYS(OPEN_BUTTONS), PADS(a_wheel()));
    CHECK(shown_as(&w.fake, "Menu accept", SMOOTH));
    CHECK(shown_as(&w.fake, "Menu back", SMOOTH));
    CHECK(shown(&w.fake, "Button 0"));   /* the defaults show: the first buttons (the gears here are on them) */
    CHECK(shown(&w.fake, "Button 1"));
    Run paddles = { .port = port_controls_defaults() };   /* gears on a wheel's paddles: the defaults name them too */
    paddles.port.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 5, 0, 0 };
    paddles.port.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_BUTTON, 6, 0, 0 };
    paddles.finish = 1;
    run(&paddles, KEYS(OPEN_BUTTONS), PADS(a_wheel()));
    CHECK(shown(&paddles.fake, "Button 0, Button 5"));
    CHECK(shown(&paddles.fake, "Button 1, Button 6"));
    CHECK(y_of(&w.fake, "Menu back") > y_of(&w.fake, "Menu accept"));
    CHECK(y_of(&w.fake, "Defaults") > y_of(&w.fake, "Menu back"));
    CHECK(y_of(&w.fake, "Defaults") + 19 <= 430);   /* above the buttons' band */
    Run hidden = { .port = port_controls_defaults(), .hide_look_back = 1 };
    hidden.finish = 1;
    run(&hidden, KEYS(OPEN_BUTTONS), PADS(a_wheel()));
    CHECK(shown(&hidden.fake, "Menu back"));
    CHECK(!shown(&hidden.fake, "Look back"));
}

/* A wheel SDL maps as a gamepad has wheel = 1 and gamepad = 1: the menus read it as a pad (control_map_menu gives 0), so its buttons page has no menu rows */
static void test_a_gamepad_mapped_wheel_has_no_menu_rows(void)
{
    RawPad p = a_wheel();
    p.gamepad = 1;
    Run g = { .port = port_controls_defaults() };
    g.finish = 1;
    run(&g, KEYS(OPEN_BUTTONS), PADS(p));
    CHECK(!shown(&g.fake, "Menu accept"));
    CHECK(!shown(&g.fake, "Menu back"));
}

static void test_a_wheel_captures_menu_accept(void)
{
    RawPad pressed = a_wheel();
    pressed.button[5] = 1;
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    /* down to Menu accept (row 11, after Look back), capture button 5 there */
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0),
        PADS(a_wheel(), a_wheel(), pressed));
    CHECK_EQ_INT(r.port.bind[ACT_MENU_ACCEPT][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.bind[ACT_MENU_ACCEPT][0].index, 5);
    CHECK_EQ_INT(r.port.bind[ACT_MENU_BACK][0].kind, SRC_NONE);   /* Menu back is still the default */
    CHECK_EQ_INT(r.port.bind[ACT_GEAR_UP][0].index, 0);           /* the driving buttons are as they were */
}

/* the button gear up has in the race (0) can be Menu accept too: gear up keeps it */
static void test_a_wheel_gives_menu_accept_a_race_button(void)
{
    RawPad pressed = a_wheel();
    pressed.button[0] = 1;
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0),
        PADS(a_wheel(), a_wheel(), pressed));
    CHECK_EQ_INT(r.port.bind[ACT_MENU_ACCEPT][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.bind[ACT_MENU_ACCEPT][0].index, 0);
    CHECK_EQ_INT(r.port.bind[ACT_GEAR_UP][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.bind[ACT_GEAR_UP][0].index, 0);
}

/* a default the other menu action took for itself is not listed: Menu back on button 0 leaves Menu accept its paddle */
static void test_a_menu_default_taken_by_the_other_is_not_listed(void)
{
    Run r = { .port = port_controls_defaults() };
    r.port.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 5, 0, 0 };
    r.port.bind[ACT_MENU_BACK][0] = (ControlSource){ SRC_BUTTON, 0, 0, 0 };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS), PADS(a_wheel()));
    CHECK(shown(&r.fake, "Button 5"));
    CHECK(!shown(&r.fake, "Button 0, Button 5"));
}

/* what the pages change is what the menus play with at once, not only once the screen is left (the menus read the pad through the applied bindings) */
static void test_a_rebind_is_played_with_at_once(void)
{
    RawPad pressed = a_wheel();
    pressed.button[5] = 1;
    Run r = { .port = port_controls_defaults() };
    r.finish = 1, f_applies = 0;
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0),
        PADS(a_wheel(), a_wheel(), pressed));
    CHECK(f_applies > 0);
    CHECK_EQ_INT(f_applied.bind[ACT_MENU_ACCEPT][0].index, 5);
}

/* Cancel on the page undoes the rebind: the game is given the old bindings again at once */
static void test_a_cancelled_rebind_is_taken_back_at_once(void)
{
    RawPad pressed = a_wheel();
    pressed.button[5] = 1;
    Run r = { .port = port_controls_defaults() };
    const int before = r.port.bind[ACT_MENU_ACCEPT][0].index;
    r.finish = 1, f_applies = 0;
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0, ESCAPE, 0),
        PADS(a_wheel(), a_wheel(), pressed, a_wheel()));
    CHECK(f_applies > 1);
    CHECK_EQ_INT(f_applied.bind[ACT_MENU_ACCEPT][0].index, before);
}

/* a mode with no 360 camera: no Look back on either page; Nitro stays, with its note, and Defaults stands right after it */
static void test_the_mode_hides_look_back(void)
{
    Run r = { .port = port_controls_defaults(), .hide_look_back = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD), PADS(idle()));
    CHECK(shown_as(&r.fake, "Nitro", SMOOTH));
    CHECK(shown_as(&r.fake, "only when cheat enabled", NOTE));
    CHECK(!shown(&r.fake, "Look back"));
    CHECK(!shown(&r.fake, "only with 360 camera"));
    int32_t nitro_y = -1, defaults_y = -1;
    for (int i = 0; i < r.fake.drawn_count; i++) {
        const Text *w = &r.fake.drawn[i];
        if (w->kind == SMOOTH && strcmp(w->text, "Nitro") == 0) nitro_y = w->y;
        if (w->kind == SMOOTH && strcmp(w->text, "Defaults") == 0) defaults_y = w->y;
    }
    CHECK(nitro_y >= 0 && defaults_y > nitro_y);
    Run p = { .port = port_controls_defaults(), .hide_look_back = 1 };
    p.finish = 1;
    run(&p, KEYS(OPEN_BUTTONS), PADS(idle()));
    CHECK(shown(&p.fake, "Nitro"));
    CHECK(!shown(&p.fake, "Look back"));
    CHECK(!shown(&p.fake, "only with 360 camera"));
}

static void test_nitro_and_look_back_rows_say_when_they_work(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD), PADS(idle()));
    CHECK(shown_as(&r.fake, "Nitro", SMOOTH));
    CHECK(shown_as(&r.fake, "only when cheat enabled", NOTE));
    CHECK(shown_as(&r.fake, "Look back", SMOOTH));
    CHECK(shown_as(&r.fake, "only with 360 camera", NOTE));
    int32_t nitro_y = -1, look_back_y = -1;
    for (int i = 0; i < r.fake.drawn_count; i++) {
        const Text *w = &r.fake.drawn[i];
        if (w->kind == SMOOTH && strcmp(w->text, "Nitro") == 0) nitro_y = w->y;
        if (w->kind == SMOOTH && strcmp(w->text, "Look back") == 0) look_back_y = w->y;
    }
    CHECK(nitro_y >= 0 && nitro_y < look_back_y);   /* Look back last: hiding it leaves no gap */
    Run p = { .port = port_controls_defaults() };
    p.finish = 1;
    run(&p, KEYS(OPEN_BUTTONS), PADS(idle()));
    CHECK(shown_as(&p.fake, "only when cheat enabled", NOTE));   /* the pad's rows too */
    CHECK(shown_as(&p.fake, "only with 360 camera", NOTE));
}

static void test_a_key_is_assigned_to_a_row(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, HOLD(SC_Q), 0, 0, RELEASE), PADS(idle()));
    CHECK_EQ_INT(r.port.keys_custom, 1);
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], SC_Q);
    CHECK_EQ_INT(r.port.key[PKEY_RIGHT], SC_RIGHT);   /* the others keep config.dat's, now the player's */
    CHECK_EQ_INT(r.port.key[PKEY_HORN], 0x23);
    CHECK_EQ_INT(r.port.custom, 0);                   /* the pad's bindings are another matter */
}

static void test_a_key_another_row_had_is_swapped_with_it(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, HOLD(SC_RIGHT), 0, 0, RELEASE), PADS(idle()));
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], SC_RIGHT);
    CHECK_EQ_INT(r.port.key[PKEY_RIGHT], SC_LEFT);    /* swapped: the row that had it gets Steer left's old key, no control is bare */
}

static void test_escape_in_a_key_capture_assigns_nothing(void)
{
    Run r = { .port = port_controls_defaults() };
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, ESCAPE, 0), PADS(idle()));   /* Escape leaves the capture; the next ones are the page's Cancel and the hub's */
    CHECK_EQ_INT(r.port.keys_custom, 0);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);
}

static void test_a_key_held_when_the_capture_began_is_not_a_press(void)
{
    Run r = { .port = port_controls_defaults() };
    r.fake.held = SC_Q;
    r.fake.deadline_calls = 10;
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, 0, 0, 0, 0, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.keys_custom, 0);
}

static void test_the_games_own_keys_are_refused(void)
{
    Run r = { .port = port_controls_defaults() };
    /* F1 (the view) is refused and said so, then Q is taken */
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, HOLD(SC_F1), 0, RELEASE, 0, HOLD(SC_Q), 0, RELEASE), PADS(idle()));
    CHECK(shown(&r.fake, "Key not available"));
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], SC_Q);
    CHECK(port_controls_key_reserved(SC_ESC));
    CHECK(port_controls_key_reserved(0x19));          /* P: pause */
    CHECK(port_controls_key_reserved(0x58));          /* F12 */
    CHECK(!port_controls_key_reserved(SC_Q));
    CHECK(!port_controls_key_reserved(0x39));         /* Space is free */
}

static void test_delete_leaves_a_key_with_none_and_defaults_gives_config_dats_back(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, DELETE, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.keys_custom, 1);
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], 0);
    CHECK_EQ_INT(r.port.key[PKEY_RIGHT], SC_RIGHT);
    Run d = { .port = port_controls_defaults() };
    d.port.keys_custom = 1;
    d.port.key[PKEY_LEFT] = SC_Q;
    int keys[PKEY_COUNT * 2 + 8], n = 0;
    keys[n++] = ENTER, keys[n++] = 0;   /* the keyboard's Assignments, the first row */
    for (int i = 0; i < PKEY_COUNT; i++) keys[n++] = DOWN, keys[n++] = 0;   /* the Defaults row after the keys */
    keys[n++] = ENTER, keys[n++] = 0;
    d.finish = 1;
    run(&d, keys, n, PADS(idle()));
    CHECK_EQ_INT(d.port.keys_custom, 0);
    CHECK_EQ_INT(d.port.key[PKEY_LEFT], 0);
}

static void test_the_pad_defaults_leave_the_keyboard_alone(void)
{
    Run r = { .port = port_controls_defaults() };
    r.port.keys_custom = 1;
    r.port.key[PKEY_LEFT] = SC_Q;
    r.port.deadzone = 20;
    r.port.custom = 1;
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.deadzone, 0);
    CHECK_EQ_INT(r.port.keys_custom, 1);
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], SC_Q);
}

static void no_pad_read(void *ctx, int32_t player, int16_t stand_in) { (void)ctx, (void)player, (void)stand_in; }

/* assign -> save -> load -> the race reads it: Q steers left, the arrow no longer does */
static uint32_t steering_with(const int32_t *codes, int sc)
{
    uint8_t keys[256] = { 0 };
    int16_t stand_in[RACE_PLAYERS] = { 0 };
    static ControlSetup controls[RACE_PLAYERS];
    static RaceEntry entries[RACE_PLAYERS];
    InputPad pad = { 0 };
    MouseSteerWords mouse = { 0 };
    const InputReadOps ops = { .pad_read = no_pad_read };
    keys[sc] = 1;
    const InputReadInputs in = { keys, codes, stand_in, controls, entries, 0, 0, 0, 0 };
    return input_read(&ops, &pad, &mouse, &in) & 0x3f;
}

static void test_a_remapped_key_reaches_the_race(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, HOLD(SC_Q), 0, 0, RELEASE), PADS(idle()));
    char text[2048];
    const size_t size = port_controls_format(&r.port, text, sizeof text);
    CHECK(size > 0);
    CHECK(strstr(text, "key_left=16\n") != NULL);
    const PortControls loaded = port_controls_parse(text, size);
    CHECK_EQ_INT(loaded.keys_custom, 1);
    CHECK_EQ_INT(loaded.key[PKEY_LEFT], SC_Q);
    int32_t codes[10] = { SC_LEFT, SC_RIGHT, 0x48, 0x50, 0x1e, 0x2c, 0x39, 0x23, 0x2e, 0 };   /* config.dat's */
    CHECK_EQ_INT(steering_with(codes, SC_LEFT), 0);        /* before: the arrow steers left (0) */
    port_controls_apply_keys(&loaded, codes);
    CHECK_EQ_INT(steering_with(codes, SC_Q), 0);           /* after: Q steers left */
    CHECK_EQ_INT(steering_with(codes, SC_LEFT), 0x20);     /* and the arrow is the centre */
    CHECK_EQ_INT(steering_with(codes, SC_RIGHT), 0x3c);    /* Right keeps its key */
}


static void test_the_hub_opens_first(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&r.fake, "Device") && shown(&r.fake, "Test"));
    CHECK(shown(&r.fake, "Assignments") && shown(&r.fake, "Tuning") && shown(&r.fake, "Hotkeys"));
    CHECK(shown(&r.fake, "Restore all defaults"));
    CHECK(shown_as(&r.fake, "Keyboard", HEADER) && shown_as(&r.fake, "Controller", HEADER));
    CHECK(!shown(&r.fake, "Set up"));
    CHECK(shown_as(&r.fake, "Controls Setup", TITLE));
    CHECK(!shown(&r.fake, "< 1/3 >") && !shown(&r.fake, "< 2/3 >"));   /* no page indicator on any level */
    CHECK(!shown(&r.fake, "Steer left"));                               /* the pages are one level down */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);                        /* Escape at the hub: the caller puts everything back */
}

static void test_the_hub_is_two_groups(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK(!shown(&r.fake, "Calibrate"));
    int keyboard = -1, controller = -1;
    for (int i = 0; i < r.fake.drawn_count; i++) {
        if (r.fake.drawn[i].kind != HEADER) continue;
        if (strcmp(r.fake.drawn[i].text, "Keyboard") == 0) keyboard = r.fake.drawn[i].y;
        if (strcmp(r.fake.drawn[i].text, "Controller") == 0) controller = r.fake.drawn[i].y;
    }
    CHECK(keyboard >= 96 && controller > keyboard);
    const Text *keys = row_between(&r.fake, "Assignments", keyboard, controller), *help = row_between(&r.fake, "Hotkeys", keyboard, controller);
    const Text *device = row_between(&r.fake, "Device", controller, 420), *test = row_between(&r.fake, "Test", controller, 420), *type = row_between(&r.fake, "Device type", controller, 420);
    const Text *buttons = row_between(&r.fake, "Assignments", controller, 420), *tune = row_between(&r.fake, "Tuning", controller, 420), *hot = row_between(&r.fake, "Hotkeys", controller, 420);
    const Text *all = row_between(&r.fake, "Restore all defaults", controller, 420);
    CHECK(keys != NULL && help != NULL && device != NULL && type != NULL && test != NULL && buttons != NULL && tune != NULL && hot != NULL && all != NULL);
    if (keys == NULL || help == NULL || device == NULL || type == NULL || test == NULL || buttons == NULL || tune == NULL || hot == NULL || all == NULL) return;
    CHECK(keys->y < help->y && device->y < type->y && type->y < test->y && test->y < buttons->y && buttons->y < tune->y && tune->y < hot->y && hot->y < all->y);
    CHECK(controller - help->y >= 40);        /* the groups well apart */
    CHECK(buttons->y - test->y >= 32);        /* and the pages apart from the line that only reads */
    CHECK(all->y - hot->y >= 40 && all->y + 21 <= 420);
}

static void test_the_hub_says_default_or_changed(void)
{
    Run d = { .port = port_controls_defaults(), .three = 1 };
    run(&d, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&d.fake, "Default"), 5);
    CHECK_EQ_INT(count_shown(&d.fake, "Changed"), 0);
    Run t = { .port = port_controls_defaults(), .three = 1 };
    t.port.deadzone = 20, t.port.custom = 1;
    run(&t, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&t.fake, "Changed"), 1);   /* the tuning only */
    CHECK_EQ_INT(count_shown(&t.fake, "Default"), 4);
    Run b = { .port = port_controls_defaults(), .three = 1 };
    b.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 }, b.port.custom = 1;
    run(&b, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&b.fake, "Changed"), 1);   /* the buttons only */
    Run k = { .port = port_controls_defaults(), .three = 1 };
    k.port.keys_custom = 1;
    run(&k, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&k.fake, "Changed"), 1);   /* the keyboard only */
}

static void test_the_test_row_follows_the_pad(void)
{
    Run none = { .port = port_controls_defaults(), .three = 1 };
    run(&none, KEYS(ESCAPE), NULL, 0);
    CHECK(shown(&none.fake, "No controller"));
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.fake.hub_pads = 1;
    run(&r, KEYS(0, ESCAPE), PADS(idle(), with_button(0)));   /* the button pressed after the screen opened */
    CHECK(shown(&r.fake, "A"));
    CHECK(!shown(&r.fake, "No controller"));
}

static void test_each_row_opens_its_page(void)
{
    Run k = { .port = port_controls_defaults(), .three = 1 };
    run(&k, KEYS(OPEN_KEYBOARD, ESCAPE), PADS(idle()));
    CHECK_EQ_INT(shown_as(&k.fake, "Keyboard", SUBTITLE), 1);
    CHECK(shown(&k.fake, "Steer left") && !shown(&k.fake, "< 1/3 >"));
    Run b = { .port = port_controls_defaults(), .three = 1 };
    run(&b, KEYS(OPEN_BUTTONS, ESCAPE), PADS(idle()));
    CHECK_EQ_INT(shown_as(&b.fake, "Game controller", SUBTITLE), 1);
    CHECK(shown(&b.fake, "Steer left"));
    Run t = { .port = port_controls_defaults(), .three = 1 };
    run(&t, KEYS(OPEN_TUNING, ESCAPE), PADS(idle()));
    CHECK(shown(&t.fake, "Dead zone") && shown(&t.fake, "Speed sensitivity (gamepad)"));
}

/* Done keeps and Cancel undoes, and either goes up one level */
static void test_done_on_a_page_keeps_its_changes_and_goes_up(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(OPEN_KEYBOARD, DELETE, 0, DONE_ROW, HUB_DONE_FROM_KEYBOARD), PADS(idle()));   /* Delete clears Steer left; Done; Done at the hub */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    CHECK_EQ_INT(r.port.keys_custom, 1);
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], 0);
    CHECK(count_shown(&r.fake, "Restore all defaults") >= 2);   /* the hub was drawn again after the page */
}

static void test_cancel_on_a_page_undoes_only_that_page(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.port.deadzone = 10, r.port.custom = 1;   /* made before the page opened: stays */
    run(&r, KEYS(OPEN_TUNING, RIGHT, 0, RIGHT, 0, TUNE_CANCEL, HUB_DONE_FROM_TUNING), PADS(idle()));   /* 10 -> 20, Cancel, then Done at the hub */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    CHECK_EQ_INT(r.port.deadzone, 10);
    Run e = { .port = port_controls_defaults(), .three = 1 };
    run(&e, KEYS(OPEN_KEYBOARD, DELETE, 0, ESCAPE, 0, HUB_DONE_FROM_KEYBOARD), PADS(idle()));   /* Esc on a page is its Cancel: back at the hub, the key as it was */
    CHECK_EQ_INT(e.result, CONTROLS_PAGE_DONE);
    CHECK_EQ_INT(e.port.keys_custom, 0);
    CHECK_EQ_INT(count_shown(&e.fake, "Restore all defaults") >= 2, 1);
}

static void test_cancel_at_the_hub_leaves_for_the_caller_to_undo(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(CANCEL_ROW), PADS(idle()));
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);
}

static void test_restore_all_defaults(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    r.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
    r.port.deadzone = 20, r.port.custom = 1;
    r.port.keys_custom = 1, r.port.key[PKEY_LEFT] = 0x1e;
    run(&r, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* the ninth row: Restore all defaults */
    CHECK_EQ_INT(r.port.bind[ACT_GAS][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(r.port.deadzone, 0);
    CHECK_EQ_INT(r.port.custom, 0);
    CHECK_EQ_INT(r.port.keys_custom, 0);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
}

static void test_the_idle_deadline_and_quit_are_done_for_the_whole_screen(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_TUNING, RIGHT, 0), PADS(idle()));   /* on a page, quit: Done, everything kept */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    CHECK_EQ_INT(r.port.deadzone, 5);
}

static void test_left_and_right_do_nothing_on_the_hub(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(DOWN, 0, RIGHT, 0, LEFT, 0, ESCAPE), PADS(idle()));
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);
    CHECK(!shown(&r.fake, "Dead zone") && !shown(&r.fake, "Steer left"));
}

/* ---- the Device row ---- */
static void add_device(Run *r, const char *guid, const char *name, int in_use)
{
    ControlsDevice *d = &r->fake.devs[r->fake.ndevs++];
    snprintf(d->guid, sizeof d->guid, "%s", guid), snprintf(d->name, sizeof d->name, "%s", name);
    d->in_use = in_use;
}

/* the style a drawn text had (0 cream, 1 yellow, 2 red), -1 when it was not drawn */
static int style_of(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i].text, text) == 0) return f->drawn[i].style;
    return -1;
}

static void test_the_device_row_in_each_state(void)
{
    Run a = { .port = port_controls_defaults(), .three = 1 };
    add_device(&a, "AA", "Xbox Wireless Controller", 1);
    run(&a, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&a.fake, "Auto: Xbox Wireless Controller"));
    CHECK(style_of(&a.fake, "Auto: Xbox Wireless Controller") != 2);
    Run n = { .port = port_controls_defaults(), .three = 1 };
    run(&n, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&n.fake, "Auto: none connected"));
    CHECK_EQ_INT(style_of(&n.fake, "Auto: none connected"), 2);   /* red */
    Run c = { .port = port_controls_defaults(), .three = 1 };
    add_device(&c, "AA", "Xbox Wireless Controller", 1), add_device(&c, "BB", "DualSense Wireless Controller", 0);
    snprintf(c.port.pad_guid, sizeof c.port.pad_guid, "BB"), snprintf(c.port.pad_name, sizeof c.port.pad_name, "DualSense Wireless Controller");
    run(&c, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&c.fake, "DualSense Wireless Controller"));
    CHECK(style_of(&c.fake, "DualSense Wireless Controller") != 2);
    Run m = { .port = port_controls_defaults(), .three = 1 };
    add_device(&m, "AA", "Xbox Wireless Controller", 1);
    snprintf(m.port.pad_guid, sizeof m.port.pad_guid, "ZZ"), snprintf(m.port.pad_name, sizeof m.port.pad_name, "Old Pad");
    run(&m, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&m.fake, "Old Pad (not connected)"));
    CHECK_EQ_INT(style_of(&m.fake, "Old Pad (not connected)"), 2);
}

static void test_a_capture_takes_the_device_that_moves(void)
{
    /* two devices, the second not the one in use: its stick moved, so the binding is its and it is the device chosen */
    Run r = { .port = port_controls_defaults(), .finish = 1 };
    add_device(&r, "AA", "Wheel", 1), add_device(&r, "BB", "Pedals", 0);
    r.fake.dev_moves = 1, r.fake.dev_which = 1, r.fake.dev_after = 6, r.fake.dev_moved = with_axis(2, -30000);
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].index, 2);
    CHECK(strcmp(r.port.pad_guid, "BB") == 0 && strcmp(r.port.pad_name, "Pedals") == 0);
    CHECK(strcmp(r.fake.chose_last, "BB") == 0);
    /* Cancel on the page puts the device back too: the game plays with what it played with before */
    Run c = { .port = port_controls_defaults() };
    add_device(&c, "AA", "Wheel", 1), add_device(&c, "BB", "Pedals", 0);
    c.fake.dev_moves = 1, c.fake.dev_which = 1, c.fake.dev_after = 6, c.fake.dev_moved = with_axis(2, -30000);
    run(&c, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0, 0, 0, CANCEL_ROW), PADS(idle()));
    CHECK_EQ_INT(c.port.pad_guid[0], '\0');
    CHECK_EQ_INT(c.fake.chose_last[0], '\0');
    CHECK_EQ_INT(c.fake.chose_calls, 2);   /* BB, then auto again */
    /* the device in use moving changes nothing about the choice (auto stays auto) */
    Run u = { .port = port_controls_defaults(), .finish = 1 };
    add_device(&u, "AA", "Wheel", 1), add_device(&u, "BB", "Pedals", 0);
    u.fake.dev_moves = 1, u.fake.dev_which = 0, u.fake.dev_after = 6, u.fake.dev_moved = with_axis(2, -30000);
    run(&u, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(u.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(u.port.pad_guid[0], '\0');
    CHECK_EQ_INT(u.fake.chose_calls, 0);
    /* a second entry of the same device (one GUID) that moves is not another device */
    Run t = { .port = port_controls_defaults(), .finish = 1 };
    add_device(&t, "AA", "Wheel", 1), add_device(&t, "AA", "Wheel", 0);
    t.fake.dev_moves = 1, t.fake.dev_which = 1, t.fake.dev_after = 6, t.fake.dev_moved = with_axis(2, -30000);
    run(&t, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(t.fake.chose_calls, 0);
    CHECK_EQ_INT(t.port.pad_guid[0], '\0');
    /* nothing moves: nothing is bound or chosen */
    Run n = { .port = port_controls_defaults(), .finish = 1 };
    add_device(&n, "AA", "Wheel", 1), add_device(&n, "BB", "Pedals", 0);
    n.fake.deadline_calls = 11;
    run(&n, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0, 0), PADS(idle()));
    CHECK_EQ_INT(n.fake.chose_calls, 0);
}

static void test_left_and_right_step_through_auto_and_the_devices(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&r, "AA", "Xbox Wireless Controller", 1), add_device(&r, "BB", "DualSense Wireless Controller", 0);
    run(&r, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle()));   /* Device is the third row: Right is the next of Auto, Xbox, DualSense */
    CHECK(strcmp(r.port.pad_guid, "AA") == 0 && strcmp(r.port.pad_name, "Xbox Wireless Controller") == 0);
    CHECK(strcmp(r.fake.chose_last, "AA") == 0);   /* it takes effect at once */
    Run s = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&s, "AA", "Xbox Wireless Controller", 1), add_device(&s, "BB", "DualSense Wireless Controller", 0);
    run(&s, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, RIGHT, 0), PADS(idle()));   /* ... and round to Auto again */
    CHECK_EQ_INT(s.port.pad_guid[0], '\0');
    CHECK_EQ_INT(s.port.pad_name[0], '\0');
    CHECK_EQ_INT(s.fake.chose_last[0], '\0');
    CHECK_EQ_INT(s.fake.chose_calls, 3);
    Run l = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&l, "AA", "Xbox Wireless Controller", 1), add_device(&l, "BB", "DualSense Wireless Controller", 0);
    run(&l, KEYS(DOWN, 0, DOWN, 0, LEFT, 0), PADS(idle()));   /* Left from Auto is the last device */
    CHECK(strcmp(l.port.pad_guid, "BB") == 0);
    Run e = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&e, "AA", "Xbox Wireless Controller", 1);
    run(&e, KEYS(DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* Enter on Device steps forward too */
    CHECK(strcmp(e.port.pad_guid, "AA") == 0);
    Run none = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&none, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle()));   /* nothing to choose: stays auto */
    CHECK_EQ_INT(none.port.pad_guid[0], '\0');
    CHECK_EQ_INT(none.fake.chose_calls, 0);
}

/* the hub's last row opens the folder the devices' files are in, and leaves the screen as it was */
static void test_the_last_row_opens_the_controls_folder(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    f_folders = 0;
    run(&r, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(f_folders, 1);
    CHECK(shown(&r.fake, "Open the controls folder"));
}

static void test_the_device_row_shows_that_device_s_own_controls(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&r, "AA", "Xbox Wireless Controller", 1), add_device(&r, "BB", "DualSense Wireless Controller", 0);
    f_applies = 0;
    run(&r, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0), PADS(idle()));
    CHECK(strcmp(r.port.pad_guid, "BB") == 0 && strcmp(r.port.pad_name, "DualSense Wireless Controller") == 0);
    CHECK_EQ_INT(r.port.deadzone, 12);
    CHECK_EQ_INT(f_applied.deadzone, 12);   /* and it is what the game plays with: not the last device's written over it */
}

static void test_cancel_puts_the_device_back_and_done_keeps_it(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    add_device(&r, "AA", "Xbox Wireless Controller", 1);
    run(&r, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0, ESCAPE), PADS(idle()));   /* chosen, then Cancel at the hub */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);
    CHECK_EQ_INT(r.fake.chose_last[0], '\0');          /* the game goes back to what it played with at the start (the caller puts the setting back) */
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&d, "AA", "Xbox Wireless Controller", 1);
    run(&d, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle()));
    CHECK_EQ_INT(d.result, CONTROLS_PAGE_DONE);
    CHECK(strcmp(d.port.pad_guid, "AA") == 0 && strcmp(d.fake.chose_last, "AA") == 0);
}

static void test_the_defaults_keep_the_device(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&r, "AA", "Xbox Wireless Controller", 1);
    snprintf(r.port.pad_guid, sizeof r.port.pad_guid, "AA"), snprintf(r.port.pad_name, sizeof r.port.pad_name, "Xbox Wireless Controller");
    r.port.deadzone = 20, r.port.custom = 1;
    run(&r, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* Restore all defaults */
    CHECK_EQ_INT(r.port.deadzone, 0);
    CHECK(strcmp(r.port.pad_guid, "AA") == 0 && strcmp(r.port.pad_name, "Xbox Wireless Controller") == 0);
    Run t = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    snprintf(t.port.pad_guid, sizeof t.port.pad_guid, "AA"), snprintf(t.port.pad_name, sizeof t.port.pad_name, "Xbox Wireless Controller");
    t.port.deadzone = 20, t.port.custom = 1;
    run(&t, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* the tuning page's own Defaults */
    CHECK_EQ_INT(t.port.deadzone, 0);
    CHECK(strcmp(t.port.pad_guid, "AA") == 0);
}

int controls_plus_keyboard_tests(int *checks)
{
    test_the_hub_opens_first();
    test_the_hub_is_two_groups();
    test_the_device_row_in_each_state();
    test_a_capture_takes_the_device_that_moves();
    test_left_and_right_step_through_auto_and_the_devices();
    test_the_last_row_opens_the_controls_folder();
    test_the_device_row_shows_that_device_s_own_controls();
    test_cancel_puts_the_device_back_and_done_keeps_it();
    test_the_defaults_keep_the_device();
    test_the_hub_says_default_or_changed();
    test_the_test_row_follows_the_pad();
    test_each_row_opens_its_page();
    test_done_on_a_page_keeps_its_changes_and_goes_up();
    test_cancel_on_a_page_undoes_only_that_page();
    test_cancel_at_the_hub_leaves_for_the_caller_to_undo();
    test_restore_all_defaults();
    test_the_idle_deadline_and_quit_are_done_for_the_whole_screen();
    test_left_and_right_do_nothing_on_the_hub();
    test_nitro_and_look_back_rows_say_when_they_work();
    test_the_mode_hides_look_back();
    test_a_wheel_has_the_menu_rows();
    test_a_gamepad_mapped_wheel_has_no_menu_rows();
    test_a_rebind_is_played_with_at_once();
    test_a_cancelled_rebind_is_taken_back_at_once();
    test_a_wheel_captures_menu_accept();
    test_a_wheel_gives_menu_accept_a_race_button();
    test_a_menu_default_taken_by_the_other_is_not_listed();
    test_the_keyboard_page_shows_the_exe_keys_and_says_so();
    test_a_key_is_assigned_to_a_row();
    test_a_key_another_row_had_is_swapped_with_it();
    test_escape_in_a_key_capture_assigns_nothing();
    test_a_key_held_when_the_capture_began_is_not_a_press();
    test_the_games_own_keys_are_refused();
    test_delete_leaves_a_key_with_none_and_defaults_gives_config_dats_back();
    test_the_pad_defaults_leave_the_keyboard_alone();
    test_a_remapped_key_reaches_the_race();
    *checks += test_checks;
    return test_failures;
}
