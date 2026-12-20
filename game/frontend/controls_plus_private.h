#ifndef CONTROLS_PLUS_PRIVATE_H
#define CONTROLS_PLUS_PRIVATE_H
/* What controls_plus.c and controls_plus_draw.c share: the screen's measures, tables, state and small helpers (split out of controls_plus.c, no behaviour change). */
#include "game/frontend/controls_plus.h"


#include "game/frontend/page_arrows.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/sys/port_log.h"

enum { ENTER = 0xd, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, LEFT = 0x4b00, RIGHT = 0x4d00, DOWN = 0x5000,
       INSERT = 0x5200, DELETE = 0x5300, LEFT_BUTTON = 1, RIGHT_BUTTON = 2 };
enum { MOVED = 0x47, CHOSEN = 0x48, WAIT = 0x2ee0, CAPTURE_WAIT = 500, REST = 0x19, WIDE = 0x280 };
#define PROMPT_LONG "Press a button or move an axis..."
#define PROMPT_SHORT "Press a button or axis..."
enum { PROMPT_GAP = 16 };   /* the room kept between a label and the prompt that follows it */
enum { STYLE_CREAM = 0, STYLE_YELLOW = 1, STYLE_RED = 2, STYLE_DIM = 4, STYLE_WHITE = 3, LABEL_X = 16, VALUE_RIGHT = 600, STEP = 5, FORCE_FINE = 20 };
enum { PAGES = 4, HUB_PAGE = 0, KEYBOARD_PAGE = 1, ACTION_PAGE = 2, TUNE_PAGE = 3, PEDALS_PAGE = 4, FORCE_PAGE = 5, HOTKEY_PAGE = 6, HELP_PAGE = 7, SETUP_PAGES = 6 };   /* PAGES: the page indicator's count (the exe's three); the setup pages are the six after the hub (Controller tuning's three are TUNE, PEDALS and FORCE, the hotkey buttons the last) and the help page follows them */
enum { TUNE_PAGES = 3, STEER_ROWS = TUNE_COUNT, PEDAL_ROWS = 6, FEEDBACK_ROWS = 6, WHEEL_FEEDBACK_ROWS = 8, FORCE_PUSH = 40, DPAD_FIRST = 11, DPAD_LAST = 14, STICK_HELD = 16000, FORCE_STEP_CENTRING = 3, FORCE_STEP_IMPACT = 6 };   /* FORCE_PUSH: how long each way of the test's push lasts (deadline ticks); the gamepad's D-pad buttons; STICK_HELD: a stick this far out is what sends a menu its arrows */
/* the hub's rows (Controls Setup, level 1), in two groups. Keyboard: its keys and the race's hotkeys. Controller: the device, Test (the last button or axis moved, live),
 * the three pages (each with its summary and a triangle). Then Restore all defaults.
 * Test can have the focus: a controller's accept and cancel buttons then do nothing but show on its line, so every button can be tried */
enum { HUB_KEYBOARD, HUB_HELP, HUB_DEVICE, HUB_TEST, HUB_BUTTONS, HUB_TUNING, HUB_HOTKEYS, HUB_RESTORE, HUB_ROWS };   /* HUB_HELP is the keyboard hotkeys' row: read only, it opens the help page */
static const int HUB_Y[HUB_ROWS] = { 116, 140, 200, 224, 258, 282, 306, 354 };   /* the pages apart from Test; Restore all defaults a blank row below the pages */
/* the page each of the hub's page rows opens (0: not a page row) */
static const int HUB_ROW_PAGE[HUB_ROWS] = { KEYBOARD_PAGE, HELP_PAGE, 0, 0, ACTION_PAGE, TUNE_PAGE, HOTKEY_PAGE, 0 };
enum { HUB_TEST_Y = 224, HUB_HEADER_KEYBOARD_Y = 100, HUB_HEADER_CONTROLLER_Y = 184, HUB_PITCH = 24, HUB_ARROW_GAP = 4 };
/* the device each page is for, under the title */
enum { SUBTITLE_RIGHT = 600, SUBTITLE_Y = 64 };   /* on the title's line, to its right: the rows' right edge; 64 puts the small capitals' body (y 72..81) at the title's (69..83) */
static const char *const SUBTITLE[SETUP_PAGES] = { "Keyboard", "Game controller", "Game controller", "Game controller", "Game controller", "Game controller" };
/* the title where the configuration screens' are (extras_menu.c's and graphics_own.c's TITLE_X, TITLE_Y) */
enum { TITLE_X = 8, TITLE_Y = 56 };
static const char *const TITLE = "Controls Setup";   /* title case: the title art's letters are the CD's own */
/* the rows: a line per row and per group header, 21 apart, a group after the first 8 lower; the second group ends with Defaults,
 * and the page stays between the title's band and the buttons' (96..430) */
enum { ROW_TOP = 100, ROW_PITCH = 21, ROW_TALL = 19, GROUP_GAP = 8, DEFAULTS_GAP = 14,
       LETTERS_MIDDLE = 13 };   /* graver18's capitals are y 5..21 of the line: their middle, where a triangle beside a row is centred */
/* the tuning page's rows are as far apart as its '%' needs: graver18's reaches y 5..21 of its line, and the smooth draw
 * keeps its shadow and the background's cover (own_plus_text, 6 of room) below that, which the next row's cover
 * would cut off at 21 apart. The page has only five lines, so it has the room. */
