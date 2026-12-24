#include <stdio.h>
/* The pad keyboard's controller (pad_keyboard_input.h): the pad's buttons as a mask in, one keyboard event out per poll; a button held when the
 * keyboard opened counts only after it was let go; the D-pad moves and repeats. */
#include "game/frontend/pad_keyboard_input.h"
#include "test.h"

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

static void test_a_button_held_at_opening_is_ignored_until_let_go(void)
{
    PadKb k;
    PadKbInput in;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    padkb_input_open(&in, PADKB_PAD_A);   /* the A that opened the box is still down */
    PadKbPoll p = padkb_poll(&k, &in, PADKB_PAD_A, 0);
    CHECK_EQ_INT(p.event.kind, PADKB_NONE);
    p = padkb_poll(&k, &in, 0, 10);
    CHECK_EQ_INT(p.event.kind, PADKB_NONE);
    p = padkb_poll(&k, &in, PADKB_PAD_A, 20);
    CHECK_EQ_INT(p.event.kind, PADKB_CHAR);   /* a fresh press types */
}

static void test_a_press_gives_one_event_and_a_hold_gives_none_more(void)
{
    PadKb k;
    PadKbInput in;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    padkb_input_open(&in, 0);
    CHECK_EQ_INT(padkb_poll(&k, &in, PADKB_PAD_X, 0).event.kind, PADKB_BACKSPACE);
    CHECK_EQ_INT(padkb_poll(&k, &in, PADKB_PAD_X, 16).event.kind, PADKB_NONE);
    CHECK_EQ_INT(padkb_poll(&k, &in, PADKB_PAD_X, 1000).event.kind, PADKB_NONE);   /* no repeat on the action buttons */
    CHECK_EQ_INT(padkb_poll(&k, &in, 0, 1010).event.kind, PADKB_NONE);
    CHECK_EQ_INT(padkb_poll(&k, &in, PADKB_PAD_X, 1020).event.kind, PADKB_BACKSPACE);
}

static void test_two_buttons_pressed_together_come_one_per_poll(void)
{
    PadKb k;
    PadKbInput in;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    padkb_input_open(&in, 0);
    const uint32_t both = PADKB_PAD_X | PADKB_PAD_START;
    int backspace = 0, enter = 0;
    for (int i = 0; i < 3; i++) {
        const PadKbPoll p = padkb_poll(&k, &in, both, (uint32_t)i * 16);
        backspace += p.event.kind == PADKB_BACKSPACE, enter += p.event.kind == PADKB_ENTER;
    }
    CHECK_EQ_INT(backspace, 1);
    CHECK_EQ_INT(enter, 1);
}

static void test_the_dpad_moves_the_cursor_and_repeats(void)
{
    PadKb k;
    PadKbInput in;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    padkb_input_open(&in, 0);
    PadKbPoll p = padkb_poll(&k, &in, PADKB_PAD_RIGHT, 0);
    CHECK_EQ_INT(p.moved, 1);
    CHECK_EQ_INT(k.col, 1);
    CHECK_EQ_INT(p.event.kind, PADKB_NONE);
    p = padkb_poll(&k, &in, PADKB_PAD_RIGHT, 100);
    CHECK_EQ_INT(p.moved, 0);
    p = padkb_poll(&k, &in, PADKB_PAD_RIGHT, PADKB_REPEAT_DELAY_MS);
    CHECK_EQ_INT(p.moved, 1);
    CHECK_EQ_INT(k.col, 2);
    p = padkb_poll(&k, &in, PADKB_PAD_DOWN, PADKB_REPEAT_DELAY_MS + 10);
    CHECK_EQ_INT(k.row, 1);   /* a new direction moves at once */
}

static void test_the_dpad_held_at_opening_still_moves(void)
{
    PadKb k;
    PadKbInput in;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    padkb_input_open(&in, PADKB_PAD_DOWN);   /* the menu's Down that led here: a direction is no press to wait out */
    CHECK_EQ_INT(padkb_poll(&k, &in, PADKB_PAD_DOWN, 0).moved, 0);   /* but it is let go first, like a button */
    CHECK_EQ_INT(padkb_poll(&k, &in, 0, 10).moved, 0);
    CHECK_EQ_INT(padkb_poll(&k, &in, PADKB_PAD_DOWN, 20).moved, 1);
}

