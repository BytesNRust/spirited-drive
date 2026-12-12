/* port: the controls screen's additions; see controls_plus.h. Page 2 lists the keyboard's driving keys, page 3 the
 * game controller's actions with their sources and "Defaults", page 4 its dead zone, sensitivity, force feedback and "Defaults"; the
 * pages 2..4 say under the title which device they set. Each page is a loop over the same ops as
 * controls_menu.c (00413cb0) and behaves like it: the arrows move, Space / Enter / the left button choose, Escape
 * cancels, the idle deadline and the right button leave. */
#include "game/frontend/controls_plus.h"

#include "game/frontend/controls_calibrate.h"

#include "game/frontend/page_arrows.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "game/sys/port_log.h"

enum { ENTER = 0xd, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, LEFT = 0x4b00, RIGHT = 0x4d00, DOWN = 0x5000,
       INSERT = 0x5200, DELETE = 0x5300, LEFT_BUTTON = 1, RIGHT_BUTTON = 2 };
enum { MOVED = 0x47, CHOSEN = 0x48, WAIT = 0x2ee0, CAPTURE_WAIT = 500, REST = 0x19, WIDE = 0x280 };
#define PROMPT_LONG "Press a button or move an axis..."
#define PROMPT_SHORT "Press a button or axis..."
enum { PROMPT_GAP = 16 };   /* the room kept between a label and the prompt that follows it */
enum { STYLE_CREAM = 0, STYLE_YELLOW = 1, STYLE_RED = 2, STYLE_DIM = 4, STYLE_WHITE = 3, LABEL_X = 16, VALUE_RIGHT = 600, STEP = 5, FORCE_FINE = 20 };
enum { PAGES = 4, HUB_PAGE = 0, KEYBOARD_PAGE = 1, ACTION_PAGE = 2, TUNE_PAGE = 3, HOTKEY_PAGE = 4, FORCE_PAGE = 5, HELP_PAGE = 6, SETUP_PAGES = 5, CALIBRATE_PAGE = 7, FORCE_ROWS = 2, PEDAL_ROWS = 4 };   /* PAGES: the page indicator's count (the exe's three); the setup pages are the four after the hub (the hotkey buttons the last) and the help page follows them */
/* the hub's rows (Controls Setup, level 1): the device, Test (the last button or axis moved, live), the four pages (each with its summary and a triangle) and Restore all defaults.
 * Test can have the focus: a controller's accept and cancel buttons then do nothing but show on its line, so every button can be tried */
enum { HUB_DEVICE, HUB_TEST, HUB_CALIBRATE, HUB_KEYBOARD, HUB_HELP, HUB_BUTTONS, HUB_TUNING, HUB_HOTKEYS, HUB_FORCE, HUB_RESTORE, HUB_ROWS };   /* HUB_HELP is the keyboard hotkeys' row: read only, it opens the help page */
static const int HUB_Y[HUB_ROWS] = { 116, 138, 160, 190, 218, 246, 274, 302, 326, 376 };   /* Restore all defaults a blank row below the pages */
/* the page each of the hub's page rows opens (0: not a page row) */
static const int HUB_ROW_PAGE[HUB_ROWS] = { 0, 0, CALIBRATE_PAGE, KEYBOARD_PAGE, HELP_PAGE, ACTION_PAGE, TUNE_PAGE, HOTKEY_PAGE, FORCE_PAGE, 0 };
enum { HUB_TEST_Y = 138, HUB_HEADER_CONTROLLER_Y = 100, HUB_HEADER_SETUP_Y = 172, HUB_PITCH = 24, HUB_ARROW_GAP = 4,
       HUB_CALIBRATE_SHIFT = 18 };
/* the device each page is for, under the title */
enum { SUBTITLE_RIGHT = 600, SUBTITLE_Y = 64 };   /* on the title's line, to its right: the rows' right edge; 64 puts the small capitals' body (y 72..81) at the title's (69..83) */
static const char *const SUBTITLE[SETUP_PAGES] = { "Keyboard", "Game controller", "Game controller", "Game controller", "Game controller" };
/* the title where the configuration screens' are (extras_menu.c's and graphics_own.c's TITLE_X, TITLE_Y) */
enum { TITLE_X = 8, TITLE_Y = 56 };
static const char *const TITLE = "Controls Setup";   /* title case: the title art's letters are the CD's own */
/* the rows: a line per row and per group header, 21 apart, a group after the first 8 lower; the second group's last row
 * is at y 402 at most, so the page stays between the title's band and the buttons' (96..430) */
enum { ROW_TOP = 100, ROW_PITCH = 21, ROW_TALL = 19, GROUP_GAP = 8, DEFAULTS_GAP = 14,
       LETTERS_MIDDLE = 13 };   /* graver18's capitals are y 5..21 of the line: their middle, where a triangle beside a row is centred */
/* the tuning page's rows are as far apart as its '%' needs: graver18's reaches y 5..21 of its line, and the smooth draw
 * keeps its shadow and the background's cover (own_plus_text, 6 of room) below that, which the next row's cover
 * would cut off at 21 apart. The page has only five lines, so it has the room. */
enum { TUNE_PITCH = 28, HOTKEY_PITCH = 20, HOTKEY_DEFAULTS_GAP = 6 };
/* the actions each bind page shows, in its order. The buttons page is the keyboard's list; Pause and the race menu are the race's keys, with the hotkeys */
static const PortAction BUTTON_ROWS[] = { ACT_STEER_LEFT, ACT_STEER_RIGHT, ACT_GAS, ACT_BRAKE, ACT_GEAR_UP, ACT_GEAR_DOWN,
                                          ACT_HANDBRAKE, ACT_HORN, ACT_CAMERA, ACT_NITRO, ACT_LOOK_BACK };   /* Look back last: it may be hidden */
static const PortAction HOTKEY_ROWS[] = { ACT_MIRROR, ACT_RADAR, ACT_VIEW_DISTANCE, ACT_SOUND, ACT_MARKERS, ACT_HUD, ACT_TOP_ROW, ACT_REPLAY, ACT_STATS,
                                          ACT_DASH_MAP, ACT_PAUSE, ACT_RACE_MENU, ACT_NEXT_CAR, ACT_PREV_CAR };
enum { BUTTON_COUNT = sizeof BUTTON_ROWS / sizeof BUTTON_ROWS[0], HOTKEY_BINDS = sizeof HOTKEY_ROWS / sizeof HOTKEY_ROWS[0] };
/* each page's two groups: the rows in each, and their headers (NULL none). The hotkeys page is one group, Defaults included.
 * Indexed by page - KEYBOARD_PAGE. */
static const int GROUP_ROWS[SETUP_PAGES][2] = { { 6, 6 }, { 6, 6 }, { TUNE_COUNT, 1 }, { HOTKEY_BINDS + 1, 0 }, { FORCE_ROWS, PEDAL_ROWS + 1 } };
static const char *const GROUP_HEADER[SETUP_PAGES][2] = { { "Driving", "Other" }, { "Driving", "Other" },
                                                          { "Tuning", NULL }, { "In-race hotkeys", NULL }, { "Feedback strength", "Pedals" } };
/* Done and Cancel as the original's (00413aa0, 00463f80's calls) */
enum { DONE_X = 50, CANCEL_X = 565, ITEMS_Y = 450 };

/* the small notes beside two rows' labels: these controls do nothing without their switch. Lower than the label, so the two share a baseline at their sizes */
static const char *const NITRO_NOTE = "only when cheat enabled";
static const char *const LOOK_BACK_NOTE = "only with 360 camera";
static const char *const RESTOMOD_NOTE = "only in Restomod";
enum { NOTE_GAP = 12, NOTE_DROP = 6 };

/* the live bars under the tuning rows: a label and a track of 12 high a pitch apart; the fill runs from the track's middle
 * (steering) or left end (a pedal) to the value */
enum { BAR_TOP = 352, BAR_PITCH = 29, BAR_H = 24, BAR_INSET = 4, BAR_X0 = 190, BAR_X1 = VALUE_RIGHT };   /* sliders as tall as the Audio screen's */
static const char *const BAR_LABEL[BAR_COUNT] = { "Steering", "Throttle", "Brake" };