enum { FEEDBACK_WHEEL_PITCH = 22, WHEEL_PITCH = 19, TUNE_PITCH = 28, PEDAL_PITCH = 26, HOTKEY_PITCH = 20, HOTKEY_DEFAULTS_GAP = 6, HOTKEY_LIFT = 20 };
/* the actions each bind page shows, in its order. The buttons page is the keyboard's list; Pause and the race menu are the race's keys, with the hotkeys */
static const PortAction BUTTON_ROWS[] = { ACT_STEER_LEFT, ACT_STEER_RIGHT, ACT_GAS, ACT_BRAKE, ACT_GEAR_UP, ACT_GEAR_DOWN,
                                          ACT_HANDBRAKE, ACT_HORN, ACT_CAMERA, ACT_NITRO, ACT_LOOK_BACK };   /* Look back last: it may be hidden */
static const PortAction HOTKEY_ROWS[] = { ACT_MIRROR, ACT_RADAR, ACT_VIEW_DISTANCE, ACT_SOUND, ACT_MARKERS, ACT_HUD, ACT_TOP_ROW, ACT_REPLAY, ACT_STATS,
                                          ACT_DASH_MAP, ACT_PAUSE, ACT_RACE_MENU, ACT_NEXT_CAR, ACT_PREV_CAR, ACT_TACH };
enum { BUTTON_COUNT = sizeof BUTTON_ROWS / sizeof BUTTON_ROWS[0], HOTKEY_BINDS = sizeof HOTKEY_ROWS / sizeof HOTKEY_ROWS[0] };
/* each page's two groups: the rows in each, and their headers (NULL none). The hotkeys page is one group, Defaults included.
 * Indexed by page - KEYBOARD_PAGE. */
static const int GROUP_ROWS[SETUP_PAGES][2] = { { 6, 6 }, { 6, 6 }, { STEER_ROWS, 2 }, { PEDAL_ROWS, 2 }, { FEEDBACK_ROWS, 1 }, { HOTKEY_BINDS + 1, 0 } };
static const char *const GROUP_HEADER[SETUP_PAGES][2] = { { "Driving", "Other" }, { "Driving", "Other" },
                                                          { "Steering", NULL }, { "Pedals", NULL }, { "Feedback", NULL }, { "In-race hotkeys", NULL } };
/* Done and Cancel as the original's (00413aa0, 00463f80's calls) */
enum { DONE_X = 50, CANCEL_X = 565, ITEMS_Y = 450 };

/* the small notes beside two rows' labels: these controls do nothing without their switch. Lower than the label, so the two share a baseline at their sizes */
static const char *const NITRO_NOTE = "only when cheat enabled";
static const char *const LOOK_BACK_NOTE = "only with 360 camera";
static const char *const RESTOMOD_NOTE = "only in Restomod";
enum { NOTE_GAP = 12, NOTE_DROP = 6 };

/* the live bars, the tuning pages' last group: a label, a track with the dead zone shaded and the end stop marked, a fill to where the stick or pedal is, and what
 * the game reads in words; the fill runs from the track's middle (steering) or left end (a pedal) */
enum { BAR_TOP = 364, PEDAL_TOP = 358, BAR_PITCH = 46, PEDAL_BAR_PITCH = 44, BAR_H = 22, BAR_OUT = 8, BAR_MARK_OUT = 3, BAR_X0 = 160, BAR_X1 = 488, BAR_HEADER_UP = 28 };   /* sliders as tall as the Audio screen's */
static const char *const BAR_LABEL[BAR_COUNT] = { "Steering", "Throttle", "Brake" };

static const char *const TUNE_LABEL[TUNE_ALL] = { "Dead zone", "Sensitivity", "End stop", "Steering curve", "Speed sensitivity (gamepad)", "Wheel rotation", "Gas dead zone", "Gas end stop", "Gas curve", "Brake dead zone", "Brake end stop", "Brake curve", "Force feedback", "Rumble", "Road effects", "Impacts", "Steering force", "Centring", "Tyre slip" };
static const char *const CURVE_NAME[CURVE_COUNT] = { "Auto", "Linear", "Original", "Soft", "Very soft" };
static const int TUNE_MIN[TUNE_ALL] = { 0, 50, 50, CURVE_AUTO, 0, WHEEL_ROTATION_MIN, 0, 50, LINEAR_AT, 0, 50, LINEAR_AT, 0, 0, 0, 0, 0, 0, 0 };
static const int TUNE_MAX[TUNE_ALL] = { 50, 200, 100, CURVE_COUNT - 1, 100, WHEEL_ROTATION_MAX, 50, 100, 300, 50, 100, 300, 100, 100, 100, 100, 100, 100, 100 };
static const int TUNE_STEP[TUNE_ALL] = { STEP, STEP, STEP, 1, STEP, WHEEL_ROTATION_STEP, STEP, STEP, 0, STEP, STEP, 0, STEP, STEP, STEP, STEP, STEP, STEP, STEP };   /* a pedal's curve steps by name (pedal_curve) */
static const int TUNE_NEUTRAL[TUNE_ALL] = { 0, 100, 100, CURVE_AUTO, 0, WHEEL_ROTATION_DEFAULT, 0, 100, LINEAR_AT, 0, 100, LINEAR_AT, 100, 100, 100, 100, 100, 100, 100 };   /* what a zero-initialised or out-of-range field counts as */

static inline int is_pedal_curve(int which) { return which == TUNE_GAS_CURVE || which == TUNE_BRAKE_CURVE; }

/* a pedal's curve by name, as the steering's: the nearest of the three to a linearity a file holds */
static const int PEDAL_CURVE_AT[] = { LINEAR_AT, SOFT_AT, VERY_SOFT_AT };
enum { PEDAL_CURVES = sizeof PEDAL_CURVE_AT / sizeof PEDAL_CURVE_AT[0] };
static inline int pedal_curve(int linearity) { return linearity < (LINEAR_AT + SOFT_AT) / 2 ? 0 : linearity < (SOFT_AT + VERY_SOFT_AT) / 2 ? 1 : 2; }

