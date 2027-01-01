/* What extras_menu.c (the rows and the keys) and extras_menu_draw.c (the page) share. */
#ifndef TNFS_EXTRAS_MENU_PRIVATE_H
#define TNFS_EXTRAS_MENU_PRIVATE_H

#include "game/frontend/extras_menu.h"

enum { ENTER = 0xd, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, LEFT = 0x4b00, RIGHT = 0x4d00, DOWN = 0x5000,
       PAGE_DOWN = 0x5100 };
enum { MOVED = 0x47, CHOSEN = 0x48, REST = 0x19, WIDE = 0x280, LEFT_BUTTON = 1, RIGHT_BUTTON = 2 };
/* port: the styles, as text.h's TextStyle: 0 cream, 1 yellow, 2 red. A row is yellow while the selection is on it and cream otherwise. */
enum { STYLE_CREAM = 0, STYLE_YELLOW = 1, STYLE_RED = 2, STYLE_DIM = 4 /* TEXT_DIM (text.h) */ };
enum { LABEL_X = 16, VALUE_RIGHT = 600 };
/* port: a sub-screen's rows go at the hub's pitch (24), from SCREEN_TOP: the title's band ends at 95 and the background's own
 * DONE/CANCEL (its CORNERS) start at 430. ROW_TALL, the selection and hit height, is no taller than the pitch, so a selected row's band
 * never reaches the next row. The fallback panel runs that band, 96..422. */
enum { SCREEN_TOP = 112, ROW_PITCH = 24, ROW_TALL = 24, HEADING_GAP = 8, HEADING_UP = 22 };   /* a block's heading: room above it, and its rows this far under it, as Controls Setup's */
enum { PANEL_X0 = 4, PANEL_Y0 = 96, PANEL_X1 = 635, PANEL_Y1 = 422 };
/* the hub's rows at the Controls hub's pitch: the five sub-screens, then a gap, then the three actions. The triangle sits a little right of
 * the values' edge (VALUE_RIGHT) as the Controls hub's does */
enum { HUB_TOP = 108, HUB_PITCH = 24, HUB_ACTIONS_TOP = 252, HUB_ARROW_GAP = 4, LETTERS_MIDDLE = 13 /* graver18's capitals' middle in a line */ };
/* port: the screen's own title where the originals' are: under the logo at the left, its letters' tops on Game
 * Mode's (y 65) -- config_bgnd.c patches the burnt-in one out of (0,60)-(124,94). The sub-screen's name is the subtitle, as on the
 * controls pages: on the line under the title, ending at the rows' right edge (the title, Customize Spirited Drive, is about 440 px wide, so beside it the subtitle would touch it) */
enum { TITLE_X = 8, TITLE_Y = 56, SUBTITLE_RIGHT = 600, SUBTITLE_Y = 92 };
enum { BUTTON_Y = 445, DONE_X = 40, CANCEL_RIGHT = 600, DONE_X1 = 0x141, CANCEL_X0 = 0x143, BUTTONS_Y0 = 432,
       BUTTONS_Y1 = 476 };

enum { NONE = -1 };   /* port: no row selected */

typedef struct Page {
    int level;        /* 0 the hub, 1 a sub-screen */
    int screen;       /* the sub-screen open at level 1, and the hub row it came from */
    int16_t selected; /* a row of the level, or its Done or Cancel (done_of, cancel_of) */
    int redraw, armed;
    int released;     /* the buttons seen up since the last click */
    int back_down;    /* the right button is down: going back waits for it to come up */
    int palette_on;   /* the palette is on the display for the page shown; 0: the next draw goes there through black (the screen opening, a sub-screen's way in and back) */
    int32_t rest;
    int result;   /* 1 Done, 0 Cancel / Escape, -1 still running */
    int confirming;   /* port (modes): the Restore row asks for its second Return; moving off the row forgets it */
    PortExtras *e;   /* port: what a held row depends on, for held_row (the screen's own, set as it opens) */
    int16_t *unlock;
    PortExtras snap;   /* the rows as the open sub-screen found them: its Cancel and Escape put them back */
    int16_t snap_unlock;
    PortExtras *kept;   /* what the hub's Cancel puts back: the rows as the screen opened, or as a sub-screen's Done last saved them */
    int16_t *kept_unlock;
} Page;

/* port: the configuration screens' clean background (config_bgnd.c), composed once as the screen opens and kept for
 * as long as it may be up -- 300 KB, so it is not on the frame. Without it the screen runs over the caller's picture,
 * as it did before. */
typedef struct Bgnd {
    int ready;
    uint8_t pixels[EXTRAS_BGND_W * EXTRAS_BGND_H];
    uint8_t palette[768];
} Bgnd;

extern const char *const EXTRAS_LABEL[EXTRAS_ROWS];

int extras_action_row(int row);
int extras_sharing_of(const PortExtras *e);
int extras_shows_kmh(const PortExtras *e);
int *extras_flag_of(PortExtras *e, int row);
int extras_warrior_by_level(int16_t unlock, int row);
int extras_held_by_edition(const ExtrasMenuOps *o, int row, char out[16]);
int extras_fixed_by_host(const ExtrasMenuOps *o, int row);
void extras_host_value(const ExtrasMenuOps *o, int row, char out[16]);
void extras_value(PortExtras *e, int16_t unlock, int row, char out[16]);
const char *extras_heading_of(int row);
int extras_count_of(const Page *p);
int extras_done_of(const Page *p);
int extras_cancel_of(const Page *p);
int extras_row_of(const Page *p, int index);
int extras_y_of(const Page *p, int index);
const char *extras_held_reason(const ExtrasMenuOps *o, int screen);
int extras_held_row(const Page *p, const ExtrasMenuOps *o, int index);
void extras_background(Bgnd *b, const ExtrasMenuOps *o);
void extras_draw_page(Page *p, PortExtras *e, int16_t unlock, int32_t bank, const Bgnd *b, const ExtrasMenuOps *o);

#endif