static void test_the_button_events_match_the_keyboard(void)
{
    static const struct { uint32_t pad; PadKbEventKind kind; } CASES[] = {
        { PADKB_PAD_START, PADKB_ENTER }, { PADKB_PAD_B, PADKB_ESCAPE }, { PADKB_PAD_BACK, PADKB_ESCAPE },
        { PADKB_PAD_LB, PADKB_CURSOR_LEFT }, { PADKB_PAD_RB, PADKB_CURSOR_RIGHT }, { PADKB_PAD_Y, PADKB_CHAR },
    };
    for (size_t i = 0; i < sizeof CASES / sizeof CASES[0]; i++) {
        PadKb k;
        PadKbInput in;
        padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
        padkb_input_open(&in, 0);
        CHECK_EQ_INT(padkb_poll(&k, &in, CASES[i].pad, 0).event.kind, CASES[i].kind);
    }
    PadKb k;
    PadKbInput in;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    padkb_input_open(&in, 0);
    k.shift = 0;
    padkb_poll(&k, &in, PADKB_PAD_LT, 0);
    CHECK_EQ_INT(k.shift, 1);
}

static void test_a_gamepad_becomes_a_mask(void)
{
    RawPad r = { 0 };
    CHECK_EQ_INT((int)padkb_mask_of_raw(&r), 0);   /* not a gamepad */
    r.gamepad = 1, r.buttons = 15, r.axes = 6;
    CHECK_EQ_INT((int)padkb_mask_of_raw(&r), 0);
    r.button[0] = 1, r.button[2] = 1, r.button[6] = 1, r.button[14] = 1;   /* south, west, start, D-pad right */
    CHECK_EQ_INT((int)padkb_mask_of_raw(&r), (int)(PADKB_PAD_A | PADKB_PAD_X | PADKB_PAD_START | PADKB_PAD_RIGHT));
    RawPad s = { 0 };
    s.gamepad = 1, s.buttons = 15, s.axes = 6;
    s.axis[1] = -20000, s.axis[4] = 20000;   /* the stick up, the left trigger */
    CHECK_EQ_INT((int)padkb_mask_of_raw(&s), (int)(PADKB_PAD_UP | PADKB_PAD_LT));
    s.axis[1] = 8000, s.axis[4] = 3000;   /* a nudge and a touch: neither */
    CHECK_EQ_INT((int)padkb_mask_of_raw(&s), 0);
    s.buttons = 4, s.button[14] = 1;   /* a button past the device's count is ignored */
    CHECK_EQ_INT((int)padkb_mask_of_raw(&s), 0);
}

static RawPad pad_with(int button)
{
    RawPad r = { 0 };
    r.gamepad = 1, r.buttons = 15, r.axes = 6;
    if (button >= 0) r.button[button] = 1;
    return r;
}

static void test_the_bound_pad_types_with_the_menu_accept_and_deletes_with_the_menu_cancel(void)
{
    PortControls c = port_controls_defaults();
    /* as it ships: accept is A (south), cancel is B (east) */
    RawPad r = pad_with(0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_A);
    r = pad_with(1);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_X);   /* B deletes now: Cancel is a cell */
    r = pad_with(2);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), 0);   /* X is the camera: it does nothing here */
    r = pad_with(6);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_START);   /* the rest keep their work */
    r = pad_with(14);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_RIGHT);
    /* rebound: accept on Y (north), cancel on the right shoulder */
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 3, 0, 0 };
    c.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_BUTTON, 10, 0, 0 };
    r = pad_with(3);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_A);   /* Y types, and is no more the space */
    r = pad_with(10);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_X);    /* RB deletes, and is no more the cursor right */
    r = pad_with(0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), 0);   /* A is bound to nothing here now */
    r = pad_with(1);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), 0);
    /* accept on a trigger */
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_AXIS_POS, 5, 0, 0 };
    RawPad t = pad_with(-1);
    t.axis[5] = 30000;
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &t), (int)PADKB_PAD_A);   /* RT types, and not as a trigger's case key */
    RawPad none = { 0 };
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &none), 0);   /* not a gamepad */
}

