#include "game/frontend/pad_keyboard.h"

enum { COLS_MAX = 11, ROWS = 4 };   /* 10 columns and the string's NUL (GCC 15 refuses a 10-char row in a char[10]) */

typedef struct {
    int cols;
    char cell[ROWS][COLS_MAX];   /* capitals; a 0 is a blank cell */
} Grid;

static const Grid GRIDS[] = {
    [PADKB_NAME] = { 10, { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM.'_" } },
    [PADKB_ADDRESS] = { 3, { "123", "456", "789", ".0:" } },
    [PADKB_KEY] = { 10, { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM" } }   /* the last row's three cells are blank */
};

void padkb_open(PadKb *k, PadKbMode mode, int text_len)
{
    k->mode = mode;
    k->col = k->row = 0;
    k->auto_shift = mode == PADKB_NAME && text_len == 0;
    k->shift = k->auto_shift;
    k->held = PADKB_NO_DIRECTION;
    k->next_ms = 0;
}

int padkb_cols(const PadKb *k) { return GRIDS[k->mode].cols; }
int padkb_rows(const PadKb *k) { (void)k; return ROWS; }

int padkb_cell(const PadKb *k, int col, int row)
{
    const int c = GRIDS[k->mode].cell[row][col];
    if (c >= 'A' && c <= 'Z' && k->mode == PADKB_NAME && !k->shift) return c + ('a' - 'A');
    return c;
}

void padkb_move(PadKb *k, int dx, int dy)
{
    const int cols = padkb_cols(k);
    int col = k->col, row = k->row;
    for (int tries = 0; tries < cols * ROWS; tries++) {   /* past the blank cells, which a grid never fills in a line */
        col = (col + dx + cols) % cols;
        row = (row + dy + ROWS) % ROWS;
        if (GRIDS[k->mode].cell[row][col] != 0) {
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

PadKbEvent padkb_button(PadKb *k, PadKbButton button)
{
    PadKbEvent e = { PADKB_NONE, 0 };
    switch (button) {
    case PADKB_BTN_A:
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
