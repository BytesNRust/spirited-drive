/* port (pad-only play): the logic of the on-screen pad keyboard for the typed boxes (notes/pad-on-screen-keyboard-plan-2026-12-09.md). No drawing and no
 * input here: the overlay reads the pad, calls this module with what was pressed, and draws the grid and cursor it reports. The cursor stays on the
 * letters; Delete, Space, Enter and Cancel are buttons of the pad, not cells. */
#ifndef TNFS_PAD_KEYBOARD_H
#define TNFS_PAD_KEYBOARD_H

#include <stdint.h>

typedef enum {
    PADKB_NAME,      /* a player or file name: QWERTY with the digits on top, case flipped by the triggers */
    PADKB_ADDRESS,   /* an IP address and port: digits, "." and ":" in a phone's grid */
    PADKB_KEY        /* an invitation key: capitals, digits and "-" */
} PadKbMode;

typedef enum {
    PADKB_BTN_A, PADKB_BTN_B, PADKB_BTN_X, PADKB_BTN_Y, PADKB_BTN_START, PADKB_BTN_BACK,
    PADKB_BTN_LB, PADKB_BTN_RB, PADKB_BTN_LT, PADKB_BTN_RT
} PadKbButton;

typedef enum {
    PADKB_NONE, PADKB_CHAR, PADKB_BACKSPACE, PADKB_ENTER, PADKB_ESCAPE, PADKB_CURSOR_LEFT, PADKB_CURSOR_RIGHT
} PadKbEventKind;

typedef struct {
    PadKbEventKind kind;
    int cp;   /* the character, for PADKB_CHAR */
} PadKbEvent;

typedef enum { PADKB_NO_DIRECTION, PADKB_LEFT, PADKB_RIGHT, PADKB_UP, PADKB_DOWN } PadKbDirection;

enum { PADKB_REPEAT_DELAY_MS = 300, PADKB_REPEAT_MS = 60 };   /* a held direction: the first repeat after the delay, then every REPEAT */

/* The row under the grid holds the buttons a pad with only "type" and "delete" lacks, as cells: Space, Shift and 123/ABC (names), OK and Cancel. 123 swaps the keys for the symbols the name box takes (ABC swaps back). The cursor
 * reaches it with Up from the top row or Down from the last (row PADKB_ACTION_ROW; its col counts the actions, not the grid's columns). */
enum { PADKB_ACTION_ROW = 4 };
typedef enum { PADKB_ACT_SPACE, PADKB_ACT_SHIFT, PADKB_ACT_SYMBOLS, PADKB_ACT_OK, PADKB_ACT_CANCEL } PadKbAction;

typedef struct {
    PadKbMode mode;
    int col, row;      /* the cursor: always on a cell with a character, or on an action (row PADKB_ACTION_ROW) */
    int shift;         /* capitals (names only) */
    int symbols;       /* the symbols' grid instead of the letters' (names only) */
    int auto_shift;    /* the shift is the automatic capital of an empty field: used up by the first character */
    PadKbDirection held;
    uint32_t next_ms;  /* when a held direction moves again */
} PadKb;

/* The keyboard for a field of `mode` that holds `text_len` characters: a name starts in capitals when the field is empty. */
void padkb_open(PadKb *k, PadKbMode mode, int text_len);

int padkb_cols(const PadKb *k);
int padkb_rows(const PadKb *k);
/* The cells of the action row (a name: Space, Shift, 123, OK, Cancel, or Space, ABC, OK, Cancel on the symbols; elsewhere OK, Cancel) and the one at `i`,
 * and the text it shows. */
int padkb_actions(const PadKb *k);
PadKbAction padkb_action(const PadKb *k, int i);
const char *padkb_action_label(const PadKb *k, int i);
/* The character of a cell as it is typed now (case included); 0 for a blank cell. */
int padkb_cell(const PadKb *k, int col, int row);

/* One step of the cursor, wrapping at the edges and passing blank cells. */
void padkb_move(PadKb *k, int dx, int dy);
/* The pad's direction held at `now_ms` (PADKB_NO_DIRECTION: let go): moves at the first press, after PADKB_REPEAT_DELAY_MS, then every
 * PADKB_REPEAT_MS. 1 when the cursor moved. */
int padkb_hold(PadKb *k, PadKbDirection dir, uint32_t now_ms);

/* A button pressed: A types the cell under the cursor (on the action row, does what the cell says), X deletes, Y types a space (not in an address or a key), Start is Enter, B and Back are
 * Escape, LB and RB move the text's cursor, LT and RT flip the case (names only). */
PadKbEvent padkb_button(PadKb *k, PadKbButton button);

#endif