static void test_the_legend_names_the_bound_buttons(void)
{
    char t[64];
    PortControls c = port_controls_defaults();
    padkb_legend(&c, 1, t, sizeof t);
    CHECK(strcmp(t, "A Type   B Delete") == 0);
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 3, 0, 0 };
    c.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_AXIS_POS, 4, 0, 0 };
    padkb_legend(&c, 1, t, sizeof t);
    CHECK(strcmp(t, "Y Type   LT Delete") == 0);
    c.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    padkb_legend(&c, 1, t, sizeof t);
    CHECK(strcmp(t, "Y Type   - Delete") == 0);
}

/* a wheel is no gamepad: its hat moves the cursor, Menu accept and the right paddle type, Menu back and the left one delete (as in the menus) */
static RawPad wheel_with(int button, int hat)
{
    RawPad r = { 0 };
    r.wheel = 1, r.buttons = 14, r.axes = 3, r.hats = 1, r.hat[0] = (uint8_t)hat;
    if (button >= 0) r.button[button] = 1;
    return r;
}

static void test_a_wheel_drives_the_keyboard(void)
{
    PortControls c = port_controls_defaults();
    static const struct { int hat; uint32_t bit; } WAY[] = { { 1, PADKB_PAD_UP }, { 2, PADKB_PAD_RIGHT }, { 4, PADKB_PAD_DOWN }, { 8, PADKB_PAD_LEFT } };
    for (size_t i = 0; i < sizeof WAY / sizeof WAY[0]; i++) {
        const RawPad h = wheel_with(-1, WAY[i].hat);
        CHECK_EQ_INT((int)padkb_mask_bound(&c, &h), (int)WAY[i].bit);
    }
    RawPad r = wheel_with(0, 0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_A);   /* none bound: the first button accepts */
    r = wheel_with(1, 0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_X);
    /* bound: accept on button 1, back on button 0, the paddles on 13 and 12 */
    c.bind[ACT_MENU_ACCEPT][0] = (ControlSource){ SRC_BUTTON, 1, 0, 0 };
    c.bind[ACT_MENU_BACK][0] = (ControlSource){ SRC_BUTTON, 0, 0, 0 };
    c.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 13, 0, 0 };
    c.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_BUTTON, 12, 0, 0 };
    r = wheel_with(1, 0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_A);
    r = wheel_with(13, 0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_A);
    r = wheel_with(0, 0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_X);
    r = wheel_with(12, 0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), (int)PADKB_PAD_X);
    r = wheel_with(5, 0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), 0);
    r = wheel_with(-1, 0);
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), 0);
    r = wheel_with(-1, 0);
    r.wheel = 0;
    r.button[1] = 1;
    CHECK_EQ_INT((int)padkb_mask_bound(&c, &r), 0);   /* a stick that is no wheel drives no menu either */
    /* the legend names what a wheel types and deletes with: its menu buttons */
    char text[64];
    padkb_legend(&c, 0, text, sizeof text);
    char accept[40], back[40], want[96];
    control_map_source_name(&c.bind[ACT_MENU_ACCEPT][0], 0, accept, sizeof accept);
    control_map_source_name(&c.bind[ACT_MENU_BACK][0], 0, back, sizeof back);
    snprintf(want, sizeof want, "%s Type   %s Delete", accept, back);
    CHECK(strcmp(text, want) == 0);
    /* Menu back on the gear up paddle: the paddle types no more, so the legend names the plain button for it */
    PortControls d = port_controls_defaults();
    d.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
    d.bind[ACT_MENU_BACK][0] = d.bind[ACT_GEAR_UP][0];
    padkb_legend(&d, 0, text, sizeof text);
    CHECK(strcmp(text, "Button 0 Type   Button 9 Delete") == 0);
}

int main(void)
{
    test_a_wheel_drives_the_keyboard();
    test_a_button_held_at_opening_is_ignored_until_let_go();
    test_a_press_gives_one_event_and_a_hold_gives_none_more();
    test_two_buttons_pressed_together_come_one_per_poll();
    test_the_dpad_moves_the_cursor_and_repeats();
    test_the_dpad_held_at_opening_still_moves();
    test_the_button_events_match_the_keyboard();
    test_a_gamepad_becomes_a_mask();
    test_the_bound_pad_types_with_the_menu_accept_and_deletes_with_the_menu_cancel();
    test_the_legend_names_the_bound_buttons();
    return TEST_REPORT();
}
