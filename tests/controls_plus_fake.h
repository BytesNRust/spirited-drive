/* The fake ops the controls screen's tests drive controls_plus.c with: a key script and a pad script. */
#ifndef TNFS_TESTS_CONTROLS_PLUS_FAKE_H
#define TNFS_TESTS_CONTROLS_PLUS_FAKE_H

#include "game/frontend/controls_plus.h"
#include "test.h"
#include "game/sys/control_map.h"

#include "game/platform/platform.h"
#include "game/race/input_read.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ENTER = 0xd, ESCAPE = 0x1b, UP = 0x4800, LEFT = 0x4b00, RIGHT = 0x4d00, DOWN = 0x5000, INSERT = 0x5200,
       DELETE = 0x5300 };
/* the band a row's words may stand in (controls_plus.c's ROW_TOP .. the Done band) */
enum { BAND_TOP = 96, BAND_BOTTOM = 430 };
#ifdef __APPLE__
#define FULL_SCREEN_KEY_TEXT "Cmd+Ctrl+F"
#else
#define FULL_SCREEN_KEY_TEXT "Alt+Enter"
#endif
enum { PLAIN = 0, SMOOTH = 1, HEADER = 2, TITLE = 3, SUBTITLE = 4, NOTE = 5 };
/* a key script entry above 0xffff is not a key: HOLD(sc) puts a scancode down (f_key_down), RELEASE lets all go */
#define HOLD(sc) ((sc) << 16)
enum { RELEASE = 0x7fff0000 };

typedef struct Text { char text[100]; int kind; int32_t x, y; int style; } Text;

typedef struct Fake {
    const int *keys;
    int key_count, key_next;
    const RawPad *pads;      /* what pad_raw answers, one after the other (the last stays); NULL: no pad */
    int pad_count, pad_next;
    int deadline_calls;      /* deadline_passed answers 1 from this many calls on (never when 0) */
    int deadline_next;
    Text drawn[512];
    int drawn_count;
    int panels;              /* plus_panel calls: none on the pages (no panel, no red frame) */
    struct { int x0, y0, x1, y1, style; } panel[64];   /* the first of them */
    int composed;            /* plus_bgnd calls: the clean background is composed */
    int put;                 /* plus_bgnd_shape calls: the clean background is put on the screen */
    int legacy_bgnd;         /* shape() calls for the controls' own "bgnd" art: none when the clean one is there */
    int held;                /* the scancode f_key_down answers for (0: none) */
    int in_page;             /* the last thing drawn was one of the three pages (a subtitle), not the hub (its "Controller" header) */
    int hub_pads;            /* the hub's Test row reads the pads one after the other too (else it sees the first, and the script is for the page's capture) */
    int arrow_y[16], arrow_h[16], arrows;   /* the triangles drawn: where, and how tall the screen says they are */
    ControlsDevice devs[4];  /* what plus_devices lists */
    int ndevs;
    int dev_moves, dev_which, dev_after, dev_reads;   /* plus_device_raw: from dev_after reads on, device dev_which reads dev_moved (when dev_moves); the others rest */
    RawPad dev_moved;
    char chose_last[34];     /* the last guid plus_choose got ("" for auto) */
    int chose_calls;
    int finish;              /* the script's end leaves the whole screen with Done (quit) instead of pressing Escape */
    int16_t quit;
    int rest_from;           /* fixed_pointer: the key from which the resting mouse counts */
    int track_pointer;       /* the pointer is where the screen last moved it (pointer_move_to), or where px, py say with fixed_pointer: pointer_in_rect asks it (else it is nowhere) */
    int fixed_pointer;       /* the screen's pointer_move_to leaves px, py alone: a mouse that stays where it is */
    int32_t px, py;
    int move_at;             /* from this key on the mouse is at px_then (never when 0) */
    int32_t px_then;
    int arrow_lit[2];        /* the left and right triangle as last drawn: lit or not */
    int done_lit;            /* the last Done art asked for was the lit one (Donl) */
    int defaults_lit;        /* the last "Defaults" word was drawn lit (yellow) */
    int forces_none;         /* the device has no force feedback and no rumble */
    int forces[8], nforces;  /* the steps plus_forces was asked for */
    int forces_ffb, forces_rumble;   /* the strengths they came with */
    int forcing;             /* a push is on */
    int click_at, click_x;   /* at this key the left button is pressed at click_x, on the pointer's row (never when 0) */
    int16_t *buttons;
    int expired;             /* the deadline ran out: it stays so until it is set again */
    int capture_times_out;   /* a capture's deadline runs out with nothing pressed */
    int last_frame;          /* count only the last frame's panels */
    int fades_out, fades_in; /* the palette's fades: the screen's opening, and (the other menus' way) each change of page */
} Fake;

