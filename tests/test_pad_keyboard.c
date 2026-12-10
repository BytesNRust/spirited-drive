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
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;   /* a field already holding text starts in lower case */
    move_to(&k, 0, 1);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).cp, 'q');
}

static void test_the_triggers_flip_the_case_and_it_stays(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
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
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    move_to(&k, 9, 1);
    padkb_move(&k, 1, 0);
    CHECK_EQ_INT(k.col, 0);
    padkb_move(&k, -1, 0);
    CHECK_EQ_INT(k.col, 9);
    move_to(&k, 4, 0);
    padkb_move(&k, 0, -1);
    CHECK_EQ_INT(k.row, PADKB_ACTION_ROW);   /* the action row hangs under the grid: Up from the top reaches it */
    padkb_move(&k, 0, 1);
    CHECK_EQ_INT(k.row, 0);
}

static void test_the_action_row_holds_the_buttons_a_two_button_pad_lacks(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    CHECK_EQ_INT(padkb_actions(&k), 5);
    CHECK_EQ_INT(padkb_action(&k, 0), PADKB_ACT_SPACE);
    CHECK_EQ_INT(padkb_action(&k, 1), PADKB_ACT_SHIFT);
    CHECK_EQ_INT(padkb_action(&k, 2), PADKB_ACT_SYMBOLS);
    CHECK_EQ_INT(padkb_action(&k, 3), PADKB_ACT_OK);
    CHECK_EQ_INT(padkb_action(&k, 4), PADKB_ACT_CANCEL);
    padkb_open(&k, PADKB_ADDRESS, 0);
    CHECK_EQ_INT(padkb_actions(&k), 2);   /* no space and no case in an address or a key */
    CHECK_EQ_INT(padkb_action(&k, 0), PADKB_ACT_OK);
    CHECK_EQ_INT(padkb_action(&k, 1), PADKB_ACT_CANCEL);
    padkb_open(&k, PADKB_KEY, 0);
    CHECK_EQ_INT(padkb_actions(&k), 2);
}

static void test_the_cursor_goes_down_into_the_action_row_under_its_column_and_back_up(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    move_to(&k, 0, 3);
    padkb_move(&k, 0, 1);
    CHECK_EQ_INT(k.row, PADKB_ACTION_ROW);
    CHECK_EQ_INT(k.col, 0);   /* the left end of the grid: the first action */
    move_to(&k, 9, 3);
    padkb_move(&k, 0, 1);
    CHECK_EQ_INT(k.col, 4);   /* the right end: the last action */
    padkb_move(&k, 0, -1);
    CHECK_EQ_INT(k.row, 3);
    CHECK(k.col >= 7);   /* back up under the action, at the right */
    CHECK(padkb_cell(&k, k.col, k.row) != 0);
    move_to(&k, 1, PADKB_ACTION_ROW);
    for (int i = 0; i < 4; i++) padkb_move(&k, 1, 0);
    CHECK_EQ_INT(k.col, 0);   /* Right wraps inside the actions */
    padkb_move(&k, -1, 0);
    CHECK_EQ_INT(k.col, 4);
}

/* every printable ASCII the name box takes (text_entry.c: 0x20..0x7e but % \\ / |) and nothing else */
static void test_the_symbols_grid_holds_every_symbol_the_name_box_takes(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    move_to(&k, 2, PADKB_ACTION_ROW);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).kind, PADKB_NONE);   /* the 123 cell switches the grid and types nothing */
    CHECK_EQ_INT(k.row, PADKB_ACTION_ROW);
    CHECK_EQ_INT(padkb_actions(&k), 4);   /* Space, ABC, OK, Cancel: no case to flip */
    CHECK_EQ_INT(padkb_action(&k, 1), PADKB_ACT_SYMBOLS);
    CHECK_EQ_INT(k.col, 1);   /* the cursor stays on the toggle, which moved */
    CHECK(strcmp(padkb_action_label(&k, 1), "ABC") == 0);
    char seen[128] = { 0 };
    for (int r = 0; r < padkb_rows(&k); r++)
        for (int c = 0; c < padkb_cols(&k); c++) {
            const int ch = padkb_cell(&k, c, r);
            if (ch == 0) continue;
            CHECK(ch > 0x20 && ch < 0x7f);
            CHECK(!(ch >= '0' && ch <= '9') && !(ch >= 'A' && ch <= 'Z') && !(ch >= 'a' && ch <= 'z'));
            CHECK(strchr("%\\/|", ch) == NULL);   /* the four the box refuses */
            CHECK_EQ_INT(seen[ch], 0);
            seen[ch] = 1;
        }
    for (int ch = 0x21; ch < 0x7f; ch++) {
        if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || strchr("%\\/|", ch) != NULL) continue;
        CHECK_EQ_INT(seen[ch], 1);
    }
    padkb_move(&k, 0, -1);
    CHECK(padkb_cell(&k, k.col, k.row) != 0);
    move_to(&k, 1, PADKB_ACTION_ROW);
    press(&k, PADKB_BTN_A);   /* ABC: back to the letters */
    CHECK_EQ_INT(padkb_actions(&k), 5);
    CHECK_EQ_INT(k.col, 2);
    CHECK(strcmp(padkb_action_label(&k, 2), "123") == 0);
    CHECK_EQ_INT(padkb_cell(&k, 0, 0), '1');
}