static int *tune_field(PortControls *c, int which)
{
    int *const field[TUNE_ALL] = { &c->deadzone, &c->sensitivity, &c->endstop, &c->curve, &c->speedsteer, &c->wheel_rotation, &c->pedal[PEDAL_GAS].deadzone, &c->pedal[PEDAL_GAS].endstop, &c->pedal[PEDAL_GAS].linearity,
                                   &c->pedal[PEDAL_BRAKE].deadzone, &c->pedal[PEDAL_BRAKE].endstop, &c->pedal[PEDAL_BRAKE].linearity, &c->ffb_strength, &c->rumble_strength, &c->ffb_road, &c->ffb_impacts, &c->ffb_steer, &c->ffb_centring, &c->ffb_slip };
    int *const v = field[which];
    if ((which == TUNE_ENDSTOP || which == TUNE_CURVE || which == TUNE_ROTATION || which == TUNE_GAS_ENDSTOP || which == TUNE_BRAKE_ENDSTOP || is_pedal_curve(which)) && (*v < TUNE_MIN[which] || *v > TUNE_MAX[which])) *v = TUNE_NEUTRAL[which];   /* zero-initialised: the whole travel, the device's own curve */
    return v;
}

static inline int tune_value(const PortControls *c, int which)
{
    PortControls copy = *c;
    return *tune_field(&copy, which);
}

/* a row's limits: an end stop stays CONTROLS_END_OVER_DEAD above its dead zone (at it, the pedal or stick is on or off) */
static inline int tune_low(const PortControls *c, int which)
{
    const int dead = which == TUNE_ENDSTOP ? TUNE_DEADZONE : which == TUNE_GAS_ENDSTOP ? TUNE_GAS_DEADZONE : which == TUNE_BRAKE_ENDSTOP ? TUNE_BRAKE_DEADZONE : -1;
    if (dead < 0) return TUNE_MIN[which];
    const int floor = tune_value(c, dead) + CONTROLS_END_OVER_DEAD;
    return floor > TUNE_MIN[which] ? floor : TUNE_MIN[which];
}

static inline int tune_high(const PortControls *c, int which)
{
    const int end = which == TUNE_DEADZONE ? TUNE_ENDSTOP : which == TUNE_GAS_DEADZONE ? TUNE_GAS_ENDSTOP : which == TUNE_BRAKE_DEADZONE ? TUNE_BRAKE_ENDSTOP : -1;
    if (end < 0) return TUNE_MAX[which];
    const int ceiling = tune_value(c, end) - CONTROLS_END_OVER_DEAD;
    return ceiling < TUNE_MAX[which] ? ceiling : TUNE_MAX[which];
}

/* the page indicator's words: over the clean background on pages 2 and 3 (put back under them), plain on page 1, which is
 * the exe's own picture */
static inline PageNavOps nav_ops(const ControlsMenuOps *o, int clean)
{
    const int smooth = clean && o->plus_text_smooth != NULL;
    const PageNavOps n = { o->ctx, smooth ? o->plus_text_smooth : o->plus_text, o->plus_text_width,
                           o->pointer_in_rect, o->plus_arrow_size, o->plus_arrow, o->plus_nav_text, smooth };
    return n;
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
    int travel[BAR_COUNT];   /* and where the stick or pedal itself is (controls_plus_travel) */
    int auto_linear;         /* the device is a wheel: what the curve's Auto is */
    int wheel;               /* the device now is a wheel (SDL calls it one): the Steering page has its Wheel rotation row */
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
    int menu_wheel;       /* the device now is a wheel the menus read as one (not a gamepad-mapped wheel): the buttons page has Menu accept and Menu back */
    int restomod;         /* ControlsPlus's: the mode, for the help page's keys */
    int key_defaults[PKEY_COUNT];   /* config.dat's keys (the exe's page 1), what the keyboard has until it is the player's */
    const char *notice;      /* a key refused in the capture, shown in the row */
    int three;               /* kept for the callers' state; the hub is the first level either way */
} Run;

/* the help page, "Keyboard hotkeys": the race's own keys (fixed; docs/keys.md has them all), read only. Restomod's are left out of the other modes, where they do nothing;
 * `other` is a row's label in those modes when it differs (F7: Restomod's HUD cycle, the original's top row on and off) */
typedef struct HotKey { const char *what, *key; int restomod; const char *other; } HotKey;
#ifdef __APPLE__
#define FULL_SCREEN_KEY "Cmd+Ctrl+F"
#else
#define FULL_SCREEN_KEY "Alt+Enter"
/* the words go through the draw that puts the clean background back under them (own_plus_text), since the page is
 * drawn over it; with no smooth op the plain one */
static inline void words(const ControlsMenuOps *o, int32_t style, const char *text, int32_t x, int32_t y)
{
    if (o->plus_text_smooth != NULL) o->plus_text_smooth(o->ctx, style, text, x, y);
    else o->plus_text(o->ctx, style, text, x, y);
}

static inline void text_right(const ControlsMenuOps *o, int lit, const char *text, int right, int y)
{
    words(o, lit ? STYLE_YELLOW : STYLE_CREAM, text, right - o->plus_text_width(o->ctx, text), y);
}

/* a group's header: as the other configuration screens draw theirs, red (plus_header), or a red row without the op */
static inline void header(const Run *r, const ControlsMenuOps *o, const char *text, int page, int group)
{
    const int y = header_y(r, page, group);
    if (o->plus_header != NULL) o->plus_header(o->ctx, text, LABEL_X, y, VALUE_RIGHT - LABEL_X);
    else words(o, STYLE_RED, text, LABEL_X, y);
}