typedef struct Run { int hide_look_back; int restomod; ControlsPageResult result; PortControls port; Fake fake; int three; int finish; } Run;

/* what the last run applied, how often, and how often it opened the controls folder */
extern PortControls f_applied;
extern int f_applies, f_folders;
extern int char_width;   /* what a letter takes: a test makes the font wide */

int shown(const Fake *f, const char *text);
int shown_as(const Fake *f, const char *text, int kind);
int y_of_word(const Fake *f, const char *text, int kind);
ControlsMenuOps make_ops(Fake *f);
RawPad idle(void);
RawPad with_button(int b);
RawPad with_axis(int a, int v);
void run(Run *r, const int *keys, int key_count, const RawPad *pads, int pad_count);
int count_shown(const Fake *f, const char *text);
const Text *row_between(const Fake *f, const char *text, int above, int below);
RawPad idle_wheel(void);
int32_t f_text_width(void *ctx, const char *text);

/* scancodes */
enum { SC_Q = 0x10, SC_LEFT = 0x4b, SC_RIGHT = 0x4d, SC_F1 = 0x3b, SC_ESC = 0x01, SC_W = 0x11 };
const Text *drawn_as(const Fake *f, const char *text);

#define KEYS(...) (const int[]){ __VA_ARGS__ }, (int)(sizeof((const int[]){ __VA_ARGS__ }) / sizeof(int))
#define PADS(...) (const RawPad[]){ __VA_ARGS__ }, (int)(sizeof((const RawPad[]){ __VA_ARGS__ }) / sizeof(RawPad))

#define OPEN_KEYBOARD ENTER, 0
#define OPEN_BUTTONS DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0
#define OPEN_TUNING_BARS DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0   /* a tuning page opens on its bars when there is a pad */
#define OPEN_TUNING OPEN_TUNING_BARS, DOWN, 0, DOWN, 0                            /* and Done, then the first row */
#define TUNE_CANCEL UP, 0, LEFT, 0, ENTER, 0   /* on a tuning page: Done, then Left wraps to Cancel */
#define DONE_ROW UP, 0, ENTER, 0   /* from the first row, Up wraps to Done */
#define CANCEL_ROW UP, 0, RIGHT, 0, ENTER, 0   /* Done, then Right is Cancel */
/* back at the hub the selection is on the row that opened the page: the keyboard's Assignments is the first row, Controller tuning the sixth; Done is after Restore, the last row */
#define HUB_DONE_FROM_KEYBOARD DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0
#define HUB_DONE_FROM_TUNING DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0
#define TUNE_PAGE_LEAVE DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0   /* still on a tuning page, near its foot: down to its own Done */
/* Controller tuning's three pages open on the bars; Down is Done, Right the page number between Done and Cancel: Enter there is the next page, and Down from it the first row */
#define NEXT_PAGE DOWN, 0, RIGHT, 0, ENTER, 0
#define OPEN_PEDALS OPEN_TUNING_BARS, NEXT_PAGE, DOWN, 0
#define OPEN_FEEDBACK OPEN_TUNING_BARS, NEXT_PAGE, ENTER, 0, DOWN, 0
#define OPEN_HOTKEYS DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0
#define HUB_DONE_FROM_HOTKEYS DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0

/* each runs its file's tests, adds their checks and answers their failures */
int controls_plus_tuning_tests(int *checks);
int controls_plus_drawing_tests(int *checks);
int controls_plus_keyboard_tests(int *checks);
int controls_plus_help_tests(int *checks);

#endif
