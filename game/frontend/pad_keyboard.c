#include "game/frontend/pad_keyboard.h"

enum { COLS_MAX = 11, ROWS = 4, SYMBOLS_GRID = PADKB_KEY + 1 };   /* 10 columns and the string's NUL (GCC 15 refuses a 10-char row in a char[10]) */

typedef struct {
    int cols;
    char cell[ROWS][COLS_MAX];   /* capitals; a 0 is a blank cell */
} Grid;

static const Grid GRIDS[] = {
    [PADKB_NAME] = { 10, { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM.'_" } },
    [PADKB_ADDRESS] = { 3, { "123", "456", "789", ".0:" } },
    [PADKB_KEY] = { 10, { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM" } },   /* the last row's three cells are blank */
    /* the name box takes every printable ASCII but % \ / | (text_entry.c); those that are not letters or digits, 28 in 7 columns */
    [SYMBOLS_GRID] = { 7, { "!@#$&*(", ")-=+[]{", "}<>~^_.", ",:;'\"?`" } }
};

static const Grid *grid_of(const PadKb *k) { return &GRIDS[k->symbols ? SYMBOLS_GRID : k->mode]; }

void padkb_open(PadKb *k, PadKbMode mode, int text_len)
{
    k->mode = mode;
    k->col = k->row = 0;
    k->symbols = 0;
    if (text_len > 0) {   /* a box that already holds text opens on OK: the accept button alone takes it as it is */
        k->row = PADKB_ACTION_ROW;
        while (padkb_action(k, k->col) != PADKB_ACT_OK) k->col++;
    }
    k->auto_shift = mode == PADKB_NAME && text_len == 0;
    k->shift = k->auto_shift;
    k->held = PADKB_NO_DIRECTION;
    k->next_ms = 0;
}

int padkb_cols(const PadKb *k) { return grid_of(k)->cols; }
int padkb_rows(const PadKb *k) { (void)k; return ROWS; }

static const PadKbAction LETTERS_ACTIONS[] = { PADKB_ACT_SPACE, PADKB_ACT_SHIFT, PADKB_ACT_SYMBOLS, PADKB_ACT_OK, PADKB_ACT_CANCEL };
static const PadKbAction SYMBOLS_ACTIONS[] = { PADKB_ACT_SPACE, PADKB_ACT_SYMBOLS, PADKB_ACT_OK, PADKB_ACT_CANCEL };
static const PadKbAction FIELD_ACTIONS[] = { PADKB_ACT_OK, PADKB_ACT_CANCEL };

int padkb_actions(const PadKb *k) { return k->mode != PADKB_NAME ? 2 : k->symbols ? 4 : 5; }
PadKbAction padkb_action(const PadKb *k, int i)
{
    return k->mode != PADKB_NAME ? FIELD_ACTIONS[i] : k->symbols ? SYMBOLS_ACTIONS[i] : LETTERS_ACTIONS[i];
}

const char *padkb_action_label(const PadKb *k, int i)
{
    switch (padkb_action(k, i)) {
    case PADKB_ACT_SPACE: return "Space";
    case PADKB_ACT_SHIFT: return "Shift";
    case PADKB_ACT_SYMBOLS: return k->symbols ? "ABC" : "123";
    case PADKB_ACT_OK: return "OK";
    case PADKB_ACT_CANCEL: break;
    }
    return "Cancel";
}

int padkb_cell(const PadKb *k, int col, int row)
{
    if (row >= ROWS) return 0;
    const int c = grid_of(k)->cell[row][col];
    if (c >= 'A' && c <= 'Z' && k->mode == PADKB_NAME && !k->shift) return c + ('a' - 'A');
    return c;
}

/* between the grid's columns and the actions under it: the action at the same place along the row, and the column under an action's middle */
static int action_under(const PadKb *k, int col) { return col * padkb_actions(k) / padkb_cols(k); }
static int column_over(const PadKb *k, int action)
{
    const int cols = padkb_cols(k);
    int col = (action * cols + cols / 2) / padkb_actions(k);
    while (col > 0 && grid_of(k)->cell[ROWS - 1][col] == 0) col--;   /* the key grid's last row is short */
    return col;
}

static void move_in_actions(PadKb *k, int dx, int dy)
{
    const int n = padkb_actions(k);
    if (dy > 0) {
        k->row = 0, k->col = column_over(k, k->col);
        if (grid_of(k)->cell[0][k->col] == 0) k->col = 0;
        return;
    }
    if (dy < 0) {
        k->row = ROWS - 1, k->col = column_over(k, k->col);
        return;
    }
    k->col = (k->col + dx + n) % n;
}

void padkb_move(PadKb *k, int dx, int dy)
{
    const int cols = padkb_cols(k);
    int col = k->col, row = k->row;
    if (row == PADKB_ACTION_ROW) {
        move_in_actions(k, dx, dy);
        return;
    }
    if ((dy > 0 && row == ROWS - 1) || (dy < 0 && row == 0)) {   /* off the grid's edge: onto the actions */
        k->col = action_under(k, col), k->row = PADKB_ACTION_ROW;
        return;
    }
    for (int tries = 0; tries < cols * ROWS; tries++) {   /* past the blank cells, which a grid never fills in a line */
        col = (col + dx + cols) % cols;
        row = (row + dy + ROWS) % ROWS;
        if (grid_of(k)->cell[row][col] != 0) {
            k->col = col, k->row = row;
            return;
        }
    }
}

static void step_of(PadKbDirection d, int *dx, int *dy)
{
    *dx = d == PADKB_RIGHT ? 1 : d == PADKB_LEFT ? -1 : 0;
    *dy = d == PADKB_DOWN ? 1 : d == PADKB_UP ? -1 : 0;
}

int padkb_hold(PadKb *k, PadKbDirection dir, uint32_t now_ms)
{
    int dx, dy;
    if (dir == PADKB_NO_DIRECTION) {
        k->held = PADKB_NO_DIRECTION;
        return 0;
    }
    step_of(dir, &dx, &dy);
    if (dir != k->held) {
        k->held = dir;
        k->next_ms = now_ms + PADKB_REPEAT_DELAY_MS;
        padkb_move(k, dx, dy);
        return 1;
    }
    if (now_ms < k->next_ms) return 0;
    k->next_ms += PADKB_REPEAT_MS;
    if (k->next_ms <= now_ms) k->next_ms = now_ms + PADKB_REPEAT_MS;   /* a late call does not catch up with a burst */
    padkb_move(k, dx, dy);
    return 1;
}

/* what a cell of the action row says */
static PadKbEvent act(PadKb *k, PadKbAction a)
{
    PadKbEvent e = { PADKB_NONE, 0 };
    switch (a) {
    case PADKB_ACT_SPACE: e.kind = PADKB_CHAR, e.cp = ' '; break;
    case PADKB_ACT_SHIFT: k->shift = !k->shift, k->auto_shift = 0; break;
    case PADKB_ACT_SYMBOLS:
        k->symbols = !k->symbols;
        for (int i = 0; i < padkb_actions(k); i++)
            if (padkb_action(k, i) == PADKB_ACT_SYMBOLS) k->col = i;   /* the cursor stays on the toggle, which has moved along */
        break;
    case PADKB_ACT_OK: e.kind = PADKB_ENTER; break;
    case PADKB_ACT_CANCEL: e.kind = PADKB_ESCAPE; break;
    }
    return e;
}

PadKbEvent padkb_button(PadKb *k, PadKbButton button)
{
    PadKbEvent e = { PADKB_NONE, 0 };
    switch (button) {
    case PADKB_BTN_A:
        if (k->row == PADKB_ACTION_ROW) return act(k, padkb_action(k, k->col));
        e.kind = PADKB_CHAR, e.cp = padkb_cell(k, k->col, k->row);
        if (k->auto_shift) k->shift = 0, k->auto_shift = 0;   /* the capital of an empty field is for its first letter */
        break;
    case PADKB_BTN_X: e.kind = PADKB_BACKSPACE; break;
    case PADKB_BTN_Y:
        if (k->mode == PADKB_NAME) e.kind = PADKB_CHAR, e.cp = ' ';
        break;
    case PADKB_BTN_START: e.kind = PADKB_ENTER; break;
    case PADKB_BTN_B:
    case PADKB_BTN_BACK: e.kind = PADKB_ESCAPE; break;
    case PADKB_BTN_LB: e.kind = PADKB_CURSOR_LEFT; break;
    case PADKB_BTN_RB: e.kind = PADKB_CURSOR_RIGHT; break;
    case PADKB_BTN_LT:
    case PADKB_BTN_RT:
        if (k->mode == PADKB_NAME) k->shift = !k->shift, k->auto_shift = 0;
        break;
    }
    return e;
}