/* a key's words on the keyboard page: "NOT SET" (drawn red) for none, else the platform's name for the key */
static inline void key_text(const Run *r, const ControlsMenuState *st, const ControlsMenuOps *o, PortKey key, char *out,
                     size_t size)
{
    const int code = port_controls_key(st->plus->port, r->key_defaults, key);
    snprintf(out, size, "%s", "NOT SET");
    if (code != 0 && o->plus_key_name != NULL) o->plus_key_name(o->ctx, code, out, size);
}

/* a row's small note right of its label; none without the op or a note (a capture's prompt takes the room) */
static inline void row_note(const ControlsMenuOps *o, const char *label, const char *note, int y)
{
    if (note != NULL && o->plus_note != NULL) o->plus_note(o->ctx, note, LABEL_X + o->plus_text_width(o->ctx, label) + NOTE_GAP, y + NOTE_DROP);
}

/* the hub's summaries: a page's part of the controls is Default or Changed */
/* a hotkeys page action; any other is the buttons page's (Analog steering, with no row, too) */
static inline int is_hotkey(int act)
{
    for (int i = 0; i < HOTKEY_BINDS; i++)
        if ((int)HOTKEY_ROWS[i] == act) return 1;
    return 0;
}

static inline int binds_changed(const PortControls *c, int hotkeys)
{
    const PortControls d = port_controls_defaults();
    for (int a = 0; a < ACT_COUNT; a++)
        if (is_hotkey(a) == hotkeys && memcmp(c->bind[a], d.bind[a], sizeof c->bind[a]) != 0) return 1;
    return 0;
}

static inline int buttons_changed(const PortControls *c) { return binds_changed(c, 0); }
static inline int hotkeys_changed(const PortControls *c) { return binds_changed(c, 1); }

static inline int tuning_changed(const PortControls *c)
{
    const PortControls d = port_controls_defaults();
    return c->deadzone != d.deadzone || c->sensitivity != d.sensitivity || tune_value(c, TUNE_ENDSTOP) != d.endstop || tune_value(c, TUNE_CURVE) != d.curve || c->speedsteer != d.speedsteer;
}

static inline int pedals_changed(const PortControls *c)
{
    return tune_value(c, TUNE_GAS_DEADZONE) != 0 || tune_value(c, TUNE_GAS_ENDSTOP) != 100 || tune_value(c, TUNE_BRAKE_DEADZONE) != 0 || tune_value(c, TUNE_BRAKE_ENDSTOP) != 100
           || c->pedal[PEDAL_GAS].linearity > 100 || c->pedal[PEDAL_BRAKE].linearity > 100 || c->pedal[PEDAL_GAS].invert || c->pedal[PEDAL_BRAKE].invert;
}

static inline int force_changed(const PortControls *c)
{
    const PortControls d = port_controls_defaults();
    return c->ffb_strength != d.ffb_strength || c->rumble_strength != d.rumble_strength || c->ffb_road != d.ffb_road || c->ffb_impacts != d.ffb_impacts || c->ffb_invert != d.ffb_invert
           || c->ffb_steer != d.ffb_steer || c->ffb_centring != d.ffb_centring || c->ffb_slip != d.ffb_slip;
}

static inline int hub_changed(const PortControls *c, int row)
{
    return row == HUB_KEYBOARD ? c->keys_custom != 0 : row == HUB_BUTTONS ? buttons_changed(c) : row == HUB_HOTKEYS ? hotkeys_changed(c) : tuning_changed(c) || pedals_changed(c) || force_changed(c);
}

/* the Test line: the last button or axis moved, named as the Game controller page names it; "No controller" in red with none; nothing until one moves */
static inline void poll_test(Run *r, const ControlsMenuOps *o)
{
    RawPad now;
    const int have = o->pad_raw(o->ctx, &now) != 0;
    if (have != r->test_have) {
        r->test_have = have;
        r->redraw = 1;
        if (have) r->test_rest = now, r->gamepad = now.gamepad, r->auto_linear = !now.gamepad || now.wheel;
    }
    if (r->wheel != (have && now.wheel)) r->wheel = have && now.wheel, wheel_feedback_page = r->wheel, r->redraw = 1;
    if (r->menu_wheel != (have && now.wheel && !now.gamepad)) r->menu_wheel = have && now.wheel && !now.gamepad, r->redraw = 1;
    r->pad_down = 0;
    if (!have) return;
    for (int i = 0; i < now.buttons && i < (int)(sizeof now.button / sizeof now.button[0]); i++)
        if (now.button[i]) r->pad_down = 1;
    const ControlSource got = control_map_detect(&r->test_rest, &now, 0);
    if (got.kind != SRC_NONE && memcmp(&got, &r->test_last, sizeof got) != 0) r->test_last = got, r->redraw = 1;
}

/* the tuning page's bars: the pad read through the bindings now (the edits above them take effect at once), a redraw when a bar moved */
static inline void poll_bars(Run *r, const ControlsMenuOps *o, const ControlsMenuState *st)
{
    RawPad now;
    const int have = o->pad_raw(o->ctx, &now) != 0;
    if (have != r->test_have) r->test_have = have, r->redraw = 1;
    for (int b = 0; b < BAR_COUNT; b++) {
        const int v = have ? controls_plus_bar(st->plus->port, &now, b) : 0, travel = have ? controls_plus_travel(st->plus->port, &now, b) : 0;
        if (v != r->bar[b] || travel != r->travel[b]) r->bar[b] = v, r->travel[b] = travel, r->redraw = 1;
    }
}