static const char *const TUNE_LABEL[TUNE_ALL] = { "Steering preset", "Dead zone", "Sensitivity", "End stop", "Linearity", "Speed steering", "Force feedback", "Rumble", "Gas dead zone", "Gas end stop", "Brake dead zone", "Brake end stop" };
static const char *const PRESET_NAME[PRESET_COUNT] = { "Auto", "Original", "Modern" };
static const int TUNE_MIN[TUNE_ALL] = { PRESET_AUTO, 0, 50, 50, 100, 0, 0, 0, 0, 50, 0, 50 };
static const int TUNE_MAX[TUNE_ALL] = { PRESET_COUNT - 1, 50, 200, 100, 300, 100, 100, 100, 50, 100, 50, 100 };
static const int TUNE_STEP[TUNE_ALL] = { 1, STEP, STEP, STEP, STEP, STEP, STEP, STEP, STEP, STEP, STEP, STEP };
static const int TUNE_NEUTRAL[TUNE_ALL] = { PRESET_AUTO, 0, 100, 100, 100, 0, 100, 100, 0, 100, 0, 100 };   /* what a zero-initialised or out-of-range field counts as */

static int *tune_field(PortControls *c, int which)
{
    int *v = which == TUNE_PRESET ? &c->preset : which == TUNE_DEADZONE ? &c->deadzone : which == TUNE_SENSITIVITY ? &c->sensitivity
             : which == TUNE_ENDSTOP ? &c->endstop : which == TUNE_LINEARITY ? &c->linearity : which == TUNE_SPEED ? &c->speedsteer : which == TUNE_RUMBLE ? &c->rumble_strength : which == TUNE_FORCE ? &c->ffb_strength
             : which == TUNE_GAS_DEADZONE ? &c->pedal[PEDAL_GAS].deadzone : which == TUNE_GAS_ENDSTOP ? &c->pedal[PEDAL_GAS].endstop
             : which == TUNE_BRAKE_DEADZONE ? &c->pedal[PEDAL_BRAKE].deadzone : &c->pedal[PEDAL_BRAKE].endstop;
    if ((which == TUNE_ENDSTOP || which == TUNE_LINEARITY || which == TUNE_PRESET || which == TUNE_GAS_ENDSTOP || which == TUNE_BRAKE_ENDSTOP) && (*v < TUNE_MIN[which] || *v > TUNE_MAX[which])) *v = TUNE_NEUTRAL[which];   /* zero-initialised: the whole travel, a linear stick, the device's own preset */
    return v;
}

static int tune_value(const PortControls *c, int which)
{
    const int v = which == TUNE_PRESET ? c->preset : which == TUNE_DEADZONE ? c->deadzone : which == TUNE_SENSITIVITY ? c->sensitivity
                  : which == TUNE_ENDSTOP ? c->endstop : which == TUNE_LINEARITY ? c->linearity : which == TUNE_SPEED ? c->speedsteer : which == TUNE_RUMBLE ? c->rumble_strength : which == TUNE_FORCE ? c->ffb_strength
                  : which == TUNE_GAS_DEADZONE ? c->pedal[PEDAL_GAS].deadzone : which == TUNE_GAS_ENDSTOP ? c->pedal[PEDAL_GAS].endstop
                  : which == TUNE_BRAKE_DEADZONE ? c->pedal[PEDAL_BRAKE].deadzone : c->pedal[PEDAL_BRAKE].endstop;
    return (which == TUNE_ENDSTOP || which == TUNE_LINEARITY || which == TUNE_PRESET || which == TUNE_GAS_ENDSTOP || which == TUNE_BRAKE_ENDSTOP) && (v < TUNE_MIN[which] || v > TUNE_MAX[which]) ? TUNE_NEUTRAL[which] : v;
}

int controls_plus_bar(const PortControls *c, const RawPad *raw, int bar)
{
    if (c == NULL || raw == NULL || bar < 0 || bar >= BAR_COUNT) return 0;
    const VirtualPad v = control_map_apply(c, raw);
    if (bar == BAR_STEER) return (int)((v.axis[0] - 0x8000) * 100 / 0x8000);
    const int32_t released = 0xffff, at = v.axis[bar == BAR_GAS ? 2 : 3];
    return (int)((released - at) * 100 / released);
}

int controls_plus_tune(PortControls *c, int which, int direction)
{
    if (which < 0 || which >= TUNE_ALL) return 0;
    int *v = tune_field(c, which);
    const int fine = which == TUNE_FORCE && (direction < 0 ? *v <= FORCE_FINE : *v < FORCE_FINE);   /* port: the force moves 1 % at a time below 20 % */
    int next = *v + (direction < 0 ? -1 : 1) * (fine ? 1 : TUNE_STEP[which]);
    if (next < TUNE_MIN[which]) next = TUNE_MIN[which];
    if (next > TUNE_MAX[which]) next = TUNE_MAX[which];
    const int moved = next != *v;
    *v = next;
    if (moved) c->custom = 1;
    return moved;
}

void controls_plus_tune_text(const PortControls *c, int which, char out[16])
{
    out[0] = '\0';
    if (which < 0 || which >= TUNE_ALL) return;
    const int v = tune_value(c, which);
    if (which == TUNE_PRESET) snprintf(out, 16, "%s", PRESET_NAME[v]);
    else if (which == TUNE_LINEARITY) snprintf(out, 16, "%d.%02d", v / 100, v % 100);   /* the curve's exponent */
    else snprintf(out, 16, "%d%%", v);
}

/* the page indicator's words: over the clean background on pages 2 and 3 (put back under them), plain on page 1, which is
 * the exe's own picture */
static PageNavOps nav_ops(const ControlsMenuOps *o, int clean)
{
    const int smooth = clean && o->plus_text_smooth != NULL;
    const PageNavOps n = { o->ctx, smooth ? o->plus_text_smooth : o->plus_text, o->plus_text_width,
                           o->pointer_in_rect, o->plus_arrow_size, o->plus_arrow, o->plus_nav_text, smooth };
    return n;
}

void controls_plus_nav(const ControlsMenuOps *o, int page, int lit)
{
    const PageNavOps nav = nav_ops(o, page > 0);
    page_nav_draw(&nav, page, PAGES, lit);
}

int controls_plus_nav_lit(const ControlsMenuOps *o, int page)
{
    const PageNavOps nav = nav_ops(o, page > 0);
    return page_nav_lit(&nav, page, PAGES);
}

int controls_plus_nav_hit(const ControlsMenuOps *o)
{
    return o->pointer_in_rect(o->ctx, CONTROLS_NAV_X0, CONTROLS_NAV_X1, CONTROLS_NAV_Y0, CONTROLS_NAV_Y1);
}

/* the clean configuration background, composed once as the pages open (plus_bgnd); `ready` 0 when there is none, and
 * the exe's own picture is what shows */
typedef struct Bgnd {
    int ready;
    uint8_t pixels[CONTROLS_BGND_W * CONTROLS_BGND_H];
    uint8_t palette[768];
} Bgnd;

typedef struct Run {
    int bar[BAR_COUNT];      /* the tuning page's live bars as last drawn (controls_plus_bar) */
    int page;                /* KEYBOARD_PAGE, ACTION_PAGE or TUNE_PAGE */
    int selected;
    int redraw, armed, released;
    int32_t rest;
    int capturing;           /* the row whose value is asked for, -1 for none */
    int have_pad;            /* a pad or wheel is plugged in (while a source is asked for) */
    int gamepad;             /* the device's numbers are SDL_Gamepad's (or none is plugged in) */
    int result;              /* a ControlsPageResult once it is left, -1 until then */
    int32_t bank;            /* the controls' own art: the picture when there is no clean background */
    int32_t options;         /* option/options.qfs: DONE and CANCEL's lit and dark art */
    const Bgnd *bgnd;
    int palette_on;          /* the clean background's palette put on the display, once: the pages share it */
    int fade;                /* the next draw is of another page: it fades through black, as the other menus' screens do */
    char start_guid[PAD_GUID_SIZE];   /* the device chosen when the screen opened: the hub's Cancel puts the game back on it */
    PortControls entry;      /* the controls as the page opened (level 2): Cancel puts them back */
    RawPad test_rest;        /* the Test row: the pad at rest when the screen opened, what is moved is read against it */
    int test_have;           /* a pad was there to read */
    int pad_down;            /* a button of the pad is held (read by the hub's poll) */
    ControlSource test_last; /* the last source moved, kind SRC_NONE until one is */
    int hide_look_back;   /* ControlsPlus's */
    int restomod;         /* ControlsPlus's: the mode, for the help page's keys */
    int key_defaults[PKEY_COUNT];   /* config.dat's keys (the exe's page 1), what the keyboard has until it is the player's */
    const char *notice;      /* a key refused in the capture, shown in the row */
    int cal_kind;            /* what the Calibrate page can show of the device now (controls_calibrate.h's CAL_*) */
    int three;               /* kept for the callers' state; the hub is the first level either way */
    int calibrate_row;       /* ControlsPlus's */
    CalPage cal;             /* the Calibrate page's */
} Run;