static void test_an_address_or_a_key_has_no_symbols(void)
{
    PadKb k;
    padkb_open(&k, PADKB_KEY, 0);
    for (int i = 0; i < padkb_actions(&k); i++) CHECK(padkb_action(&k, i) != PADKB_ACT_SYMBOLS);
}

static void test_the_key_keyboard_goes_down_from_its_short_row_to_an_action(void)
{
    PadKb k;
    padkb_open(&k, PADKB_KEY, 0);
    move_to(&k, 6, 3);
    padkb_move(&k, 0, 1);
    CHECK_EQ_INT(k.row, PADKB_ACTION_ROW);
    CHECK(k.col >= 0 && k.col < padkb_actions(&k));
}

static void test_a_on_an_action_does_what_the_button_would(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
    move_to(&k, 0, PADKB_ACTION_ROW);
    PadKbEvent e = press(&k, PADKB_BTN_A);
    CHECK_EQ_INT(e.kind, PADKB_CHAR);
    CHECK_EQ_INT(e.cp, ' ');
    move_to(&k, 1, PADKB_ACTION_ROW);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).kind, PADKB_NONE);   /* Shift flips the case and types nothing */
    CHECK_EQ_INT(padkb_cell(&k, 0, 1), 'Q');
    move_to(&k, 3, PADKB_ACTION_ROW);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).kind, PADKB_ENTER);
    move_to(&k, 4, PADKB_ACTION_ROW);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).kind, PADKB_ESCAPE);
    padkb_open(&k, PADKB_KEY, 0);
    move_to(&k, 0, PADKB_ACTION_ROW);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).kind, PADKB_ENTER);
    move_to(&k, 1, PADKB_ACTION_ROW);
    CHECK_EQ_INT(press(&k, PADKB_BTN_A).kind, PADKB_ESCAPE);
}

static void test_the_buttons_give_the_events_of_the_plan(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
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
}

static void test_a_held_direction_moves_at_once_then_after_a_pause_then_fast(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3), k.row = k.col = 0;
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

static void test_a_box_with_text_opens_on_ok_and_an_empty_one_on_the_first_key(void)
{
    PadKb k;
    padkb_open(&k, PADKB_NAME, 3);
    CHECK_EQ_INT(k.row, PADKB_ACTION_ROW);
    CHECK_EQ_INT(padkb_action(&k, k.col), PADKB_ACT_OK);
    CHECK_EQ_INT(padkb_button(&k, PADKB_BTN_A).kind, PADKB_ENTER);   /* accept alone takes the text as it is */
    padkb_open(&k, PADKB_KEY, 5);
    CHECK_EQ_INT(padkb_action(&k, k.col), PADKB_ACT_OK);
    padkb_open(&k, PADKB_ADDRESS, 9);
    CHECK_EQ_INT(padkb_action(&k, k.col), PADKB_ACT_OK);
    padkb_open(&k, PADKB_NAME, 0);
    CHECK_EQ_INT(k.row, 0);
    CHECK_EQ_INT(k.col, 0);
}

int main(void)
{
    test_a_box_with_text_opens_on_ok_and_an_empty_one_on_the_first_key();
    test_the_name_grid_is_qwerty_with_digits_on_top();
    test_a_name_starts_with_a_capital_then_goes_lower_case();
    test_the_triggers_flip_the_case_and_it_stays();
    test_the_cursor_wraps_on_every_edge();
    test_the_action_row_holds_the_buttons_a_two_button_pad_lacks();
    test_the_cursor_goes_down_into_the_action_row_under_its_column_and_back_up();
    test_the_symbols_grid_holds_every_symbol_the_name_box_takes();
    test_an_address_or_a_key_has_no_symbols();
    test_the_key_keyboard_goes_down_from_its_short_row_to_an_action();
    test_a_on_an_action_does_what_the_button_would();
    test_the_buttons_give_the_events_of_the_plan();
    test_the_address_grid_holds_only_digits_dot_and_colon();
    test_the_key_grid_is_capitals_digits_and_dash_and_skips_the_blank_cells();
    test_a_held_direction_moves_at_once_then_after_a_pause_then_fast();
    return TEST_REPORT();
}