/* a small triangle to the right of a row that opens a page; ">" when the screen has no art for it */
static inline void row_arrow(const ControlsMenuOps *o, int lit, int y)
{
    int32_t w = 0, h = 0;
    if (o->plus_arrow != NULL && o->plus_arrow_size != NULL && o->plus_arrow_size(o->ctx, 1, &w, &h)) o->plus_arrow(o->ctx, 1, lit, VALUE_RIGHT + HUB_ARROW_GAP, y + LETTERS_MIDDLE - h / 2);   /* level with the row's letters, not with its box */
    else words(o, lit ? STYLE_YELLOW : STYLE_CREAM, ">", VALUE_RIGHT + HUB_ARROW_GAP, y);
}

enum { DEVICES_MAX = 8 };

static inline int device_list(const ControlsMenuOps *o, ControlsDevice out[DEVICES_MAX])
{
    const int n = o->plus_devices != NULL ? (int)o->plus_devices(o->ctx, out, DEVICES_MAX) : 0;
    return n < 0 ? 0 : n > DEVICES_MAX ? DEVICES_MAX : n;
}

/* the Device row's words: "Auto: <the device in use>" or "Auto: none connected" (red), the device chosen, or "<name> (not connected)" (red) for a chosen one that is not plugged in */
static inline int device_text(const ControlsMenuState *st, const ControlsMenuOps *o, char *out, size_t size)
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
static inline void step_device(Run *r, int direction, const ControlsMenuState *st, const ControlsMenuOps *o)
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

/* the whole screen: the page, its rows and the buttons (controls_plus_draw.c) */
void cp_draw(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o);

#endif
static const HotKey HOTKEYS[] = {
    { "Full screen", FULL_SCREEN_KEY, 0, NULL },   /* first: its key is the longest, and the top rows are above the background's "&" */
    { "Rear-view mirror", "F1", 1, NULL }, { "Police radar", "F2", 1, NULL }, { "View distance", "F3", 0, NULL }, { "Sound on and off", "F5", 0, NULL },
    { "Rival car markers", "F6", 0, NULL }, { "Cycle HUDs and dials on and off", "F7", 0, "Top HUD on and off" }, { "Top HUD layout", "F8", 0, NULL }, { "Replay of this race", "F9", 0, NULL },
    { "3D render stats", "F12", 1, NULL }, { "Dash map", "M", 0, NULL }, { "Rev counter on and off", "T", 1, NULL }, { "Follow a car", "Alt+Ctrl+1 to 8", 0, NULL },
    { "Pause", "P", 0, NULL }, { "Race menu", "Esc", 0, NULL } };
enum { HOTKEY_COUNT = sizeof HOTKEYS / sizeof HOTKEYS[0], HOTKEY_HEADER_Y = 100, HOTKEY_FIRST_Y = 121 };   /* the keys: one column, left aligned, clear of the longest label (to x 262) and, below y 240, ending before the background's big "&" (from x 410); the one long key, Full screen's, is the first row, above the "&" */

/* the keyboard's keys shown: Look back is the last */
static inline int key_rows(const Run *r) { return PKEY_COUNT - r->hide_look_back; }
/* the controller's actions shown, Defaults the row after them (Analog steering has no row: Steer left and right take a stick's halves) */
/* the buttons page's rows: BUTTON_ROWS (Look back, its last, unless the mode hides it), then a wheel's two for the menus */
enum { MENU_ROWS = 2, NO_LOOK_BACK = BUTTON_COUNT - 1 };
static inline int action_rows(const Run *r) { return BUTTON_COUNT - r->hide_look_back + (r->menu_wheel ? MENU_ROWS : 0); }
/* the controller hotkeys page: one row a hotkey, Defaults the row after them */
static inline int hotkey_rows(void) { return HOTKEY_BINDS; }
/* the pages of value rows (the tuning page, the Force feedback page), how many rows each has before Defaults, and the tune id of a row */
static inline int tune_page(const Run *r) { return r->page == TUNE_PAGE || r->page == PEDALS_PAGE || r->page == FORCE_PAGE; }
static inline int tune_rows(const Run *r) { return r->page == FORCE_PAGE ? (r->wheel ? WHEEL_FEEDBACK_ROWS : FEEDBACK_ROWS) : r->page == PEDALS_PAGE ? PEDAL_ROWS : r->wheel ? STEER_ROWS : STEER_ROWS - 1; }
/* a wheel's Feedback rows (W5c): the strength, then the three forces of its own, then Road and Impacts; no Rumble (a pad's). A pad's are the strength, Rumble, Road and Impacts */
static const int WHEEL_FEEDBACK_ID[] = { TUNE_FORCE, TUNE_STEER, TUNE_CENTRING, TUNE_SLIP, TUNE_ROAD, TUNE_IMPACTS };
static inline int tune_id(const Run *r, int row) { return r->page == FORCE_PAGE ? (r->wheel ? (row < (int)(sizeof WHEEL_FEEDBACK_ID / sizeof WHEEL_FEEDBACK_ID[0]) ? WHEEL_FEEDBACK_ID[row] : -1) : TUNE_FORCE + row) : r->page == PEDALS_PAGE ? TUNE_GAS_DEADZONE + row : row; }
/* the Feedback page's last row: not a value, the test */
static inline int invert_row_of(const Run *r) { return r->wheel ? WHEEL_FEEDBACK_ROWS - 2 : FEEDBACK_ROWS - 2; }
static inline int is_test_row(const Run *r, int row) { return r->page == FORCE_PAGE && row == invert_row_of(r) + 1; }
/* the Feedback page's row for the forces' direction: On or Off, not a tune value */
static inline int is_invert_row(const Run *r, int row) { return r->page == FORCE_PAGE && row == invert_row_of(r); }
static inline int wheel_now(const ControlsMenuOps *o)
{
    RawPad now;
    return o->pad_raw(o->ctx, &now) != 0 && now.wheel;
}
/* auto becomes the other of what it gives this device */
static inline void toggle_invert(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o)
{
    PortControls *const c = st->plus->port;
    c->ffb_invert = !control_map_ffb_inverted(c, wheel_now(o));   /* not `custom`: a wheel with no bindings keeps its pedals */
    r->redraw = 1;
}
/* the pages with bars have them as a row after Defaults, the test area */
static inline int has_bars(const Run *r) { return r->page == TUNE_PAGE || r->page == PEDALS_PAGE; }
static inline int bar_count(const Run *r) { return r->page == PEDALS_PAGE ? 2 : has_bars(r); }   /* a row each: the steering's, or the throttle's and the brake's */
static inline int bar_row(const Run *r) { return has_bars(r) ? tune_rows(r) + 1 : -1; }   /* the first of them */
static inline int on_bars(const Run *r, int row) { return has_bars(r) && row >= bar_row(r) && row < bar_row(r) + bar_count(r); }
/* the pages whose rows are controller bindings, and how many */
static inline int bind_page(const Run *r) { return r->page == ACTION_PAGE || r->page == HOTKEY_PAGE; }
static inline int bind_rows(const Run *r) { return r->page == HOTKEY_PAGE ? hotkey_rows() : action_rows(r); }