/* the help page, "Keyboard hotkeys": the race's own keys (fixed; docs/keys.md has them all), read only. Restomod's are left out of the other modes, where they do nothing;
 * `other` is a row's label in those modes when it differs (F7: Restomod's HUD cycle, the original's top row on and off) */
typedef struct HotKey { const char *what, *key; int restomod; const char *other; } HotKey;
#ifdef __APPLE__
#define FULL_SCREEN_KEY "Cmd+Ctrl+F"
#else
#define FULL_SCREEN_KEY "Alt+Enter"
#endif
static const HotKey HOTKEYS[] = {
    { "Full screen", FULL_SCREEN_KEY, 0, NULL },   /* first: its key is the longest, and the top rows are above the background's "&" */
    { "Rear-view mirror", "F1", 1, NULL }, { "Police radar", "F2", 1, NULL }, { "View distance", "F3", 0, NULL }, { "Sound on and off", "F5", 0, NULL },
    { "Rival car markers", "F6", 0, NULL }, { "Cycle HUDs and dials on and off", "F7", 0, "Top HUD on and off" }, { "Top HUD layout", "F8", 0, NULL }, { "Replay of this race", "F9", 0, NULL },
    { "3D render stats", "F12", 1, NULL }, { "Dash map", "M", 0, NULL }, { "Pause", "P", 0, NULL }, { "Race menu", "Esc", 0, NULL } };
enum { HOTKEY_COUNT = sizeof HOTKEYS / sizeof HOTKEYS[0], HOTKEY_HEADER_Y = 100, HOTKEY_FIRST_Y = 121 };   /* the keys: one column, left aligned, clear of the longest label (to x 262) and, below y 240, ending before the background's big "&" (from x 410); the one long key, Full screen's, is the first row, above the "&" */

/* the keyboard's keys shown: Look back is the last */
static int key_rows(const Run *r) { return PKEY_COUNT - r->hide_look_back; }
/* the controller's actions shown, Defaults the row after them (Analog steering has no row: Steer left and right take a stick's halves) */
static int action_rows(const Run *r) { return BUTTON_COUNT - r->hide_look_back; }
/* the controller hotkeys page: one row a hotkey, Defaults the row after them */
static int hotkey_rows(void) { return HOTKEY_BINDS; }
/* the pages of value rows (the tuning page, the Force feedback page), how many rows each has before Defaults, and the tune id of a row */
static int tune_page(const Run *r) { return r->page == TUNE_PAGE || r->page == FORCE_PAGE; }
static int tune_rows(const Run *r) { return r->page == FORCE_PAGE ? FORCE_ROWS + PEDAL_ROWS : TUNE_COUNT; }
static int tune_id(const Run *r, int row) { return r->page == FORCE_PAGE ? TUNE_COUNT + row : row; }
/* the pages whose rows are controller bindings, and how many */
static int bind_page(const Run *r) { return r->page == ACTION_PAGE || r->page == HOTKEY_PAGE; }
static int bind_rows(const Run *r) { return r->page == HOTKEY_PAGE ? hotkey_rows() : action_rows(r); }

/* a hub row on the screen (0 the first) as its HUB_ id and back: without the Calibrate row the ids after it are one up */
static int hub_id(const Run *r, int row) { return !r->calibrate_row && row >= HUB_CALIBRATE ? row + 1 : row; }
static int hub_row(const Run *r, int id) { return !r->calibrate_row && id > HUB_CALIBRATE ? id - 1 : id; }
/* with the Calibrate row the rows below it, and the "Set up" header, are that much lower */
static int hub_shift(const Run *r, int id) { return r->calibrate_row && id > HUB_CALIBRATE ? HUB_CALIBRATE_SHIFT : 0; }

/* the rows before Done: the keyboard's keys and Defaults, the actions and Defaults, the tuning rows and Defaults */
static int rows(const Run *r)
{
    if (r->page == HUB_PAGE) return HUB_ROWS - !r->calibrate_row;
    if (r->page == HELP_PAGE || r->page == CALIBRATE_PAGE) return 0;   /* read only: Done and Cancel are all there is to select */
    return r->page == KEYBOARD_PAGE ? key_rows(r) + 1 : bind_page(r) ? bind_rows(r) + 1 : tune_rows(r) + 1;
}
static int done_row(const Run *r) { return rows(r); }
static PortAction act_of(const Run *r, int row) { return r->page == HOTKEY_PAGE ? HOTKEY_ROWS[row] : BUTTON_ROWS[row]; }
static int cancel_row(const Run *r) { return rows(r) + 1; }

/* the group a row is in, of the page's two */
static int group_of(int page, int row) { return row < GROUP_ROWS[page][0] ? 0 : 1; }

/* the line a group's header takes (or its first row, when it has none): the lines before it are the earlier groups' */
static int group_line(int page, int group)
{
    return group == 0 ? 0 : (GROUP_HEADER[page][0] != NULL) + GROUP_ROWS[page][0];
}

/* a group after the first is GROUP_GAP lower than the lines above it */
/* the hotkeys page has fifteen lines and Defaults under them: one closer, and a smaller gap before Defaults, keeps it above the buttons. The buttons page is the keyboard's */
static int pitch_of(int page) { return page == TUNE_PAGE - KEYBOARD_PAGE || page == FORCE_PAGE - KEYBOARD_PAGE ? TUNE_PITCH : page == HOTKEY_PAGE - KEYBOARD_PAGE ? HOTKEY_PITCH : ROW_PITCH; }
static int line_y(int page, int line, int group) { return ROW_TOP + line * pitch_of(page) + (group > 0 ? GROUP_GAP : 0); }

static int row_y(const Run *r, int row)
{
    if (r->page == HUB_PAGE) return HUB_Y[hub_id(r, row)] + hub_shift(r, hub_id(r, row));
    const int page = r->page - KEYBOARD_PAGE, group = group_of(page, row);
    const int first = group == 0 ? 0 : GROUP_ROWS[page][0];
    const int line = group_line(page, group) + (GROUP_HEADER[page][group] != NULL) + (row - first);
    return line_y(page, line, group) + ((r->page == KEYBOARD_PAGE && row == key_rows(r)) || (bind_page(r) && row == bind_rows(r)) || (tune_page(r) && row == tune_rows(r)) ? (r->page == HOTKEY_PAGE ? HOTKEY_DEFAULTS_GAP : DEFAULTS_GAP) : 0);   /* a blank row's worth (the hub's gap above Restore all defaults) before Defaults */
}

static int header_y(int page, int group) { return line_y(page, group_line(page, group), group); }

static void move_to(const Run *r, int row, const ControlsMenuOps *o)
{
    if (row >= done_row(r)) o->pointer_move_to(o->ctx, row == done_row(r) ? DONE_X : CANCEL_X, ITEMS_Y);
    else o->pointer_move_to(o->ctx, 200, row_y(r, row) + ROW_TALL / 2);
}

static void select_row(Run *r, int row, const ControlsMenuOps *o)
{
    if (r->selected == row) return;
    r->selected = row;
    r->redraw = 1;
    o->sound(o->ctx, MOVED);
}

/* the first band the pointer is in becomes the selection; over the page indicator it is none. A row's band comes before Done's and Cancel's: the keyboard page's Defaults row
 * ends below y 405, where Done's band starts, and the pointer over its lower part lit Done (and Enter or the click left the page) */
