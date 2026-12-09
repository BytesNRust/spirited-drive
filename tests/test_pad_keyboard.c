/* The on-screen pad keyboard's logic (pad_keyboard.h): the grids, the cursor with wrap-around, the buttons' events, the auto capital and the held
 * D-pad's repeat. No drawing here. */
#include "game/frontend/pad_keyboard.h"
#include "test.h"

#include <string.h>

static PadKbEvent press(PadKb *k, PadKbButton b) { return padkb_button(k, b); }

static void move_to(PadKb *k, int col, int row)
{
    k->col = col, k->row = row;
}

static void test_the_name_grid_is_qwerty_with_digits_on_top(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 0);   /* an empty name: the grid shows capitals */
    CHECK_EQ_INT(padkb_cols(&k), 10);
    CHECK_EQ_INT(padkb_rows(&k), 4);
    CHECK_EQ_INT(padkb_cell(&k, 0, 0), '1');
    CHECK_EQ_INT(padkb_cell(&k, 9, 0), '0');
    CHECK_EQ_INT(padkb_cell(&k, 0, 1), 'Q');
    CHECK_EQ_INT(padkb_cell(&k, 9, 1), 'P');
    CHECK_EQ_INT(padkb_cell(&k, 0, 2), 'A');
    CHECK_EQ_INT(padkb_cell(&k, 0, 3), 'Z');
}

static void test_a_name_starts_with_a_capital_then_goes_lower_case(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 0);   /* empty field */
    move_to(&k, 0, 1);
    PadKbEvent e = press(&k, PADKB_BTN_A);
    CHECK_EQ_INT(e.kind, PADKB_CHAR);
    CHECK_EQ_INT(e.cp, 'Q');
    e = press(&k, PADKB_BTN_A);
    CHECK_EQ_INT(e.cp, 'q');   /* the auto capital is used up */
    padkb_open(&k, PADKB_NAME, 3);   /* a field already holding text starts in lower case */
    move_to(&k, 0, 1);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).cp, 'q');
}

static void test_the_triggers_flip_the_case_and_it_stays(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3);
    move_to(&k, 0, 1);
    press(&k, PADKB_BTN_LT);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).cp, 'Q');
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).cp, 'Q');   /* chosen by hand: it stays until flipped back */
    press(&k, PADKB_BTN_RT);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).cp, 'q');
}

static void test_the_cursor_wraps_on_every_edge(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3);
    move_to(&k, 9, 1);
    padkb_move(&k, 1, 0);
    CHECK_EQ_INT(k.col, 0);
    padkb_move(&k, -1, 0);
    CHECK_EQ_INT(k.col, 9);
    move_to(&k, 4, 0);
    padkb_move(&k, 0, -1);
    CHECK_EQ_INT(k.row, 3);
    padkb_move(&k, 0, 1);
    CHECK_EQ_INT(k.row, 0);
}

static void test_the_buttons_give_the_events_of_the_plan(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3);
    CHECK_EQ_INT(press(&k, PADKB_BTN_X).kind, PADKB_BACKSPACE);
    PadKbEvent e = press(&k, PADKB_BTN_Y);
    CHECK_EQ_INT(e.kind, PADKB_CHAR);
    CHECK_EQ_INT(e.cp, ' ');
    CHECK_EQ_INT(press(&k, PADKB_BTN_START).kind, PADKB_ENTER);
    CHECK_EQ_INT(press(&k, PADKB_BTN_B).kind, PADKB_ESCAPE);
    CHECK_EQ_INT(press(&k, PADKB_BTN_BACK).kind, PADKB_ESCAPE);
    CHECK_EQ_INT(press(&k, PADKB_BTN_LB).kind, PADKB_CURSOR_LEFT);
    CHECK_EQ_INT(press(&k, PADKB_BTN_RB).kind, PADKB_CURSOR_RIGHT);
}

static void test_the_address_grid_holds_only_digits_dot_and_colon(void)
{
    PadKb k;
    padkb_open(&k, PADKB_ADDRESS, 0);
    CHECK_EQ_INT(padkb_cols(&k), 3);
    CHECK_EQ_INT(padkb_rows(&k), 4);
    const char *const want = "123456789.0:";
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 3; c++) CHECK_EQ_INT(padkb_cell(&k, c, r), want[r * 3 + c]);
    CHECK_EQ_INT(press(&k, PADKB_BTN_Y).kind, PADKB_NONE);   /* no space in an address */
    press(&k, PADKB_BTN_LT);
    move_to(&k, 0, 0);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).cp, '1');   /* no case to flip */
}

static void test_the_key_grid_is_capitals_digits_and_dash_and_skips_the_blank_cells(void)
{
    PadKb k;
    padkb_open(&k, PADKB_KEY, 0);
    int blanks = 0;
    for (int r = 0; r < padkb_rows(&k); r++)
        for (int c = 0; c < padkb_cols(&k); c++) {
            const int ch = padkb_cell(&k, c, r);
            if (ch == 0) blanks++;
            else CHECK((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || ch == '-');
        }
    CHECK(blanks > 0);
    /* the cursor never rests on a blank: from the last letter on the row of 7 a Right wraps past the blanks */
    move_to(&k, 6, 3);
    CHECK(padkb_cell(&k, 6, 3) != 0);
    padkb_move(&k, 1, 0);
    CHECK(padkb_cell(&k, k.col, k.row) != 0);
    CHECK_EQ_INT(k.row, 3);
    CHECK_EQ_INT(press(&k, PADKB_BTN_Y).kind, PADKB_NONE);
    padkb_move(&k, 0, 1);
    CHECK(padkb_cell(&k, k.col, k.row) != 0);
}

static void test_a_held_direction_moves_at_once_then_after_a_pause_then_fast(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3);
    move_to(&k, 0, 1);
    CHECK_EQ_INT(padkb_hold(&k, PADKB_RIGHT, 1000), 1);   /* the first press */
    CHECK_EQ_INT(k.col, 1);
    CHECK_EQ_INT(padkb_hold(&k, PADKB_RIGHT, 1100), 0);   /* inside the first pause */
    CHECK_EQ_INT(padkb_hold(&k, PADKB_RIGHT, 1000 + PADKB_REPEAT_DELAY_MS), 1);
    CHECK_EQ_INT(k.col, 2);
    CHECK_EQ_INT(padkb_hold(&k, PADKB_RIGHT, 1000 + PADKB_REPEAT_DELAY_MS + PADKB_REPEAT_MS - 1), 0);
    CHECK_EQ_INT(padkb_hold(&k, PADKB_RIGHT, 1000 + PADKB_REPEAT_DELAY_MS + PADKB_REPEAT_MS), 1);
    CHECK_EQ_INT(k.col, 3);
    CHECK_EQ_INT(padkb_hold(&k, PADKB_NO_DIRECTION, 5000), 0);   /* let go */
    CHECK_EQ_INT(padkb_hold(&k, PADKB_LEFT, 5010), 1);   /* a new press starts again at once */
    CHECK_EQ_INT(k.col, 2);
}

int main(void)
{
    test_the_name_grid_is_qwerty_with_digits_on_top();
    test_a_name_starts_with_a_capital_then_goes_lower_case();
    test_the_triggers_flip_the_case_and_it_stays();
    test_the_cursor_wraps_on_every_edge();
    test_the_buttons_give_the_events_of_the_plan();
    test_the_address_grid_holds_only_digits_dot_and_colon();
    test_the_key_grid_is_capitals_digits_and_dash_and_skips_the_blank_cells();
    test_a_held_direction_moves_at_once_then_after_a_pause_then_fast();
    return TEST_REPORT();
}