/* the rows before Done: the keyboard's keys and Defaults, the actions and Defaults, the tuning rows and Defaults */
static inline int rows(const Run *r)
{
    if (r->page == HUB_PAGE) return HUB_ROWS;
    if (r->page == HELP_PAGE) return 0;   /* read only: Done and Cancel are all there is to select */
    return r->page == KEYBOARD_PAGE ? key_rows(r) + 1 : bind_page(r) ? bind_rows(r) + 1 : tune_rows(r) + 1 + bar_count(r);
}
static inline int done_row(const Run *r) { return rows(r); }
static inline PortAction act_of(const Run *r, int row)
{
    if (r->page == HOTKEY_PAGE) return HOTKEY_ROWS[row];
    const int plain = BUTTON_COUNT - r->hide_look_back;   /* BUTTON_ROWS' rows shown */
    return row < plain ? BUTTON_ROWS[row] : row == plain ? ACT_MENU_ACCEPT : ACT_MENU_BACK;
}
static inline int cancel_row(const Run *r) { return rows(r) + 1; }
/* the page number between Done and Cancel, on Controller tuning's pages */
static inline int nav_row(const Run *r) { return tune_page(r) ? rows(r) + 2 : -1; }

/* the group a row is in, of the page's two */
/* the Steering page's first group is a row shorter without a wheel (Wheel rotation is its last row) */
static inline int group0_rows(const Run *r, int page) { return page == TUNE_PAGE - KEYBOARD_PAGE || page == FORCE_PAGE - KEYBOARD_PAGE ? tune_rows(r) : GROUP_ROWS[page][0]; }
static inline int group_of(const Run *r, int page, int row) { return row < group0_rows(r, page) ? 0 : 1; }

/* the line a group's header takes (or its first row, when it has none): the lines before it are the earlier groups' */
static inline int group_line(const Run *r, int page, int group)
{
    return group == 0 ? 0 : (GROUP_HEADER[page][0] != NULL) + group0_rows(r, page);
}

/* a group after the first is GROUP_GAP lower than the lines above it */
/* the hotkeys page has fifteen lines and Defaults under them: close together, and a smaller gap before Defaults, keeps it above the buttons. The buttons page is the keyboard's */
/* the buttons page of a wheel (two rows longer) has its rows closer, so that Defaults stays above the buttons; set when the screen opens */
extern int wheel_buttons_page;   /* defined in controls_plus.c */
/* a wheel's Feedback page has two rows more than a pad's: closer too. Kept up to date as the device changes */
extern int wheel_feedback_page;   /* defined in controls_plus.c */
static inline int pitch_of(int page) { return page == ACTION_PAGE - KEYBOARD_PAGE && wheel_buttons_page ? WHEEL_PITCH : page == FORCE_PAGE - KEYBOARD_PAGE && wheel_feedback_page ? FEEDBACK_WHEEL_PITCH : page == TUNE_PAGE - KEYBOARD_PAGE || page == FORCE_PAGE - KEYBOARD_PAGE ? TUNE_PITCH : page == PEDALS_PAGE - KEYBOARD_PAGE ? PEDAL_PITCH : page == HOTKEY_PAGE - KEYBOARD_PAGE ? HOTKEY_PITCH : ROW_PITCH; }
/* the hotkeys page's fifteen lines and Defaults start HOTKEY_LIFT higher than the other pages': they would end below the band */
static inline int line_y(int page, int line, int group) { return ROW_TOP - (page == HOTKEY_PAGE - KEYBOARD_PAGE ? HOTKEY_LIFT : 0) + line * pitch_of(page) + (group > 0 ? GROUP_GAP : 0); }