static void follow(Run *r, const ControlsMenuOps *o)
{
    for (int row = 0; row < rows(r); row++) {
        const int top = row_y(r, row) - 2;
        if (o->pointer_in_rect(o->ctx, 0, WIDE, top, top + (r->page == HUB_PAGE ? HUB_PITCH : pitch_of(r->page - KEYBOARD_PAGE)))) {
            select_row(r, row, o);
            return;
        }
    }
    if (o->pointer_in_rect(o->ctx, 0x145, WIDE, 0x195, 0x1e0)) {
        select_row(r, cancel_row(r), o);
        return;
    }
    if (o->pointer_in_rect(o->ctx, 0, 0x140, 0x195, 0x1e0)) select_row(r, done_row(r), o);
}

/* the words go through the draw that puts the clean background back under them (own_plus_text), since the page is
 * drawn over it; with no smooth op the plain one */
static void words(const ControlsMenuOps *o, int32_t style, const char *text, int32_t x, int32_t y)
{
    if (o->plus_text_smooth != NULL) o->plus_text_smooth(o->ctx, style, text, x, y);
    else o->plus_text(o->ctx, style, text, x, y);
}

static void text_right(const ControlsMenuOps *o, int lit, const char *text, int right, int y)
{
    words(o, lit ? STYLE_YELLOW : STYLE_CREAM, text, right - o->plus_text_width(o->ctx, text), y);
}

/* a group's header: as the other configuration screens draw theirs, red (plus_header), or a red row without the op */
static void header(const ControlsMenuOps *o, const char *text, int page, int group)
{
    const int y = header_y(page, group);
    if (o->plus_header != NULL) o->plus_header(o->ctx, text, LABEL_X, y, VALUE_RIGHT - LABEL_X);
    else words(o, STYLE_RED, text, LABEL_X, y);
}

/* a key's words on the keyboard page: "NOT SET" (drawn red) for none, else the platform's name for the key */
static void key_text(const Run *r, const ControlsMenuState *st, const ControlsMenuOps *o, PortKey key, char *out,
                     size_t size)
{
    const int code = port_controls_key(st->plus->port, r->key_defaults, key);
    snprintf(out, size, "%s", "NOT SET");
    if (code != 0 && o->plus_key_name != NULL) o->plus_key_name(o->ctx, code, out, size);
}

/* a row's small note right of its label; none without the op or a note (a capture's prompt takes the room) */
static void row_note(const ControlsMenuOps *o, const char *label, const char *note, int y)
{
    if (note != NULL && o->plus_note != NULL) o->plus_note(o->ctx, note, LABEL_X + o->plus_text_width(o->ctx, label) + NOTE_GAP, y + NOTE_DROP);
}

/* the hub's summaries: a page's part of the controls is Default or Changed */
/* a hotkeys page action; any other is the buttons page's (Analog steering, with no row, too) */
static int is_hotkey(int act)
{
    for (int i = 0; i < HOTKEY_BINDS; i++)
        if ((int)HOTKEY_ROWS[i] == act) return 1;
    return 0;
}

static int binds_changed(const PortControls *c, int hotkeys)
{
    const PortControls d = port_controls_defaults();
    for (int a = 0; a < ACT_COUNT; a++)
        if (is_hotkey(a) == hotkeys && memcmp(c->bind[a], d.bind[a], sizeof c->bind[a]) != 0) return 1;
    return 0;
}

static int buttons_changed(const PortControls *c) { return binds_changed(c, 0); }
static int hotkeys_changed(const PortControls *c) { return binds_changed(c, 1); }

static int tuning_changed(const PortControls *c)
{
    const PortControls d = port_controls_defaults();
    return c->deadzone != d.deadzone || c->sensitivity != d.sensitivity || tune_value(c, TUNE_ENDSTOP) != d.endstop || tune_value(c, TUNE_PRESET) != d.preset
           || tune_value(c, TUNE_LINEARITY) != d.linearity || c->speedsteer != d.speedsteer;
}

static int pedals_changed(const PortControls *c)
{
    return tune_value(c, TUNE_GAS_DEADZONE) != 0 || tune_value(c, TUNE_GAS_ENDSTOP) != 100 || tune_value(c, TUNE_BRAKE_DEADZONE) != 0 || tune_value(c, TUNE_BRAKE_ENDSTOP) != 100
           || c->pedal[PEDAL_GAS].linearity > 100 || c->pedal[PEDAL_BRAKE].linearity > 100 || c->pedal[PEDAL_GAS].invert || c->pedal[PEDAL_BRAKE].invert;
}

static int force_changed(const PortControls *c)
{
    const PortControls d = port_controls_defaults();
    return c->ffb_strength != d.ffb_strength || c->rumble_strength != d.rumble_strength || pedals_changed(c);
}

static int hub_changed(const PortControls *c, int row)
{
    return row == HUB_KEYBOARD ? c->keys_custom != 0 : row == HUB_BUTTONS ? buttons_changed(c) : row == HUB_HOTKEYS ? hotkeys_changed(c) : row == HUB_FORCE ? force_changed(c) : tuning_changed(c);
}

/* the Test line: the last button or axis moved, named as the Game controller page names it; "No controller" in red with none; nothing until one moves */
static void poll_test(Run *r, const ControlsMenuOps *o)
{
    RawPad now;
    const int have = o->pad_raw(o->ctx, &now) != 0;
    if (have != r->test_have) {
        r->test_have = have;
        r->redraw = 1;
        if (have) r->test_rest = now, r->gamepad = now.gamepad;
    }
    r->pad_down = 0;
    const int kind = have ? calibrate_kind(&now, o) : CAL_NONE;
    if (kind != r->cal_kind) r->cal_kind = kind, r->redraw = 1;
    if (!have) return;
    for (int i = 0; i < now.buttons && i < (int)(sizeof now.button / sizeof now.button[0]); i++)
        if (now.button[i]) r->pad_down = 1;
    const ControlSource got = control_map_detect(&r->test_rest, &now, 0);
    if (got.kind != SRC_NONE && memcmp(&got, &r->test_last, sizeof got) != 0) r->test_last = got, r->redraw = 1;
}

/* the tuning page's bars: the pad read through the bindings now (the edits above them take effect at once), a redraw when a bar moved */
static void poll_bars(Run *r, const ControlsMenuOps *o, const ControlsMenuState *st)
{
    RawPad now;
    const int have = o->pad_raw(o->ctx, &now) != 0;
    if (have != r->test_have) r->test_have = have, r->redraw = 1;
    for (int b = 0; b < BAR_COUNT; b++) {
        const int v = have ? controls_plus_bar(st->plus->port, &now, b) : 0;
        if (v != r->bar[b]) r->bar[b] = v, r->redraw = 1;
    }
}

/* a small triangle to the right of a row that opens a page; ">" when the screen has no art for it */
static void row_arrow(const ControlsMenuOps *o, int lit, int y)
{
    int32_t w = 0, h = 0;
    if (o->plus_arrow != NULL && o->plus_arrow_size != NULL && o->plus_arrow_size(o->ctx, 1, &w, &h)) o->plus_arrow(o->ctx, 1, lit, VALUE_RIGHT + HUB_ARROW_GAP, y + LETTERS_MIDDLE - h / 2);   /* level with the row's letters, not with its box */
    else words(o, lit ? STYLE_YELLOW : STYLE_CREAM, ">", VALUE_RIGHT + HUB_ARROW_GAP, y);
}

enum { DEVICES_MAX = 8 };

static int device_list(const ControlsMenuOps *o, ControlsDevice out[DEVICES_MAX])
{
    const int n = o->plus_devices != NULL ? (int)o->plus_devices(o->ctx, out, DEVICES_MAX) : 0;
    return n < 0 ? 0 : n > DEVICES_MAX ? DEVICES_MAX : n;
}

/* the Device row's words: "Auto: <the device in use>" or "Auto: none connected" (red), the device chosen, or "<name> (not connected)" (red) for a chosen one that is not plugged in */
static int device_text(const ControlsMenuState *st, const ControlsMenuOps *o, char *out, size_t size)
{
    ControlsDevice list[DEVICES_MAX];
    const int n = device_list(o, list);
    const PortControls *c = st->plus->port;
    if (c->pad_guid[0] == '\0') {
        for (int i = 0; i < n; i++)
            if (list[i].in_use || n == 1) {
                snprintf(out, size, "Auto: %s", list[i].name);
                return 1;
            }
        snprintf(out, size, "%s", n > 0 ? "Auto" : "Auto: none connected");
        return n > 0;
    }
    for (int i = 0; i < n; i++)
        if (strcmp(list[i].guid, c->pad_guid) == 0) {
            snprintf(out, size, "%s", list[i].name);
            return 1;
        }
    snprintf(out, size, "%s (not connected)", c->pad_name[0] != '\0' ? c->pad_name : "Controller");
    return 0;
}

/* Left, Right or Enter on Device: the next of Auto and the devices that are there (round), at once */
static void step_device(Run *r, int direction, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    ControlsDevice list[DEVICES_MAX];
    const int n = device_list(o, list);
    if (n == 0) return;   /* nothing to choose from */
    PortControls *c = st->plus->port;
    int at = 0;   /* Auto; a chosen device that is not there counts as Auto too */
    for (int i = 0; i < n; i++)
        if (c->pad_guid[0] != '\0' && strcmp(list[i].guid, c->pad_guid) == 0) at = i + 1;
    const int next = (at + direction + n + 1) % (n + 1);
    if (next == 0) c->pad_guid[0] = c->pad_name[0] = '\0';
    else snprintf(c->pad_guid, sizeof c->pad_guid, "%s", list[next - 1].guid), snprintf(c->pad_name, sizeof c->pad_name, "%s", list[next - 1].name);
    if (o->plus_choose != NULL) o->plus_choose(o->ctx, c->pad_guid);
    o->sound(o->ctx, CHOSEN);
    r->redraw = 1;
}

/* the room a hub row's triangle takes at the right edge */
static int hub_arrow_room(const ControlsMenuOps *o)
{
    int32_t w = 0, h = 0;
    return o->plus_arrow != NULL && o->plus_arrow_size != NULL && o->plus_arrow_size(o->ctx, 1, &w, &h) ? w + HUB_ARROW_GAP + 4 : 16;
}

static void draw_hub(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    static const char *const LABEL[HUB_ROWS] = { "Device", "Test", "Calibrate", "Keyboard keys", "Keyboard hotkeys", "Controller buttons", "Controller tuning", "Controller hotkeys", "Force feedback", "Restore all defaults" };
    char value[64];
    if (o->plus_header != NULL) {
        o->plus_header(o->ctx, "Controller", LABEL_X, HUB_HEADER_CONTROLLER_Y, VALUE_RIGHT - LABEL_X);
        o->plus_header(o->ctx, "Set up", LABEL_X, HUB_HEADER_SETUP_Y + hub_shift(r, HUB_ROWS), VALUE_RIGHT - LABEL_X);
    } else {
        words(o, STYLE_RED, "Controller", LABEL_X, HUB_HEADER_CONTROLLER_Y);
        words(o, STYLE_RED, "Set up", LABEL_X, HUB_HEADER_SETUP_Y + hub_shift(r, HUB_ROWS));
    }
    for (int shown = 0; shown < rows(r); shown++) {
        const int row = hub_id(r, shown), lit = r->selected == shown, y = row_y(r, shown);
        const int dim = row == HUB_CALIBRATE && r->cal_kind == CAL_NONE;   /* nothing to measure or to show */
        words(o, dim ? STYLE_DIM : lit ? STYLE_YELLOW : STYLE_CREAM, LABEL[row], LABEL_X, y);
        if (row == HUB_DEVICE) {
            const int good = device_text(st, o, value, sizeof value);
            if (!good) words(o, STYLE_RED, value, VALUE_RIGHT - o->plus_text_width(o->ctx, value), y);   /* none connected, or the chosen one not there */
            else text_right(o, lit, value, VALUE_RIGHT, y);
        } else if (row == HUB_TEST) {
            if (!r->test_have) {
                static const char NONE[] = "No controller";
                words(o, STYLE_RED, NONE, VALUE_RIGHT - o->plus_text_width(o->ctx, NONE), y);
            } else if (r->test_last.kind != SRC_NONE) {
                control_map_source_name(&r->test_last, r->gamepad, value, sizeof value);
                text_right(o, lit, value, VALUE_RIGHT, y);
            }
        } else if (row == HUB_CALIBRATE) {
            if (!dim) row_arrow(o, lit, y);
        } else if (row == HUB_HELP) {
            text_right(o, lit, "Default", VALUE_RIGHT - hub_arrow_room(o) + 12, y);   /* always Default: the race's keys are fixed */
            row_arrow(o, lit, y);   /* it opens the help page */
        } else if (row != HUB_RESTORE) {
            const char *const summary = hub_changed(st->plus->port, row) ? "Changed" : "Default";
            text_right(o, lit, summary, VALUE_RIGHT - hub_arrow_room(o) + 12, y);
            row_arrow(o, lit, y);
        }
    }
}

static void draw_row(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o, int row)
{
    char value[64];
    const int lit = r->selected == row, y = row_y(r, row);
    if (r->page == KEYBOARD_PAGE) {
        if (row == key_rows(r)) {
            words(o, lit ? STYLE_YELLOW : STYLE_CREAM, "Defaults", LABEL_X, y);
            return;
        }
        const char *const label = port_controls_key_name((PortKey)row);
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, label, LABEL_X, y);
        if (r->capturing != row) row_note(o, label, row == PKEY_NITRO ? NITRO_NOTE : row == PKEY_LOOK_BACK ? LOOK_BACK_NOTE : NULL, y);
        if (r->capturing == row) snprintf(value, sizeof value, "%s", r->notice != NULL ? r->notice : "Press a key...");
        else key_text(r, st, o, (PortKey)row, value, sizeof value);
        if (r->capturing != row && port_controls_key(st->plus->port, r->key_defaults, (PortKey)row) == 0)
            words(o, STYLE_RED, value, VALUE_RIGHT - o->plus_text_width(o->ctx, value), y);   /* a control with no key */
        else text_right(o, lit, value, VALUE_RIGHT, y);
    } else if (bind_page(r) && row == bind_rows(r)) {
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, "Defaults", LABEL_X, y);
    } else if (bind_page(r)) {
        const PortAction act = act_of(r, row);
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, control_map_action_name(act), LABEL_X, y);
        if (r->capturing != (int)act)
            row_note(o, control_map_action_name(act), act == ACT_NITRO ? NITRO_NOTE : act == ACT_LOOK_BACK ? LOOK_BACK_NOTE : (act == ACT_MIRROR || act == ACT_RADAR || act == ACT_STATS) && !r->restomod ? RESTOMOD_NOTE : NULL, y);
        if (r->capturing == (int)act) {
            /* the long prompt runs into a long label (Analog steering) from the right: the shorter one then */
            const char *const prompt = o->plus_text_width(o->ctx, control_map_action_name(act)) + o->plus_text_width(o->ctx, PROMPT_LONG) +
                                               PROMPT_GAP > VALUE_RIGHT - LABEL_X ? PROMPT_SHORT : PROMPT_LONG;
            snprintf(value, sizeof value, "%s", r->have_pad ? prompt : "No controller found");
        } else
            control_map_binding_text(st->plus->port, act, r->gamepad, value, sizeof value);
        text_right(o, lit, value, VALUE_RIGHT, y);
    } else if (row < tune_rows(r)) {
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, TUNE_LABEL[tune_id(r, row)], LABEL_X, y);
        controls_plus_tune_text(st->plus->port, tune_id(r, row), value);
        text_right(o, lit, value, VALUE_RIGHT, y);
    } else {
        words(o, lit ? STYLE_YELLOW : STYLE_CREAM, "Defaults", LABEL_X, y);
    }
}