static inline int row_y(const Run *r, int row)
{
    if (r->page == HUB_PAGE) return HUB_Y[row];
    if (on_bars(r, row)) return r->page == PEDALS_PAGE ? PEDAL_TOP + (row - bar_row(r)) * PEDAL_BAR_PITCH : BAR_TOP + (row - bar_row(r)) * BAR_PITCH;
    const int page = r->page - KEYBOARD_PAGE, group = group_of(r, page, row);
    const int first = group == 0 ? 0 : group0_rows(r, page);
    const int line = group_line(r, page, group) + (GROUP_HEADER[page][group] != NULL) + (row - first);
    return line_y(page, line, group) + ((r->page == KEYBOARD_PAGE && row == key_rows(r)) || (bind_page(r) && row == bind_rows(r)) || (tune_page(r) && row == tune_rows(r)) ? (r->page == HOTKEY_PAGE || r->page == PEDALS_PAGE ? HOTKEY_DEFAULTS_GAP : DEFAULTS_GAP) : 0);   /* a blank row's worth (the hub's gap above Restore all defaults) before Defaults */
}

static inline int header_y(const Run *r, int page, int group) { return line_y(page, group_line(r, page, group), group); }

static inline void move_to(const Run *r, int row, const ControlsMenuOps *o)
{
    if (row == nav_row(r)) o->pointer_move_to(o->ctx, (CONTROLS_NAV_X0 + 3 * CONTROLS_NAV_X1) / 4, (CONTROLS_NAV_Y0 + CONTROLS_NAV_Y1) / 2);   /* on the right arrow: the middle counts as the left one */
    else if (row >= done_row(r)) o->pointer_move_to(o->ctx, row == done_row(r) ? DONE_X : CANCEL_X, ITEMS_Y);
    else o->pointer_move_to(o->ctx, 200, row_y(r, row) + ROW_TALL / 2);
}

static inline void select_row(Run *r, int row, const ControlsMenuOps *o)
{
    if (r->selected == row) return;
    r->selected = row;
    r->redraw = 1;
    o->sound(o->ctx, MOVED);
}

/* the first band the pointer is in becomes the selection; over the page indicator it is none. A row's band comes before Done's and Cancel's: the keyboard page's Defaults row
 * ends below y 405, where Done's band starts, and the pointer over its lower part lit Done (and Enter or the click left the page) */
static inline void follow(Run *r, const ControlsMenuOps *o)
{
    for (int row = 0; row < rows(r); row++) {
        const int top = row_y(r, row) - 2;
        if (o->pointer_in_rect(o->ctx, 0, WIDE, top, top + (r->page == HUB_PAGE ? HUB_PITCH : pitch_of(r->page - KEYBOARD_PAGE)))) {
            select_row(r, row, o);
            return;
        }
    }
    if (tune_page(r) && controls_plus_nav_hit(o)) {   /* over Done's band: before it */
        select_row(r, nav_row(r), o);
        return;
    }
    if (o->pointer_in_rect(o->ctx, 0x145, WIDE, 0x195, 0x1e0)) {
        select_row(r, cancel_row(r), o);
        return;
    }
    if (o->pointer_in_rect(o->ctx, 0, 0x140, 0x195, 0x1e0)) select_row(r, done_row(r), o);
}


/* the words go through the draw that puts the clean background back under them (own_plus_text), since the page is
 * drawn over it; with no smooth op the plain one */
static inline void words(const ControlsMenuOps *o, int32_t style, const char *text, int32_t x, int32_t y)
{
    if (o->plus_text_smooth != NULL) o->plus_text_smooth(o->ctx, style, text, x, y);
    else o->plus_text(o->ctx, style, text, x, y);
}

static inline void text_right(const ControlsMenuOps *o, int lit, const char *text, int right, int y)
{
    words(o, lit ? STYLE_YELLOW : STYLE_CREAM, text, right - o->plus_text_width(o->ctx, text), y);
}

/* a group's header: as the other configuration screens draw theirs, red (plus_header), or a red row without the op */
static inline void header(const Run *r, const ControlsMenuOps *o, const char *text, int page, int group)
{
    const int y = header_y(r, page, group);
    if (o->plus_header != NULL) o->plus_header(o->ctx, text, LABEL_X, y, VALUE_RIGHT - LABEL_X);
    else words(o, STYLE_RED, text, LABEL_X, y);
}

/* a key's words on the keyboard page: "NOT SET" (drawn red) for none, else the platform's name for the key */
static inline void key_text(const Run *r, const ControlsMenuState *st, const ControlsMenuOps *o, PortKey key, char *out,
                     size_t size)
{
    const int code = port_controls_key(st->plus->port, r->key_defaults, key);
    snprintf(out, size, "%s", "NOT SET");
    if (code != 0 && o->plus_key_name != NULL) o->plus_key_name(o->ctx, code, out, size);
}

/* a row's small note right of its label; none without the op or a note (a capture's prompt takes the room) */
static inline void row_note(const ControlsMenuOps *o, const char *label, const char *note, int y)
{
    if (note != NULL && o->plus_note != NULL) o->plus_note(o->ctx, note, LABEL_X + o->plus_text_width(o->ctx, label) + NOTE_GAP, y + NOTE_DROP);
}

/* the hub's summaries: a page's part of the controls is Default or Changed */
/* a hotkeys page action; any other is the buttons page's (Analog steering, with no row, too) */
static inline int is_hotkey(int act)
{
    for (int i = 0; i < HOTKEY_BINDS; i++)
        if ((int)HOTKEY_ROWS[i] == act) return 1;
    return 0;
}

static inline int binds_changed(const PortControls *c, int hotkeys)
{
    const PortControls d = port_controls_defaults();
    for (int a = 0; a < ACT_COUNT; a++)
        if (is_hotkey(a) == hotkeys && memcmp(c->bind[a], d.bind[a], sizeof c->bind[a]) != 0) return 1;
    return 0;
}