/* the bars under the tuning rows, while a pad is there: a darkened track and, over it, the part the game reads as pressed */
static void draw_bars(const Run *r, const ControlsMenuOps *o)
{
    if (!r->bgnd->ready || !r->test_have || o->plus_panel == NULL) return;
    const int32_t mid = (BAR_X0 + BAR_X1) / 2, half = (BAR_X1 - BAR_X0) / 2 - BAR_INSET;
    for (int b = 0; b < BAR_COUNT; b++) {
        const int32_t y = BAR_TOP + b * BAR_PITCH;
        words(o, STYLE_CREAM, BAR_LABEL[b], LABEL_X, y - 1);
        o->plus_panel(o->ctx, r->bgnd->palette, BAR_X0, y, BAR_X1, y + BAR_H, PANEL_TRACK);
        const int v = r->bar[b];
        const int32_t left = BAR_X0 + BAR_INSET, wide = BAR_X1 - BAR_X0 - 2 * BAR_INSET;
        const int32_t from = b == BAR_STEER ? (v < 0 ? mid + v * half / 100 : mid) : left;
        const int32_t to = b == BAR_STEER ? (v < 0 ? mid : mid + v * half / 100) : left + v * wide / 100;
        if (to > from) o->plus_panel(o->ctx, r->bgnd->palette, from, y + BAR_INSET, to, y + BAR_H - BAR_INSET, PANEL_FILL);
        if (b == BAR_STEER) o->plus_panel(o->ctx, r->bgnd->palette, mid - 1, y + BAR_INSET, mid + 1, y + BAR_H - BAR_INSET, PANEL_MARK);
    }
}

static void draw(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    const int clean = r->bgnd->ready;
    o->select(o->ctx, *st->screen);
    if (clean) o->plus_bgnd_shape(o->ctx, r->bgnd->pixels, r->bgnd->palette);
    else o->blit_own(o->ctx, o->shape(o->ctx, r->bank, "bgnd"));
    const int page = r->page - KEYBOARD_PAGE;
    int full = 0;   /* a picture over the whole screen, with its own title */
    if (r->page == HUB_PAGE) {
        draw_hub(r, st, o);
    } else if (r->page == CALIBRATE_PAGE) {
        full = calibrate_draw(&r->cal, o, r->bgnd->palette);
    } else if (r->page == HELP_PAGE) {
        static const char HEADER_TEXT[] = "In-race hotkeys";
        if (o->plus_header != NULL) o->plus_header(o->ctx, HEADER_TEXT, LABEL_X, HOTKEY_HEADER_Y, VALUE_RIGHT - LABEL_X);
        else words(o, STYLE_RED, HEADER_TEXT, LABEL_X, HOTKEY_HEADER_Y);
        int line = 0;
        for (int i = 0; i < HOTKEY_COUNT; i++) {
            if (HOTKEYS[i].restomod && !r->restomod) continue;   /* the other modes: the key does nothing */
            const int y = HOTKEY_FIRST_Y + line++ * ROW_PITCH;
            words(o, STYLE_CREAM, HOTKEYS[i].other != NULL && !r->restomod ? HOTKEYS[i].other : HOTKEYS[i].what, LABEL_X, y);
            words(o, STYLE_DIM, HOTKEYS[i].key, VALUE_RIGHT - o->plus_text_width(o->ctx, HOTKEYS[i].key), y);   /* the value column's right edge, as the other pages; dimmed: nothing here can be changed */
        }
    } else {
        for (int group = 0; group < 2; group++)
            if (GROUP_HEADER[page][group] != NULL) header(o, GROUP_HEADER[page][group], page, group);
        for (int row = 0; row < rows(r); row++) draw_row(r, st, o, row);
        if (r->page == TUNE_PAGE) draw_bars(r, o);
    }
    if (!full) {
        if (o->plus_title != NULL) o->plus_title(o->ctx, TITLE, TITLE_X, TITLE_Y);
        else words(o, STYLE_CREAM, TITLE, TITLE_X, TITLE_Y);
    }
    if (!full && r->page != HUB_PAGE && r->page != HELP_PAGE) {
        const char *const device = r->page == CALIBRATE_PAGE ? SUBTITLE[ACTION_PAGE - KEYBOARD_PAGE] : SUBTITLE[r->page - KEYBOARD_PAGE];
        const int device_x = SUBTITLE_RIGHT - o->plus_text_width(o->ctx, device);
        if (o->plus_subtitle != NULL) o->plus_subtitle(o->ctx, device, device_x, SUBTITLE_Y);
        else words(o, STYLE_YELLOW, device, device_x, SUBTITLE_Y);
    }
    /* DONE and CANCEL are the background's own words; their lit and dark art is Options' (OPTIONS.QFS's capitalised
     * names: shape_bank_find compares with memcmp) */
    if (r->options != 0) {
        const uint8_t *const done = o->shape(o->ctx, r->options, r->selected == done_row(r) ? "Donl" : "Dond");
        const uint8_t *const cancel = o->shape(o->ctx, r->options, r->selected == cancel_row(r) ? "Canl" : "Cand");
        if (done != NULL) o->blit_own(o->ctx, done);
        if (cancel != NULL) o->blit_own(o->ctx, cancel);
    }
    o->select_default(o->ctx);
    o->blit_own(o->ctx, (const uint8_t *)(intptr_t)o->picture_shape(o->ctx, *st->screen));
    /* the clean background's palette goes on the display once: fade the page the caller had out, put this one up on the
     * black display, and fade it in. A change of page (the hub, a page, the hub) goes through black the same way, as the other menus' screens do; a change inside a page only flips. */
    if (clean && (!r->palette_on || r->fade)) {
        o->fade_out(o->ctx, 0, 0x100);
        o->flip(o->ctx);
        o->fade_in(o->ctx, 0, 0x100, r->bgnd->palette);
        if (!r->palette_on) o->text_styles(o->ctx);
        r->palette_on = 1;
        r->fade = 0;
    } else {
        o->flip(o->ctx);
    }
    o->pointer_show(o->ctx);
    o->deadline_set(o->ctx, WAIT);
    r->redraw = 0;
}

static void drain(const ControlsMenuOps *o)
{
    while (o->key(o->ctx) != 0) o->music(o->ctx);
}

/* an action's row asked for a source: Escape or CAPTURE_WAIT ticks of nothing leave it as it was. `add`: as a second
 * source (the row keeps its first); else it replaces both. */
static void capture(Run *r, int act, int add, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    RawPad rest, now;
    ControlsDevice list[DEVICES_MAX];
    const int devices = o->plus_device_raw != NULL ? device_list(o, list) : 0;
    const int several = devices >= 2;   /* with two or more, every one is watched and the one that moves is the one chosen */
    RawPad rests[DEVICES_MAX];
    int have_dev[DEVICES_MAX] = { 0 }, winner = -1;
    int have;
    if (several) {
        have = 0;
        for (int i = 0; i < devices; i++) have_dev[i] = o->plus_device_raw(o->ctx, i, &rests[i]) != 0, have |= have_dev[i];
    } else have = o->pad_raw(o->ctx, &rest) != 0;
    r->have_pad = have;
    ControlSource got = { SRC_NONE, 0, 0, 0 };
    r->capturing = act;
    draw(r, st, o);
    o->deadline_set(o->ctx, CAPTURE_WAIT);
    while (got.kind == SRC_NONE && !o->deadline_passed(o->ctx)) {
        o->music(o->ctx);
        if ((uint16_t)o->key(o->ctx) == ESCAPE) break;
        if (several) {
            for (int i = 0; i < devices && got.kind == SRC_NONE; i++)
                if (have_dev[i] && o->plus_device_raw(o->ctx, i, &now)) {
                    got = control_map_detect(&rests[i], &now, 0);
                    if (got.kind != SRC_NONE) winner = i;
                }
        } else if (have && o->pad_raw(o->ctx, &now)) got = control_map_detect(&rest, &now, 0);
    }
    drain(o);
    r->capturing = -1;
    if (got.kind != SRC_NONE) {
        PortControls *c = st->plus->port;
        int same_as_used = 0;   /* a twin entry of the device in use (a driver's second one) is not another device */
        for (int i = 0; winner >= 0 && i < devices; i++)
            if (list[i].in_use && strcmp(list[i].guid, list[winner].guid) == 0) same_as_used = 1;
        if (winner >= 0 && !same_as_used && strcmp(list[winner].guid, c->pad_guid) != 0) {   /* another device moved: it is the one the game plays with from now */
            snprintf(c->pad_guid, sizeof c->pad_guid, "%s", list[winner].guid), snprintf(c->pad_name, sizeof c->pad_name, "%s", list[winner].name);
            if (o->plus_choose != NULL) o->plus_choose(o->ctx, c->pad_guid);
        }
        PortControls base = *c;
        int slot = 0;
        ControlSource gave_up = { SRC_NONE, 0, 0, 0 };   /* what the row had: the action that had `got` is given it */
        if (add && c->bind[act][0].kind != SRC_NONE) slot = 1;
        else base.bind[act][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
        if (slot == 0) gave_up = c->bind[act][0], base.bind[act][0] = (ControlSource){ SRC_NONE, 0, 0, 0 };
        *c = control_map_swap(&base, (PortAction)act, slot, got, gave_up);
        *c = control_map_mirror_half(c, (PortAction)act, got);   /* a stick pushed one way binds the other half to the other side */
        c->custom = 1;
        o->sound(o->ctx, CHOSEN);
    }
    r->redraw = 1;
}

/* a key row asked for a key: any key that is not the game's own (port_controls_key_reserved: refused, the row says so)
 * pressed after the capture began, Escape or CAPTURE_WAIT ticks of nothing leave the row as it was. A key another row
 * had is taken from it. */
static void capture_key(Run *r, PortKey key, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    enum { FIRST_KEY = 1, LAST_KEY = 0x58 };
    uint8_t rest[LAST_KEY + 1] = { 0 };
    for (int code = FIRST_KEY; code <= LAST_KEY; code++) rest[code] = o->plus_key_down(o->ctx, code) != 0;
    int got = 0;
    r->capturing = (int)key;
    r->notice = NULL;
    draw(r, st, o);
    o->deadline_set(o->ctx, CAPTURE_WAIT);
    while (got == 0 && !o->deadline_passed(o->ctx)) {
        o->music(o->ctx);
        if ((uint16_t)o->key(o->ctx) == ESCAPE) break;
        for (int code = FIRST_KEY; code <= LAST_KEY && got == 0; code++) {
            const int down = o->plus_key_down(o->ctx, code) != 0;
            if (down && !rest[code] && !port_controls_key_reserved(code)) got = code;
            else if (down && !rest[code] && r->notice == NULL) r->notice = "Key not available", draw(r, st, o);
            rest[code] = down;
        }
    }
    drain(o);
    r->capturing = -1;
    r->notice = NULL;
    if (got != 0) {
        port_controls_set_key(st->plus->port, r->key_defaults, key, got);
        o->sound(o->ctx, CHOSEN);
    }
    r->redraw = 1;
}

static void clear_action(Run *r, int act, const ControlsMenuState *st)
{
    PortControls *c = st->plus->port;
    c->bind[act][0] = c->bind[act][1] = (ControlSource){ SRC_NONE, 0, 0, 0 };
    c->custom = 1;
    r->redraw = 1;
}

static void mark_page(int page)
{
    static const char *const NAME[CALIBRATE_PAGE + 1] = { "controls_hub", "controls_keyboard", "controls_actions", "controls_tune", "controls_hotkeys", "controls_force", "controls_help", "controls_calibrate" };
    port_log("mark:screen=%s\n", NAME[page]);   /* port: the headless walk (tools/menu_walk.sh) waits for it */
}

/* level 2: one of the three pages, from the hub's row; the controls as they are now are what its Cancel puts back */
static void enter_page(Run *r, int page, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    r->entry = *st->plus->port;
    r->page = page;
    mark_page(page);
    r->selected = 0;
    r->redraw = 1;
    r->fade = 1;
    if (page == CALIBRATE_PAGE) calibrate_start(&r->cal), r->cal.lever = r->cal_kind == CAL_LEVER;
    move_to(r, 0, o);
}

/* back to the hub, on the row that opened the page; `keep` 0 puts the page's changes back (its Cancel) */
static void leave_page(Run *r, int keep, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    int row = HUB_KEYBOARD;   /* a HUB_ id until the search is over */
    for (int i = 0; i < HUB_ROWS; i++)
        if (HUB_ROW_PAGE[i] == r->page) row = i;
    row = hub_row(r, row);
    if (!keep) {
        const int moved = strcmp(st->plus->port->pad_guid, r->entry.pad_guid) != 0;   /* a capture another device won chose it */
        *st->plus->port = r->entry;
        if (moved && o->plus_choose != NULL) o->plus_choose(o->ctx, r->entry.pad_guid);
    }
    r->page = HUB_PAGE;
    mark_page(HUB_PAGE);
    r->selected = row;
    r->redraw = 1;
    r->fade = 1;
    move_to(r, row, o);
}

/* Done keeps and Cancel undoes, and either goes up a level: on a page to the hub, at the hub out of the screen (the caller puts everything back on Cancel) */
static void done(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    if (r->page == CALIBRATE_PAGE) calibrate_store(&r->cal, st, o);
    if (r->page == HUB_PAGE) r->result = CONTROLS_PAGE_DONE;
    else leave_page(r, 1, st, o);
}

static void cancel(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    if (r->page == HUB_PAGE) {
        r->result = CONTROLS_PAGE_CANCEL;
        if (o->plus_choose != NULL && strcmp(st->plus->port->pad_guid, r->start_guid) != 0) o->plus_choose(o->ctx, r->start_guid);   /* the caller puts the setting back; the game plays with it again at once */
    }
    else leave_page(r, 0, st, o);
}

/* Restore all defaults: the keyboard, the bindings and the tuning (the device choice is not a default and stays) */
static void restore_all(Run *r, const ControlsMenuState *st)
{
    PortControls defaults = port_controls_defaults();   /* custom 0: as without a controls.cfg */
    memcpy(defaults.pad_guid, st->plus->port->pad_guid, sizeof defaults.pad_guid);   /* the device chosen is not a default */
    memcpy(defaults.pad_name, st->plus->port->pad_name, sizeof defaults.pad_name);
    *st->plus->port = defaults;
    port_controls_reset_keys(st->plus->port);     /* config.dat's keys again */
    r->redraw = 1;
}

/* Space, Enter or the left button */
static void choose(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    o->pointer_click(o->ctx);
    if (r->armed) {
        o->sound(o->ctx, CHOSEN);
        if (r->selected == done_row(r)) done(r, st, o);
        else if (r->selected == cancel_row(r)) cancel(r, st, o);
        else if (r->page == HUB_PAGE) {
            const int id = hub_id(r, r->selected);
            if (id == HUB_TEST || (id == HUB_CALIBRATE && r->cal_kind == CAL_NONE)) {}   /* only a line to read, or nothing to measure */
            else if (id == HUB_RESTORE) restore_all(r, st);
            else if (id == HUB_DEVICE) step_device(r, 1, st, o);
            else enter_page(r, HUB_ROW_PAGE[id], st, o);
        } else if (r->page == KEYBOARD_PAGE && r->selected == key_rows(r)) {
            port_controls_reset_keys(st->plus->port);   /* config.dat's keys again */
            r->redraw = 1;
        } else if (r->page == KEYBOARD_PAGE) capture_key(r, (PortKey)r->selected, st, o);
        else if (bind_page(r) && r->selected == bind_rows(r)) {
            PortControls *const c = st->plus->port;   /* this page's bindings only: the tuning, the keyboard, the device and the other bindings' page are others' */
            const PortControls d = port_controls_defaults();   /* this page's actions only */
            for (int a = 0; a < ACT_COUNT; a++)
                if (is_hotkey(a) == (r->page == HOTKEY_PAGE)) memcpy(c->bind[a], d.bind[a], sizeof c->bind[a]);
            if (!tuning_changed(c) && !buttons_changed(c) && !hotkeys_changed(c) && !force_changed(c)) c->custom = 0;   /* nothing of the player's left: as without a controls.cfg */
            r->redraw = 1;
        } else if (bind_page(r)) capture(r, (int)act_of(r, r->selected), 0, st, o);
        else if (r->page == FORCE_PAGE && r->selected == tune_rows(r)) {   /* this page's own values only */
            PortControls *const c = st->plus->port;
            const PortControls d = port_controls_defaults();
            c->ffb_strength = d.ffb_strength, c->rumble_strength = d.rumble_strength;
            memcpy(c->pedal, d.pedal, sizeof c->pedal);
            if (!tuning_changed(c) && !buttons_changed(c) && !hotkeys_changed(c)) c->custom = 0;
            r->redraw = 1;
        } else if (r->selected == tune_rows(r)) {
            PortControls defaults = port_controls_defaults();   /* custom 0: as without a controls.cfg */
            defaults.ffb_strength = st->plus->port->ffb_strength, defaults.rumble_strength = st->plus->port->rumble_strength;   /* the Force feedback page's are its own */
            memcpy(defaults.pedal, st->plus->port->pedal, sizeof defaults.pedal);
            defaults.cal_set = st->plus->port->cal_set;   /* and the calibration: a fact of the device, not a tuning */
            memcpy(defaults.cal_steer, st->plus->port->cal_steer, sizeof defaults.cal_steer);
            memcpy(defaults.cal_gas, st->plus->port->cal_gas, sizeof defaults.cal_gas);
            memcpy(defaults.cal_brake, st->plus->port->cal_brake, sizeof defaults.cal_brake);
            memcpy(defaults.cal_guid, st->plus->port->cal_guid, sizeof defaults.cal_guid);
            memcpy(defaults.key, st->plus->port->key, sizeof defaults.key);   /* the keyboard's are its own page's */
            defaults.keys_custom = st->plus->port->keys_custom;
            memcpy(defaults.pad_guid, st->plus->port->pad_guid, sizeof defaults.pad_guid);   /* and the device choice */
            memcpy(defaults.pad_name, st->plus->port->pad_name, sizeof defaults.pad_name);
            *st->plus->port = defaults;
            r->redraw = 1;
        } else {   /* a tuning row: one step up, from the top back to the bottom */
            if (!controls_plus_tune(st->plus->port, tune_id(r, r->selected), 1)) {
                *tune_field(st->plus->port, tune_id(r, r->selected)) = TUNE_MIN[tune_id(r, r->selected)];
                st->plus->port->custom = 1;
            }
            r->redraw = 1;
        }
    }
    o->ticks(o->ctx);
    r->released = r->armed = 0;
    r->rest = 0;
}

/* a key other than the choosing ones */
static void step(Run *r, uint16_t k, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    const int on_item = r->selected >= done_row(r);
    if (k == ESCAPE) {
        o->sound(o->ctx, CHOSEN);
        cancel(r, st, o);
    } else if (r->page == CALIBRATE_PAGE) {   /* the wheel's turns and pedals arrive as arrows: they move nothing here (the mouse reaches Cancel) */
        return;
    } else if (r->page == HELP_PAGE && (k == UP || k == DOWN)) {   /* the help page: Done and Cancel are its only rows */
        o->pointer_off(o->ctx);
        select_row(r, r->selected == done_row(r) ? cancel_row(r) : done_row(r), o);
        move_to(r, r->selected, o);
    } else if (k == UP || k == DOWN) {
        o->pointer_off(o->ctx);
        const int count = cancel_row(r);   /* the rows and Done; Cancel is reached from Done with Left / Right */
        const int from = r->selected == cancel_row(r) ? done_row(r) : r->selected;
        select_row(r, k == DOWN ? (from + 1) % count : (from + count - 1) % count, o);
        move_to(r, r->selected, o);
    } else if (on_item && (k == LEFT || k == RIGHT)) {
        o->pointer_off(o->ctx);
        select_row(r, r->selected == done_row(r) ? cancel_row(r) : done_row(r), o);
        move_to(r, r->selected, o);
    } else if (r->page == HUB_PAGE && hub_id(r, r->selected) == HUB_DEVICE && (k == LEFT || k == RIGHT)) {
        step_device(r, k == RIGHT ? 1 : -1, st, o);
    } else if (tune_page(r) && r->selected < tune_rows(r) && (k == LEFT || k == RIGHT)) {
        controls_plus_tune(st->plus->port, tune_id(r, r->selected), k == RIGHT ? 1 : -1);
        o->sound(o->ctx, CHOSEN);
        r->redraw = 1;
    } else if (r->page == KEYBOARD_PAGE && r->selected < key_rows(r) && k == DELETE) {
        port_controls_set_key(st->plus->port, r->key_defaults, (PortKey)r->selected, 0);   /* none */
        r->redraw = 1;
    } else if (bind_page(r) && r->selected < bind_rows(r) && (k == DELETE || k == INSERT)) {
        if (k == DELETE) clear_action(r, (int)act_of(r, r->selected), st);
        else capture(r, (int)act_of(r, r->selected), 1, st, o);
    }
    o->ticks(o->ctx);
    r->armed = 0;
    r->rest = 0;
}

ControlsPageResult controls_plus_run(const ControlsMenuState *st, const ControlsMenuOps *o, int32_t bank)
{
    static Bgnd bgnd;   /* 300 KB: not on the stack */
    RawPad pad;
    bgnd.ready = o->plus_bgnd != NULL && o->plus_bgnd_shape != NULL &&
                 o->plus_bgnd(o->ctx, bgnd.pixels, bgnd.palette) != 0;
    const int32_t options = o->load_art(o->ctx, "option/options.qfs");
    /* not armed: the key that turned the page may still be down */
    Run r = { .page = HUB_PAGE, .redraw = 1, .released = *st->buttons == 0, .capturing = -1, .gamepad = 1,
              .result = -1, .bank = bank, .options = options, .bgnd = &bgnd,
              .three = st->plus->port_three_pages != 0, .hide_look_back = st->plus->hide_look_back != 0, .restomod = st->plus->restomod != 0, .calibrate_row = st->plus->calibrate_row != 0 };
    snprintf(r.start_guid, sizeof r.start_guid, "%s", st->plus->port->pad_guid);
    mark_page(HUB_PAGE);
    if (o->pad_raw(o->ctx, &pad)) r.gamepad = pad.gamepad, r.test_have = 1, r.test_rest = pad, r.cal_kind = calibrate_kind(&pad, o);
    if (st->controls != NULL && st->german != NULL) port_controls_key_defaults(st->controls, *st->german, r.key_defaults);
    move_to(&r, r.selected, o);
    do {
        follow(&r, o);
        if (r.redraw) draw(&r, st, o);
        if (!r.armed) {
            r.rest += o->ticks(o->ctx);
            if ((int16_t)r.rest > REST) r.armed = 1;
        }
        if (*st->pointer_active) *st->buttons = (int16_t)o->pointer_buttons(o->ctx);
        if (*st->buttons == 0) r.released = 1;
        o->pointer_activate_if_moved(o->ctx);
        uint16_t k = (uint16_t)o->key(o->ctx);
        if (r.page == CALIBRATE_PAGE) {
            if (calibrate_poll(&r.cal, o)) r.redraw = 1;
            if (r.cal.pressed && (k == SPACE || k == ENTER || k == ESCAPE)) k = 0;   /* the wheel's own button, which also reads as a key */
            if (r.cal.finished) {
                o->sound(o->ctx, CHOSEN);
                done(&r, st, o);
                r.armed = 0, r.rest = 0;
                k = 0;
            }
        } else if (r.page == HUB_PAGE) poll_test(&r, o);
        else if (r.page == TUNE_PAGE) poll_bars(&r, o, st);
        /* on Test the controller's accept and cancel (they arrive as Enter, Space and Escape, with a pad button held) only show on its line */
        if (r.page == HUB_PAGE && r.selected == HUB_TEST && r.pad_down && (k == SPACE || k == ENTER || k == ESCAPE)) {
            r.armed = 1;
        } else if (k == SPACE || k == ENTER || (*st->buttons == LEFT_BUTTON && r.released)) {
            choose(&r, st, o);
        } else if (k == 0) {
            r.armed = 1;
        } else if (r.armed) {
            step(&r, k, st, o);
        }
        o->music(o->ctx);
        if (*st->net_off == 0) o->net_sync(o->ctx);
        if (r.result < 0 && (*st->buttons == RIGHT_BUTTON && r.released)) {   /* the right button is the Done of the level */
            o->sound(o->ctx, CHOSEN);
            r.released = 0;
            done(&r, st, o);
        } else if (r.result < 0 && (o->deadline_passed(o->ctx) || *st->quit == 1)) {   /* the idle deadline and quit: Done for the whole screen */
            o->sound(o->ctx, CHOSEN);
            r.result = CONTROLS_PAGE_DONE;
        }
    } while (r.result < 0);
    if (options != 0) o->free(o->ctx, options);
    return (ControlsPageResult)r.result;
}