static inline int buttons_changed(const PortControls *c) { return binds_changed(c, 0); }
static inline int hotkeys_changed(const PortControls *c) { return binds_changed(c, 1); }

static inline int tuning_changed(const PortControls *c)
{
    const PortControls d = port_controls_defaults();
    return c->deadzone != d.deadzone || c->sensitivity != d.sensitivity || tune_value(c, TUNE_ENDSTOP) != d.endstop || tune_value(c, TUNE_CURVE) != d.curve || c->speedsteer != d.speedsteer;
}

static inline int pedals_changed(const PortControls *c)
{
    return tune_value(c, TUNE_GAS_DEADZONE) != 0 || tune_value(c, TUNE_GAS_ENDSTOP) != 100 || tune_value(c, TUNE_BRAKE_DEADZONE) != 0 || tune_value(c, TUNE_BRAKE_ENDSTOP) != 100
           || c->pedal[PEDAL_GAS].linearity > 100 || c->pedal[PEDAL_BRAKE].linearity > 100 || c->pedal[PEDAL_GAS].invert || c->pedal[PEDAL_BRAKE].invert;
}

static inline int force_changed(const PortControls *c)
{
    const PortControls d = port_controls_defaults();
    return c->ffb_strength != d.ffb_strength || c->rumble_strength != d.rumble_strength || c->ffb_road != d.ffb_road || c->ffb_impacts != d.ffb_impacts || c->ffb_invert != d.ffb_invert
           || c->ffb_steer != d.ffb_steer || c->ffb_centring != d.ffb_centring || c->ffb_slip != d.ffb_slip;
}

static inline int hub_changed(const PortControls *c, int row)
{
    return row == HUB_KEYBOARD ? c->keys_custom != 0 : row == HUB_BUTTONS ? buttons_changed(c) : row == HUB_HOTKEYS ? hotkeys_changed(c) : tuning_changed(c) || pedals_changed(c) || force_changed(c);
}

/* the Test line: the last button or axis moved, named as the Game controller page names it; "No controller" in red with none; nothing until one moves */
static inline void poll_test(Run *r, const ControlsMenuOps *o)
{
    RawPad now;
    const int have = o->pad_raw(o->ctx, &now) != 0;
    if (have != r->test_have) {
        r->test_have = have;
        r->redraw = 1;
        if (have) r->test_rest = now, r->gamepad = now.gamepad, r->auto_linear = !now.gamepad || now.wheel;
    }
    if (r->wheel != (have && now.wheel)) r->wheel = have && now.wheel, wheel_feedback_page = r->wheel, r->redraw = 1;
    if (r->menu_wheel != (have && now.wheel && !now.gamepad)) r->menu_wheel = have && now.wheel && !now.gamepad, r->redraw = 1;
    r->pad_down = 0;
    if (!have) return;
    for (int i = 0; i < now.buttons && i < (int)(sizeof now.button / sizeof now.button[0]); i++)
        if (now.button[i]) r->pad_down = 1;
    const ControlSource got = control_map_detect(&r->test_rest, &now, 0);
    if (got.kind != SRC_NONE && memcmp(&got, &r->test_last, sizeof got) != 0) r->test_last = got, r->redraw = 1;
}

/* the tuning page's bars: the pad read through the bindings now (the edits above them take effect at once), a redraw when a bar moved */
static inline void poll_bars(Run *r, const ControlsMenuOps *o, const ControlsMenuState *st)
{
    RawPad now;
    const int have = o->pad_raw(o->ctx, &now) != 0;
    if (have != r->test_have) r->test_have = have, r->redraw = 1;
    for (int b = 0; b < BAR_COUNT; b++) {
        const int v = have ? controls_plus_bar(st->plus->port, &now, b) : 0, travel = have ? controls_plus_travel(st->plus->port, &now, b) : 0;
        if (v != r->bar[b] || travel != r->travel[b]) r->bar[b] = v, r->travel[b] = travel, r->redraw = 1;
    }
}

/* a small triangle to the right of a row that opens a page; ">" when the screen has no art for it */
static inline void row_arrow(const ControlsMenuOps *o, int lit, int y)
{
    int32_t w = 0, h = 0;
    if (o->plus_arrow != NULL && o->plus_arrow_size != NULL && o->plus_arrow_size(o->ctx, 1, &w, &h)) o->plus_arrow(o->ctx, 1, lit, VALUE_RIGHT + HUB_ARROW_GAP, y + LETTERS_MIDDLE - h / 2);   /* level with the row's letters, not with its box */
    else words(o, lit ? STYLE_YELLOW : STYLE_CREAM, ">", VALUE_RIGHT + HUB_ARROW_GAP, y);
}

enum { DEVICES_MAX = 8 };

static inline int device_list(const ControlsMenuOps *o, ControlsDevice out[DEVICES_MAX])
{
    const int n = o->plus_devices != NULL ? (int)o->plus_devices(o->ctx, out, DEVICES_MAX) : 0;
    return n < 0 ? 0 : n > DEVICES_MAX ? DEVICES_MAX : n;
}

/* the Device row's words: "Auto: <the device in use>" or "Auto: none connected" (red), the device chosen, or "<name> (not connected)" (red) for a chosen one that is not plugged in */
static inline int device_text(const ControlsMenuState *st, const ControlsMenuOps *o, char *out, size_t size)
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
static inline void step_device(Run *r, int direction, const ControlsMenuState *st, const ControlsMenuOps *o)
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

/* the whole screen: the page, its rows and the buttons (controls_plus_draw.c) */
void cp_draw(Run *r, const ControlsMenuState *st, const ControlsMenuOps *o);

#endif
