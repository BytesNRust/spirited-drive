/* The controls screen's port pages (controls_plus.c): capturing a binding, clearing, adding, the tuning rows, Defaults,
 * how the pages are left, and how they are drawn (the clean configuration background, the title and the headers, no
 * panel). Driven through fake ops with a key script and a pad script. */
#include "game/frontend/controls_plus.h"
#include "game/frontend/own_cover.h"
#include "test.h"
#include "game/sys/control_map.h"

#include "game/platform/platform.h"
#include "game/race/input_read.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* port_controls.c reaches the platform's files; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }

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

static int32_t f_key(void *ctx)
{
    Fake *f = ctx;
    if (f->click_at != 0 && f->buttons != NULL) {
        *f->buttons = f->key_next == f->click_at ? 1 : 0;
        if (f->key_next == f->click_at) f->px = f->click_x;
    }
    if (f->key_next >= f->key_count && f->finish) {
        f->quit = 1;
        return 0;
    }
    if (f->move_at != 0 && f->key_next >= f->move_at) f->px = f->px_then;
    const int k = f->key_next < f->key_count ? f->keys[f->key_next++] : ESCAPE;
    if (k > 0xffff) {
        f->held = k == RELEASE ? 0 : k >> 16;
        return 0;
    }
    return k;
}
static int32_t f_key_down(void *ctx, int32_t scancode) { return ((Fake *)ctx)->held == scancode; }
static int32_t f_key_name(void *ctx, int32_t scancode, char *out, size_t size)
{
    (void)ctx;
    snprintf(out, size, "K%02x", scancode);
    return 1;
}

static int32_t f_ticks(void *ctx) { (void)ctx; return 100; }
static int32_t f_zero(void *ctx) { (void)ctx; return 0; }
static void f_void(void *ctx) { (void)ctx; }
static void f_move(void *ctx, int32_t x, int32_t y)
{
    Fake *f = ctx;
    if (f->track_pointer && !f->fixed_pointer) f->px = x, f->py = y;
}
static int32_t f_in_rect(void *ctx, int32_t a, int32_t b, int32_t c, int32_t d)
{
    const Fake *f = ctx;
    if (f->fixed_pointer && f->key_next < f->rest_from) return 0;   /* the mouse comes to rest only after the script has walked there */
    if (f->fixed_pointer && !f->in_page) return 0;   /* a mouse that rests on a page's row is not on the hub's */
    return f->track_pointer && f->px >= a && f->px <= b && f->py >= c && f->py <= d;   /* inclusive, as pointer_state_in_rect */
}
static const uint8_t *f_shape(void *ctx, int32_t bank, const char *tag)
{
    static uint8_t shape[16];
    Fake *f = ctx;
    (void)bank;
    if (strcmp(tag, "bgnd") == 0) f->legacy_bgnd++;
    if (strcmp(tag, "Donl") == 0 || strcmp(tag, "Dond") == 0) f->done_lit = strcmp(tag, "Donl") == 0;
    return shape;
}
static void f_select(void *ctx, int32_t picture) { (void)ctx, (void)picture; }
static void f_blit(void *ctx, const uint8_t *shape) { (void)ctx, (void)shape; }
static int32_t f_picture(void *ctx, int32_t picture) { (void)ctx; return picture; }
static void f_one(void *ctx, int32_t v) { (void)ctx, (void)v; }
static void f_deadline_set(void *ctx, int32_t ticks)
{
    Fake *f = ctx;
    f->expired = f->capture_times_out && ticks == 500;   /* CAPTURE_WAIT */
}
static int32_t f_deadline(void *ctx)
{
    Fake *f = ctx;
    if (f->quit) return 1;   /* the script ended with finish: whatever waits stops waiting */
    if (f->forcing) f->expired = 1;   /* a test push lasts no time here */
    if (f->expired) return 1;
    return f->deadline_calls != 0 && ++f->deadline_next >= f->deadline_calls;
}
static int f_style_now;
static int32_t f_x_now;
static void f_record(Fake *f, int kind, const char *text, int32_t y)
{
    if (f->drawn_count >= 512) return;
    Text *t = &f->drawn[f->drawn_count++];
    snprintf(t->text, sizeof t->text, "%s", text);
    t->kind = kind, t->x = f_x_now, t->y = y, t->style = f_style_now;
    f_x_now = 0;
}
static void f_text(void *ctx, int32_t style, const char *text, int32_t x, int32_t y)
{
    f_x_now = x;
    f_style_now = style;
    if (strcmp(text, "Defaults") == 0) ((Fake *)ctx)->defaults_lit = style == 1;
    f_record(ctx, PLAIN, text, y);
}
static void f_smooth(void *ctx, int32_t style, const char *text, int32_t x, int32_t y)
{
    f_x_now = x;
    f_style_now = style;
    if (strcmp(text, "Defaults") == 0) ((Fake *)ctx)->defaults_lit = style == 1;
    f_record(ctx, SMOOTH, text, y);
}
static void f_note(void *ctx, const char *text, int32_t x, int32_t y)
{
    f_x_now = x;
    f_record(ctx, NOTE, text, y);
}
static void f_title(void *ctx, const char *text, int32_t x, int32_t y)
{
    (void)x;
    f_record(ctx, TITLE, text, y);
}
static void f_header(void *ctx, const char *text, int32_t x, int32_t y, int32_t width)
{
    (void)x, (void)width;
    if (strcmp(text, "Controller") == 0) ((Fake *)ctx)->in_page = 0;
    f_record(ctx, HEADER, text, y);
}
static void f_subtitle(void *ctx, const char *text, int32_t x, int32_t y)
{
    f_x_now = x;
    ((Fake *)ctx)->in_page = 1;
    f_record(ctx, SUBTITLE, text, y);
}
static int char_width = 10;   /* what a letter takes: a test makes the font wide */
static int32_t f_arrow_size(void *ctx, int32_t right, int32_t *w, int32_t *h)
{
    (void)ctx, (void)right;
    *w = 12, *h = 16;
    return 1;
}
static void f_arrow(void *ctx, int32_t right, int32_t lit, int32_t x, int32_t y)
{
    Fake *f = ctx;
    (void)x;
    f->arrow_lit[right != 0] = lit;
    if (f->arrows < 16) f->arrow_y[f->arrows] = y, f->arrow_h[f->arrows++] = 16;
}
static int32_t f_text_width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * char_width; }
static void f_panel(void *ctx, const uint8_t *rgb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t framed)
{
    Fake *f = ctx;
    (void)rgb;
    if (f->panels < 64) f->panel[f->panels].x0 = x0, f->panel[f->panels].y0 = y0, f->panel[f->panels].x1 = x1, f->panel[f->panels].y1 = y1, f->panel[f->panels].style = framed;
    f->panels++;
}
static int32_t f_bgnd(void *ctx, uint8_t pixels[CONTROLS_BGND_W * CONTROLS_BGND_H], uint8_t palette[768])
{
    Fake *f = ctx;
    (void)pixels, (void)palette;
    f->composed++;
    return 1;
}
static int32_t f_bgnd_shape(void *ctx, const uint8_t pixels[CONTROLS_BGND_W * CONTROLS_BGND_H],
                            const uint8_t palette[768])
{
    Fake *f = ctx;
    (void)pixels, (void)palette;
    f->put++;
    if (f->last_frame) f->panels = 0, f->drawn_count = 0;   /* a new frame: the panels and words kept are the last one's (drawn[] is short for a long script) */
    return 1;
}
static void f_fade_in(void *ctx, int32_t first, int32_t count, const uint8_t *rgb) { (void)first, (void)count, (void)rgb; ((Fake *)ctx)->fades_in++; }
static void f_fade_out(void *ctx, int32_t first, int32_t count) { (void)first, (void)count; ((Fake *)ctx)->fades_out++; }
static int32_t f_load(void *ctx, const char *name) { (void)ctx, (void)name; return 7; }
static int32_t f_pad(void *ctx, RawPad *out)
{
    Fake *f = ctx;
    if (f->pads == NULL) return 0;
    if (!f->in_page && !f->hub_pads) {   /* the hub's polling: the pad at rest, so the script stays what the page's capture reads */
        *out = f->pads[0];
        return 1;
    }
    if (f->pad_next == 0 && f->in_page) f->pad_next = 1;   /* the first read of the script was the screen's opening */
    *out = f->pads[f->pad_next < f->pad_count ? f->pad_next++ : f->pad_count - 1];
    return 1;
}
static int32_t f_devices(void *ctx, ControlsDevice *out, int32_t max)
{
    Fake *f = ctx;
    int n = 0;
    for (; n < f->ndevs && n < max; n++) out[n] = f->devs[n];
    return n;
}
static int32_t f_device_raw(void *ctx, int32_t index, RawPad *out)
{
    Fake *f = ctx;
    if (index >= f->ndevs) return 0;
    f->dev_reads++;
    memset(out, 0, sizeof *out);
    out->gamepad = 1, out->buttons = 15, out->axes = 6;
    if (f->dev_moves && index == f->dev_which && f->dev_reads > f->dev_after) *out = f->dev_moved;
    return 1;
}
static void f_choose(void *ctx, const char *guid)
{
    Fake *f = ctx;
    snprintf(f->chose_last, sizeof f->chose_last, "%s", guid);
    f->chose_calls++;
}
/* each device's own controls: told apart by the dead zone, 11 for AA's and 12 for BB's */
static void f_bank(void *ctx, PortControls *io)
{
    const Fake *f = ctx;
    io->deadzone = f->chose_last[0] == 'A' ? 11 : f->chose_last[0] == 'B' ? 12 : 0;
}
static int32_t f_forces(void *ctx, const PortControls *c, int32_t step)
{
    Fake *f = ctx;
    if (f->nforces < 8) f->forces[f->nforces++] = step;
    f->forces_ffb = c->ffb_strength, f->forces_rumble = c->rumble_strength;
    f->forcing = step != 2 && !f->forces_none;
    return !f->forces_none;
}
static void f_save(void *ctx, const PortControls *c) { (void)ctx, (void)c; }
static PortControls f_applied;
static int f_applies, f_folders;
static void f_folder(void *ctx) { (void)ctx; f_folders++; }
static void f_apply(void *ctx, const PortControls *c) { (void)ctx; f_applied = *c, f_applies++; }

static int shown(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i].text, text) == 0) return 1;
    return 0;
}

/* a word drawn in the given way (PLAIN, SMOOTH, HEADER, TITLE) */
static int shown_as(const Fake *f, const char *text, int kind)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (f->drawn[i].kind == kind && strcmp(f->drawn[i].text, text) == 0) return 1;
    return 0;
}

static int y_of_word(const Fake *f, const char *text, int kind)
{
    for (int i = f->drawn_count - 1; i >= 0; i--)
        if (f->drawn[i].kind == kind && strcmp(f->drawn[i].text, text) == 0) return f->drawn[i].y;
    return -1000;
}

static ControlsMenuOps make_ops(Fake *f)
{
    ControlsMenuOps o = {
        .pointer_move_to = f_move, .pointer_in_rect = f_in_rect, .select = f_select, .blit_own = f_blit,
        .shape = f_shape, .picture_shape = f_picture, .select_default = f_void, .flip = f_void,
        .pointer_show = f_void, .deadline_set = f_deadline_set, .sound = f_one, .ticks = f_ticks, .pointer_buttons = f_zero,
        .pointer_activate_if_moved = f_void, .key = f_key, .pointer_click = f_void, .deadline_passed = f_deadline,
        .music = f_void, .pointer_off = f_void, .net_sync = f_void, .fade_in = f_fade_in, .fade_out = f_fade_out,
        .text_styles = f_void, .load_art = f_load, .free = f_one, .ctx = f, .plus_text = f_text,
        .plus_text_width = f_text_width, .plus_panel = f_panel, .plus_save = f_save, .pad_raw = f_pad,
        .plus_bgnd = f_bgnd, .plus_bgnd_shape = f_bgnd_shape, .plus_text_smooth = f_smooth, .plus_title = f_title,
        .plus_header = f_header, .plus_key_down = f_key_down, .plus_key_name = f_key_name,
        .plus_subtitle = f_subtitle, .plus_note = f_note, .plus_devices = f_devices, .plus_choose = f_choose, .plus_device_raw = f_device_raw,
        .plus_arrow_size = f_arrow_size, .plus_arrow = f_arrow, .plus_forces = f_forces, .plus_apply = f_apply, .plus_bank = f_bank, .plus_open_folder = f_folder };
    return o;
}

/* a gamepad at rest, and one with a button, a trigger or the stick pressed */
static RawPad idle(void)
{
    RawPad p;
    memset(&p, 0, sizeof p);
    p.gamepad = 1, p.buttons = 15, p.axes = 6, p.hats = 0;
    return p;
}
static RawPad with_button(int b)
{
    RawPad p = idle();
    p.button[b] = 1;
    return p;
}
static RawPad with_axis(int a, int v)
{
    RawPad p = idle();
    p.axis[a] = (int16_t)v;
    return p;
}

typedef struct Run { int hide_look_back; int restomod; ControlsPageResult result; PortControls port; Fake fake; int three; int finish; } Run;

static void run(Run *r, const int *keys, int key_count, const RawPad *pads, int pad_count)
{
    f_style_now = 0, f_x_now = 0;   /* the non-text kinds keep the last text's style: start each run from none */
    int16_t buttons = 0;
    const int16_t pointer_active = 0, net_off = 1;
    const int32_t screen = 1;
    ControlsPlus plus = { &r->port, r->three, r->hide_look_back, r->restomod };
    int16_t controls[13] = { 0, 0, 0, /* config.dat's keys: Left, Right, Up, Down, A, Z, Space (handbrake), C (camera), H */
                             0x4b00, 0x4d00, 0x4800, 0x5000, 'A', 'Z', ' ', 'C', 'H' };
    const int16_t german = 0;
    const ControlsMenuState st = { .controls = controls, .german = &german, .buttons = &buttons,
                                   .pointer_active = &pointer_active, .net_off = &net_off, .quit = &r->fake.quit,
                                   .screen = &screen, .plus = &plus };
    r->fake.keys = keys, r->fake.key_count = key_count, r->fake.finish = r->finish, r->fake.quit = 0;
    r->fake.pads = pads, r->fake.pad_count = pad_count;
    r->fake.buttons = &buttons;
    const ControlsMenuOps o = make_ops(&r->fake);
    r->result = controls_plus_run(&st, &o, 1);
}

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


/* the live bars: what the game would read from the pad now, as percentages */
static void test_the_input_bars_read_what_the_game_would(void)
{
    PortControls c = port_controls_defaults();
    RawPad rest = idle();
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_STEER), 0);
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_GAS), 0);
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_BRAKE), 0);
    RawPad right = with_axis(0, 32767), left = with_axis(0, -32768);
    CHECK(controls_plus_bar(&c, &right, BAR_STEER) >= 99);
    CHECK(controls_plus_bar(&c, &left, BAR_STEER) <= -99);
    RawPad gas = with_axis(5, 32767), brake = with_axis(4, 32767);
    CHECK(controls_plus_bar(&c, &gas, BAR_GAS) >= 99);
    CHECK_EQ_INT(controls_plus_bar(&c, &gas, BAR_BRAKE), 0);
    CHECK(controls_plus_bar(&c, &brake, BAR_BRAKE) >= 99);
    /* inside the dead zone nothing shows: the bar is the game's reading, not the stick's */
    c.deadzone = 50;
    RawPad nudge = with_axis(0, 3000);
    CHECK_EQ_INT(controls_plus_bar(&c, &nudge, BAR_STEER), 0);
    CHECK_EQ_INT(controls_plus_bar(&c, NULL, BAR_STEER), 0);
}

static void test_tuning_stays_in_range(void)
{
    PortControls c = port_controls_defaults();
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_DEADZONE, -1), 0);   /* 0 is the bottom */
    CHECK_EQ_INT(c.deadzone, 0);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_DEADZONE, 1), 1);
    CHECK_EQ_INT(c.deadzone, 5);
    for (int i = 0; i < 30; i++) controls_plus_tune(&c, TUNE_DEADZONE, 1);
    CHECK_EQ_INT(c.deadzone, 50);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_SENSITIVITY, 1);
    CHECK_EQ_INT(c.sensitivity, 200);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_SENSITIVITY, -1);
    CHECK_EQ_INT(c.sensitivity, 50);
    for (int i = 0; i < 60; i++) controls_plus_tune(&c, TUNE_FORCE, 1);
    CHECK_EQ_INT(c.ffb_strength, 200);                         /* the wheel's gain goes past 100 %, to 200 */
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_RUMBLE, 1);
    CHECK_EQ_INT(c.rumble_strength, 200);                      /* and every effect with it */
    const int effects[] = { TUNE_STEER, TUNE_CENTRING, TUNE_SLIP, TUNE_ROAD, TUNE_IMPACTS, TUNE_WEIGHT };
    for (int e = 0; e < 6; e++)
        for (int i = 0; i < 40; i++) controls_plus_tune(&c, effects[e], 1);
    CHECK(c.ffb_steer == 200 && c.ffb_centring == 200 && c.ffb_slip == 200 && c.ffb_road == 200 && c.ffb_impacts == 200 && c.ffb_weight == 200);
    CHECK_EQ_INT(c.ffb_min, 0);                                /* the minimum force: 0 to 20 %, a step of 1 */
    controls_plus_tune(&c, TUNE_MIN_FORCE, 1); CHECK_EQ_INT(c.ffb_min, 1);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_MIN_FORCE, 1);
    CHECK_EQ_INT(c.ffb_min, 20);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_MIN_FORCE, -1);
    CHECK_EQ_INT(c.ffb_min, 0);
    c.ffb_strength = 25;                                       /* 1 % steps below 20 %, 5 % from there */
    controls_plus_tune(&c, TUNE_FORCE, -1); CHECK_EQ_INT(c.ffb_strength, 20);
    controls_plus_tune(&c, TUNE_FORCE, -1); CHECK_EQ_INT(c.ffb_strength, 19);
    for (int i = 0; i < 30; i++) controls_plus_tune(&c, TUNE_FORCE, -1);
    CHECK_EQ_INT(c.ffb_strength, 0);
    for (int i = 0; i < 20; i++) controls_plus_tune(&c, TUNE_FORCE, 1);
    CHECK_EQ_INT(c.ffb_strength, 20);
    controls_plus_tune(&c, TUNE_FORCE, 1); CHECK_EQ_INT(c.ffb_strength, 25);
    c.ffb_strength = 100;
    char t[16];
    controls_plus_tune_text(&c, TUNE_FORCE, t);
    CHECK(strcmp(t, "100%") == 0);
}

static void test_the_end_stop_row_steps_between_50_and_100(void)
{
    PortControls c = port_controls_defaults();
    char t[16];
    controls_plus_tune_text(&c, TUNE_ENDSTOP, t);
    CHECK(strcmp(t, "100%") == 0);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_ENDSTOP, 1), 0);   /* the top: no step */
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_ENDSTOP, -1);
    CHECK_EQ_INT(c.endstop, 50);
    CHECK_EQ_INT(c.custom, 1);
    PortControls z;   /* zero-initialised: the whole travel, and the first step down is from it */
    memset(&z, 0, sizeof z);
    controls_plus_tune_text(&z, TUNE_ENDSTOP, t);
    CHECK(strcmp(t, "100%") == 0);
    controls_plus_tune(&z, TUNE_ENDSTOP, -1);
    CHECK_EQ_INT(z.endstop, 95);
}

static void test_the_curve_row_cycles_the_named_curves(void)
{
    static const char *const NAME[] = { "Auto", "Linear", "Original", "Soft", "Very soft" };
    PortControls c = port_controls_defaults();
    char t[16];
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_CURVE, -1), 0);   /* the bottom */
    for (int k = 0; k < CURVE_COUNT; k++) {
        controls_plus_tune_text(&c, TUNE_CURVE, t);
        CHECK(strcmp(t, NAME[k]) == 0);
        CHECK_EQ_INT(controls_plus_tune(&c, TUNE_CURVE, 1), k + 1 < CURVE_COUNT);
    }
    PortControls z = port_controls_defaults();
    z.curve = 99;
    controls_plus_tune_text(&z, TUNE_CURVE, t);
    CHECK(strcmp(t, "Auto") == 0);
}

/* W4 (#549): the Wheel rotation row, 180..900 degrees in steps of 10, 360 as it starts; only a wheel is shown it */
static void test_the_wheel_rotation_row_steps_between_180_and_900(void)
{
    PortControls c = port_controls_defaults();
    char t[16];
    controls_plus_tune_text(&c, TUNE_ROTATION, t);
    CHECK(strcmp(t, "360 deg") == 0);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_ROTATION, 1), 1);
    CHECK_EQ_INT(c.wheel_rotation, 370);
    CHECK_EQ_INT(c.custom, 1);
    for (int i = 0; i < 80; i++) controls_plus_tune(&c, TUNE_ROTATION, 1);
    CHECK_EQ_INT(c.wheel_rotation, 900);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_ROTATION, 1), 0);   /* the top: no step */
    for (int i = 0; i < 100; i++) controls_plus_tune(&c, TUNE_ROTATION, -1);
    CHECK_EQ_INT(c.wheel_rotation, 180);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_ROTATION, -1), 0);
    PortControls z;   /* zero-initialised: 360, and the first step is from it */
    memset(&z, 0, sizeof z);
    controls_plus_tune_text(&z, TUNE_ROTATION, t);
    CHECK(strcmp(t, "360 deg") == 0);
    controls_plus_tune(&z, TUNE_ROTATION, -1);
    CHECK_EQ_INT(z.wheel_rotation, 350);
}

static RawPad idle_wheel(void)
{
    RawPad p = idle();
    p.gamepad = 0, p.wheel = 1, p.buttons = 12, p.axes = 4;
    return p;
}

static void test_every_device_sees_the_rotation_row(void)
{
    Run w = { .port = port_controls_defaults() };
    w.finish = 1;
    run(&w, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, RIGHT, 0, LEFT, 0, UP, 0), PADS(idle_wheel()));
    CHECK(shown(&w.fake, "Wheel rotation"));
    CHECK(shown(&w.fake, "End stop"));
    CHECK(shown(&w.fake, "Sensitivity"));
    CHECK_EQ_INT(w.port.wheel_rotation, 380);   /* three steps up and one down, from 360 */
    Run p = { .port = port_controls_defaults() };
    p.finish = 1;
    run(&p, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0), PADS(idle()));
    CHECK(shown(&p.fake, "Wheel rotation"));
    CHECK_EQ_INT(p.port.wheel_rotation, 350);
    Run n = { .port = port_controls_defaults() };
    n.finish = 1;
    run(&n, KEYS(OPEN_TUNING, 0), NULL, 0);
    CHECK(shown(&n.fake, "Wheel rotation"));
}

/* #549: the hub's Device type row, Auto as it starts; a plain joystick forced to Wheel has the wheel's menu rows */
static void test_the_device_type_row(void)
{
    RawPad stick = idle_wheel();
    stick.wheel = 0;
    Run a = { .port = port_controls_defaults() };
    a.finish = 1;
    run(&a, KEYS(ESCAPE), PADS(stick));
    CHECK(shown(&a.fake, "Device type") && shown(&a.fake, "Auto"));
    Run w = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&w, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(stick));   /* Device type: Wheel; then Controller Assignments */
    CHECK_EQ_INT(w.port.device_type, DEVICE_WHEEL);
    CHECK(shown(&w.fake, "Menu accept"));
    Run g = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&g, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, ESCAPE), PADS(idle_wheel()));   /* left from Auto wraps to Gamepad */
    CHECK_EQ_INT(g.port.device_type, DEVICE_GAMEPAD);
}

/* W3 (#549): a wheel's Steering curve row is Linear, Soft or Very soft (Original and Auto, which a saved file may hold, read as Linear); a pad's row keeps its five names */
static void test_a_wheels_curve_row_is_linear_soft_very_soft(void)
{
    Run w = { .port = port_controls_defaults() };   /* Auto from the start: a wheel reads it as Linear */
    w.finish = 1;
    run(&w, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0), PADS(idle_wheel()));
    CHECK(shown(&w.fake, "Linear"));
    CHECK(!shown(&w.fake, "Auto (Linear)"));
    Run s = { .port = port_controls_defaults() };
    s.finish = 1;
    run(&s, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle_wheel()));
    CHECK_EQ_INT(s.port.curve, CURVE_SOFT);
    CHECK(shown(&s.fake, "Soft"));
    Run v = { .port = port_controls_defaults() };
    v.finish = 1;
    run(&v, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, RIGHT, 0), PADS(idle_wheel()));
    CHECK_EQ_INT(v.port.curve, CURVE_VERY_SOFT);   /* the last: no further */
    Run b = { .port = port_controls_defaults() };
    b.finish = 1;
    run(&b, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, LEFT, 0), PADS(idle_wheel()));
    CHECK_EQ_INT(b.port.curve, CURVE_LINEAR);
    Run o = { .port = port_controls_defaults() };   /* a saved Original: shown Linear, one step up is Soft (not Linear to Original) */
    o.port.curve = CURVE_ORIGINAL;
    o.finish = 1;
    run(&o, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0), PADS(idle_wheel()));
    CHECK(shown(&o.fake, "Linear") && !shown(&o.fake, "Original"));
    Run o2 = { .port = port_controls_defaults() };
    o2.port.curve = CURVE_ORIGINAL;
    o2.finish = 1;
    run(&o2, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle_wheel()));
    CHECK_EQ_INT(o2.port.curve, CURVE_SOFT);
    Run p = { .port = port_controls_defaults() };   /* a pad: the five names, as before */
    p.finish = 1;
    run(&p, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle()));
    CHECK_EQ_INT(p.port.curve, CURVE_LINEAR);
}

/* #549: the rotation row is every device's: a pad steps it too (its default, 360, leaves a stick as it was) */
static void test_a_pad_steps_the_rotation(void)
{
    Run p = { .port = port_controls_defaults() };
    run(&p, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, TUNE_PAGE_LEAVE), PADS(idle()));
    CHECK_EQ_INT(p.port.wheel_rotation, 380);
}

static void test_the_speed_sensitivity_row_steps_between_0_and_100(void)
{
    PortControls c = port_controls_defaults();
    char t[16];
    controls_plus_tune_text(&c, TUNE_SPEED, t);
    CHECK(strcmp(t, "0%") == 0);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_SPEED, 1);
    CHECK_EQ_INT(c.speedsteer, 100);
    CHECK_EQ_INT(controls_plus_tune(&c, TUNE_SPEED, 1), 0);
    for (int i = 0; i < 40; i++) controls_plus_tune(&c, TUNE_SPEED, -1);
    CHECK_EQ_INT(c.speedsteer, 0);
}

static void test_enter_captures_a_stick_for_both_ways_of_steering(void)
{
    /* Steer left is the first row: a stick pushed left binds its left half there and the right half to Steer right, over the default stick's */
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_axis(2, -30000)));   /* start, rest, then moved */
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].index, 2);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_POS);                 /* the other half of the same axis */
    CHECK_EQ_INT(r.port.bind[ACT_STEER_RIGHT][0].index, 2);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_RIGHT][1].index, 14);                          /* the d-pad stays */
    CHECK_EQ_INT(r.port.bind[ACT_STEER][0].kind, SRC_NONE);                           /* no whole axis any more */
    /* pushed the other way, Steer left takes that half (the stick set up backwards) and the mirror follows */
    Run b = { .port = port_controls_defaults() };
    b.finish = 1;
    run(&b, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_axis(2, 30000)));
    CHECK_EQ_INT(b.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(b.port.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_NEG);
    /* Steer right on its own: the second row captures the half its stick is pushed and mirrors it to Steer left */
    Run c = { .port = port_controls_defaults() };
    c.finish = 1;
    run(&c, KEYS(OPEN_BUTTONS, DOWN, 0, ENTER, 0, 0), PADS(idle(), idle(), with_axis(2, 30000)));
    CHECK_EQ_INT(c.port.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(c.port.bind[ACT_STEER_RIGHT][0].index, 2);
    CHECK_EQ_INT(c.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(c.port.bind[ACT_STEER_LEFT][0].index, 2);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    CHECK(shown(&r.fake, "Press a button or move an axis..."));
}

/* the long prompt must not run into the label: with a wide font the steering's (Analog steering) asks for the shorter one */
static void test_the_prompt_gives_way_to_a_long_label(void)
{
    char_width = 18;
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_axis(2, 30000)));
    char_width = 10;
    CHECK(shown(&r.fake, "Press a button or axis..."));
    CHECK(!shown(&r.fake, "Press a button or move an axis..."));
}

static void test_escape_in_a_capture_assigns_nothing(void)
{
    Run r = { .port = port_controls_defaults() };
    const PortControls before = r.port;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, ESCAPE, 0), PADS(idle(), idle(), with_button(4)));
    CHECK(memcmp(&r.port, &before, sizeof before) == 0);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);   /* the second Escape, the page's */
}

static void test_nothing_for_a_while_assigns_nothing(void)
{
    Run r = { .port = port_controls_defaults() };
    const PortControls before = r.port;
    r.fake.deadline_calls = 11;   /* the hub's six keys, then the capture's five */
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0, 0, 0), PADS(idle()));
    CHECK(memcmp(&r.port, &before, sizeof before) == 0);
}

static void test_a_held_button_is_not_a_press(void)
{
    Run r = { .port = port_controls_defaults() };
    const PortControls before = r.port;
    r.fake.deadline_calls = 10;
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0, 0), PADS(with_button(4)));   /* already down when the capture began */
    CHECK(memcmp(&r.port, &before, sizeof before) == 0);
}

static void test_no_pad_waits_and_says_so(void)
{
    Run r = { .port = port_controls_defaults() };
    const PortControls before = r.port;
    r.fake.deadline_calls = 13;
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0), NULL, 0);
    CHECK(memcmp(&r.port, &before, sizeof before) == 0);
    CHECK(shown(&r.fake, "No controller found"));
}

static void test_a_source_moves_from_the_action_that_had_it(void)
{
    Run r = { .port = port_controls_defaults() };   /* gas is axis 5+ */
    /* down to Brake (row 3), capture the right trigger there */
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0),
        PADS(idle(), idle(), with_axis(5, 32000)));
    CHECK_EQ_INT(r.port.bind[ACT_BRAKE][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(r.port.bind[ACT_BRAKE][0].index, 5);
    CHECK_EQ_INT(r.port.bind[ACT_GAS][0].kind, SRC_AXIS_POS);   /* swapped: gas gets the left trigger Brake gave up */
    CHECK_EQ_INT(r.port.bind[ACT_GAS][0].index, 4);
}

static void test_enter_replaces_and_insert_adds(void)
{
    Run r = { .port = port_controls_defaults() };
    r.port.bind[ACT_STEER_LEFT][1] = (ControlSource){ SRC_BUTTON, 7, 0, 0 };
    /* Steer left is row 0: Enter replaces both with button 4 */
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_button(4)));
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].index, 4);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][1].kind, SRC_NONE);
    Run s = { .port = port_controls_defaults() };
    s.finish = 1;
    run(&s, KEYS(OPEN_BUTTONS, INSERT, 0, 0), PADS(idle(), idle(), with_button(4)));
    CHECK_EQ_INT(s.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);   /* the stick's half stays */
    CHECK_EQ_INT(s.port.bind[ACT_STEER_LEFT][1].index, 4);              /* the d-pad's slot is taken by the new one: the second source */
}

static void test_an_edit_makes_the_pad_custom(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle(), idle(), with_button(4)));
    CHECK_EQ_INT(r.port.custom, 1);
    Run d = { .port = port_controls_defaults() };
    d.finish = 1;
    run(&d, KEYS(OPEN_BUTTONS, DELETE, 0), PADS(idle()));
    CHECK_EQ_INT(d.port.custom, 1);
    Run t = { .port = port_controls_defaults() };
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING, RIGHT, 0), PADS(idle()));
    CHECK_EQ_INT(t.port.custom, 1);
    Run u = { .port = port_controls_defaults() };
    run(&u, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(u.port.custom, 0);   /* nothing touched */
}

static void test_delete_clears(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, DELETE, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].kind, SRC_NONE);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_RIGHT][0].kind, SRC_AXIS_POS);   /* the others stay */
}

/* the pages are drawn over the clean configuration background, with the title and the group headers as the other
 * configuration screens draw theirs: no black panel and no red frame, and no key hint under the rows */
static void test_no_panel_and_no_key_hint(void)
{
    Run r = { .port = port_controls_defaults() };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(r.fake.panels, 0);
    CHECK(!shown(&r.fake, "Enter: set   Insert: add   Delete: clear"));
    /* room under each separator of the hub */
    CHECK_EQ_INT(y_of_word(&r.fake, "Assignments", SMOOTH) > 0, 1);
    CHECK_EQ_INT(y_of_word(&r.fake, "Device", SMOOTH) - y_of_word(&r.fake, "Controller", HEADER), 21);
}

static int panels_of(const Fake *f, int style)
{
    int n = 0;
    for (int i = 0; i < f->panels && i < 64; i++) n += f->panel[i].style == style;
    return n;
}

/* with no pad to read, the bars are drawn as they are with one at rest: empty, no red fill, no focus frame */
static void test_the_bars_are_drawn_empty_without_a_pad(void)
{
    for (int pedals = 0; pedals < 2; pedals++) {
        Run with = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
        Run without = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
        with.finish = without.finish = 1;
        if (pedals) {
            run(&with, KEYS(OPEN_PEDALS, 0), PADS(idle()));
            run(&without, KEYS(OPEN_TUNING_BARS, UP, 0, RIGHT, 0, ENTER, 0), NULL, 0);
            CHECK(shown(&without.fake, "Throttle"));
            CHECK(shown(&without.fake, "Brake"));
        } else {
            run(&with, KEYS(OPEN_TUNING, 0), PADS(idle()));
            run(&without, KEYS(OPEN_TUNING, 0), NULL, 0);
            CHECK(shown(&without.fake, "Steering"));
        }
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_SLIDER), 1 + pedals);
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_SLIDER), panels_of(&with.fake, PANEL_SLIDER));
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_OUTLINE), 1 + pedals);
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_MARK), panels_of(&with.fake, PANEL_MARK));
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_FILL), 0);
        CHECK_EQ_INT(panels_of(&without.fake, PANEL_FOCUS), 0);
    }
}

/* the tuning page shows a slider for each bar (as tall as the Audio screen's), with its ends, steering's centre marked, and a solid fill over it where the pad is
 * moved (a darkened fill could not be seen on the dark track) */
static void test_the_tuning_page_draws_the_bars_with_a_pad(void)
{
    Run r = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, 0), PADS(idle()));
    CHECK_EQ_INT(panels_of(&r.fake, PANEL_SLIDER), 1);
    CHECK_EQ_INT(panels_of(&r.fake, PANEL_FILL), 0);   /* nothing is pressed */
    CHECK_EQ_INT(panels_of(&r.fake, PANEL_MARK), 1);   /* steering's centre */
    CHECK(shown(&r.fake, "Steering"));
    for (int i = 0; i < r.fake.panels && i < 64; i++)
        if (r.fake.panel[i].style == PANEL_SLIDER) CHECK(r.fake.panel[i].y1 - r.fake.panel[i].y0 >= 22 && r.fake.panel[i].y1 <= 440);
    Run m = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    m.finish = 1;
    run(&m, KEYS(OPEN_PEDALS, 0, 0), PADS(idle(), with_axis(5, 32767)));
    int full = 0;
    for (int i = 0; i < m.fake.panels && i < 64; i++)
        if (m.fake.panel[i].style == PANEL_FILL) full = m.fake.panel[i].x1 - m.fake.panel[i].x0;
    CHECK(full >= 270);   /* the throttle's fill, the whole inside of the 290 wide slider */
}

/* Controller tuning is three pages with the page number between Done and Cancel */
static void test_the_tuning_has_three_pages(void)
{
    Run a = { .port = port_controls_defaults() };
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING, 0), PADS(idle()));
    CHECK(shown(&a.fake, "Speed sensitivity (gamepad)"));
    CHECK(shown(&a.fake, "Steering curve"));
    CHECK(shown(&a.fake, "Auto (Original)"));
    CHECK(!shown(&a.fake, "Gas dead zone"));
    Run b = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    b.finish = 1;
    run(&b, KEYS(OPEN_PEDALS, 0), PADS(idle()));
    CHECK(shown(&b.fake, "Gas dead zone"));
    CHECK(shown(&b.fake, "Brake end stop"));
    CHECK_EQ_INT(panels_of(&b.fake, PANEL_SLIDER), 2);
    Run c = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    c.finish = 1;
    run(&c, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&c.fake, "Force feedback"));
    CHECK(shown(&c.fake, "Test"));
    CHECK(!shown(&c.fake, "Test feedback"));
    CHECK_EQ_INT(panels_of(&c.fake, PANEL_TRACK), 0);
    Run d = { .port = port_controls_defaults() };
    d.finish = 1;
    run(&d, KEYS(OPEN_TUNING_BARS, NEXT_PAGE, ENTER, 0, ENTER, 0, 0), PADS(idle()));   /* round again */
    CHECK(shown(&d.fake, "Steering curve"));
}

/* one visit: Cancel puts back what any of the three pages changed, Done keeps it */
static void test_the_three_tuning_pages_are_one_visit(void)
{
    Run a = { .port = port_controls_defaults() };
    run(&a, KEYS(OPEN_PEDALS, RIGHT, 0, UP, 0, RIGHT, 0, ENTER, 0, DOWN, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(a.port.pedal[PEDAL_GAS].deadzone, 5);
    CHECK_EQ_INT(a.port.ffb_strength, 25);
    Run b = { .port = port_controls_defaults() };
    run(&b, KEYS(OPEN_PEDALS, RIGHT, 0, UP, 0, RIGHT, 0, RIGHT, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* Up is Done, Right the page number, Right Cancel */
    CHECK_EQ_INT(b.port.pedal[PEDAL_GAS].deadzone, 0);
}

/* the page opens on its bars, the test area: a gamepad's stick moves the bar and nothing else; the D-pad leaves it */
static void test_the_stick_moves_nothing_on_the_bars(void)
{
    Run a = { .port = port_controls_defaults() };
    run(&a, KEYS(OPEN_TUNING_BARS, DOWN, 0, RIGHT, 0, ESCAPE, 0, HUB_DONE_FROM_TUNING), PADS(idle(), with_axis(0, 32767)));
    CHECK_EQ_INT(a.port.deadzone, 0);   /* the stick's Down stayed on the bar: its Right changed no row */
}

/* a feedback row's Enter tries that row's effect alone, at the value on the screen; the value stays */
static void try_row(Run *a, int row, RawPad pad)
{
    int keys[64] = { OPEN_FEEDBACK };
    const int open = (int)(sizeof((const int[]){ OPEN_FEEDBACK }) / sizeof(int));
    int n = open;
    for (int i = 0; i < row; i++) keys[n++] = DOWN, keys[n++] = 0;
    keys[n++] = ENTER, keys[n++] = 0, keys[n++] = 0;
    a->finish = 1;
    run(a, keys, n, &pad, 1);
}

static void test_each_feedback_row_tries_its_own_effect(void)
{
    RawPad wheel = idle();
    wheel.wheel = 1;
    /* the steps (drive_joy_forces_test's), ending with 2: Force and Steering push both ways; -1: nothing to try on that device */
    static const int WHEEL[8][3] = { { 0, 1, 2 }, { 0, 1, 2 }, { 3, 2, -1 }, { 4, 2, -1 }, { 5, 2, -1 }, { 6, 2, -1 }, { -1, -1, -1 }, { 7, 2, -1 } };
    static const int PAD[8][3] = { { 0, 1, 2 }, { -1, -1, -1 }, { -1, -1, -1 }, { -1, -1, -1 }, { 5, 2, -1 }, { 6, 2, -1 }, { 0, 1, 2 }, { -1, -1, -1 } };   /* Road effects shakes a pad too */
    for (int dev = 0; dev < 2; dev++)
        for (int row = 0; row < 8; row++) {
            const int (*want)[3] = dev == 0 ? WHEEL : PAD;
            Run a = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };   /* drawn[] is short for a long script */
            try_row(&a, row, dev == 0 ? wheel : idle());
            int count = 0;
            while (count < 3 && want[row][count] >= 0) count++;
            CHECK_EQ_INT(a.fake.nforces, count);
            for (int i = 0; i < count && i < a.fake.nforces; i++) CHECK_EQ_INT(a.fake.forces[i], want[row][i]);
            CHECK_EQ_INT(shown(&a.fake, "Wheel only"), dev == 1 && count == 0);
            CHECK_EQ_INT(shown(&a.fake, "Gamepad only"), dev == 0 && count == 0);
            const PortControls d = port_controls_defaults();
            CHECK(a.port.ffb_strength == d.ffb_strength && a.port.ffb_slip == d.ffb_slip && a.port.ffb_impacts == d.ffb_impacts);
        }
}

static void test_the_feedback_test_uses_the_screen_s_value(void)
{
    Run a = { .port = port_controls_defaults() };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, RIGHT, 0, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(a.fake.nforces, 3);
    CHECK_EQ_INT(a.fake.forces_ffb, 35);
    CHECK(!shown(&a.fake, "Not supported"));
    Run b = { .port = port_controls_defaults() };
    b.finish = 1;
    b.fake.forces_none = 1;
    run(&b, KEYS(OPEN_FEEDBACK, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(b.fake.nforces, 1);
    CHECK(shown(&b.fake, "Not supported"));
}

/* the mouse: a click on "Test" tries the row, a click elsewhere on it steps its value */
static void test_the_mouse_tries_a_row_on_its_test_word(void)
{
    const int open = (int)(sizeof((const int[]){ OPEN_FEEDBACK }) / sizeof(int));
    Run a = { .port = port_controls_defaults(), .fake = { .track_pointer = 1, .click_at = open, .click_x = 480 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, 0, 0, 0), PADS(idle()));
    CHECK_EQ_INT(a.fake.nforces, 3);
    CHECK_EQ_INT(a.port.ffb_strength, port_controls_defaults().ffb_strength);
    Run b = { .port = port_controls_defaults(), .fake = { .track_pointer = 1, .click_at = open, .click_x = 100 } };
    b.finish = 1;
    run(&b, KEYS(OPEN_FEEDBACK, 0, 0, 0), PADS(idle()));
    CHECK_EQ_INT(b.fake.nforces, 0);
    CHECK_EQ_INT(b.port.ffb_strength, port_controls_defaults().ffb_strength + 5);
}

enum { VALUES_END = 600 };   /* VALUE_RIGHT */
/* the wheel's name as the game sees it, under the title, on the three tuning pages; a long one is cut */
static const Text *drawn_text(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i].text, text) == 0) return &f->drawn[i];
    return NULL;
}

static void test_the_tuning_pages_name_the_device_under_the_title(void)
{
    static const int PAGES_KEYS[3][40] = { { OPEN_TUNING, 0 }, { OPEN_PEDALS, 0 }, { OPEN_FEEDBACK, 0 } };
    static const int COUNT[3] = { sizeof((const int[]){ OPEN_TUNING, 0 }) / sizeof(int), sizeof((const int[]){ OPEN_PEDALS, 0 }) / sizeof(int), sizeof((const int[]){ OPEN_FEEDBACK, 0 }) / sizeof(int) };
    static const char *const HEADER_OF[3] = { "Steering", "Pedals", "Feedback" };
    for (int page = 0; page < 3; page++) {
        Run a = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
        a.fake.ndevs = 1;
        a.fake.devs[0].in_use = 1;
        snprintf(a.fake.devs[0].name, sizeof a.fake.devs[0].name, "Logitech Driving Force Pro");
        a.finish = 1;
        const RawPad pad = idle();
        run(&a, PAGES_KEYS[page], COUNT[page], &pad, 1);
        const Text *const name = drawn_text(&a.fake, "Game controller: Logitech Driving Force Pro");
        const Text *const header = drawn_text(&a.fake, HEADER_OF[page]);
        CHECK(name != NULL && header != NULL);
        if (name != NULL && header != NULL) {
            CHECK_EQ_INT(name->kind, NOTE);           /* the small shaded letters */
            CHECK_EQ_INT(name->x, 8);                 /* the title's left edge */
            CHECK(name->y >= 84);                     /* air under the title's letters (to y 83) */
            CHECK(header->y >= name->y + 22);         /* and before the section's separator */
        }
        CHECK(!shown_as(&a.fake, "Game controller", SUBTITLE));   /* the label is on the name's line */
    }
    Run b = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
    b.fake.ndevs = 1;
    b.fake.devs[0].in_use = 1;
    snprintf(b.fake.devs[0].name, sizeof b.fake.devs[0].name, "Logitech G923 Racing Wheel for PlayStation and PC");
    b.finish = 1;
    run(&b, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&b.fake, "Game controller: Logitech G923 Racing Wheel for PlayStation and PC"));   /* small: it fits whole */
    Run c = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
    c.fake.ndevs = 1;
    c.fake.devs[0].in_use = 1;
    snprintf(c.fake.devs[0].name, sizeof c.fake.devs[0].name, "A wheel whose maker put far too many words into the name of the device here");
    c.finish = 1;
    char_width = 14;
    run(&c, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    const Text *cut = NULL;
    for (int i = 0; i < c.fake.drawn_count; i++)
        if (strncmp(c.fake.drawn[i].text, "Game controller: A wheel", 24) == 0) cut = &c.fake.drawn[i];
    CHECK(cut != NULL);
    if (cut != NULL) {   /* cut with "...", inside the rows' right edge at the note's three fifths */
        const size_t n = strlen(cut->text);
        CHECK(n > 16 && strcmp(cut->text + n - 3, "...") == 0);
        CHECK(8 + f_text_width(NULL, cut->text) * 3 / 5 <= 600);
    }
    char_width = 10;
}

/* each row: the percentage first, its "Test" to the right of it; the values' column and the words stay apart and on screen */
static void test_the_test_word_follows_the_values(void)
{
    Run a = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
    a.finish = 1;
    a.port.ffb_road = 200;
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    int words = 0;
    for (int i = 0; i < a.fake.drawn_count; i++) {
        if (strcmp(a.fake.drawn[i].text, "Test") != 0) continue;
        words++;
        CHECK(a.fake.drawn[i].x + 4 * 10 <= VALUES_END);
        for (int k = 0; k < a.fake.drawn_count; k++) {
            const Text *const t = &a.fake.drawn[k];
            if (t->y == a.fake.drawn[i].y && strchr(t->text, '%') != NULL) CHECK(t->x + (int32_t)strlen(t->text) * 10 < a.fake.drawn[i].x);
        }
    }
    CHECK_EQ_INT(words, 8);
    CHECK(shown(&a.fake, "Weight when slow"));
    CHECK(shown(&a.fake, "Minimum force"));
}

/* Defaults apart from the settings, a blank row below them; no Copy settings: a device's file is what is shared */
static void test_defaults_is_its_own_block(void)
{
    Run a = { .port = port_controls_defaults(), .three = 1, .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    const Text *const last = drawn_text(&a.fake, "Minimum force"), *const defaults = drawn_text(&a.fake, "Defaults");
    CHECK(last != NULL && defaults != NULL);
    if (last == NULL || defaults == NULL) return;
    CHECK(!shown(&a.fake, "Copy settings"));
    CHECK(defaults->y - last->y >= 2 * 22);
    CHECK(defaults->y + 21 <= 430);
}

/* after the test the screen stays: its pushes' deadline is not the screen's idle one */
static void test_the_screen_stays_after_the_feedback_test(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, ENTER, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, 0), PADS(idle()));
    CHECK_EQ_INT(a.fake.nforces, 3);
    CHECK_EQ_INT(a.port.ffb_impacts, port_controls_defaults().ffb_impacts - 5);
}

/* the same when a capture waited in vain */
static void test_the_screen_stays_after_a_capture_timed_out(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .capture_times_out = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_KEYBOARD, ENTER, 0, DOWN, 0, DOWN, 0), PADS(idle()));
    CHECK(a.fake.key_next >= 8);   /* the screen read the keys after the capture */
}

/* Enter on the page indicator, the pointer parked where the keys leave it, goes to the next page; a mouse on the left triangle goes back */
static void test_the_page_indicator_advances(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .track_pointer = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING_BARS, NEXT_PAGE, 0), PADS(idle()));
    CHECK(shown(&a.fake, "Gas dead zone"));
    const int walked = (int)(sizeof((const int[]){ OPEN_TUNING_BARS }) / sizeof(int));
    for (int side = 0; side < 2; side++) {
        Run m = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .track_pointer = 1, .fixed_pointer = 1, .rest_from = walked, .px = side ? 345 : 290, .py = 450 } };
        m.finish = 1;
        run(&m, KEYS(OPEN_TUNING_BARS, ENTER, 0, 0), PADS(idle()));
        CHECK(shown(&m.fake, side ? "Gas dead zone" : "Force feedback"));
    }
}

/* the mouse going from one triangle of the page indicator to the other lights the one it is on: the row stays, the picture does not */
static void test_each_page_triangle_lights_under_the_mouse(void)
{
    const int walked = (int)(sizeof((const int[]){ OPEN_TUNING_BARS }) / sizeof(int));
    for (int from = 0; from < 2; from++) {
        Run m = { .port = port_controls_defaults(), .fake = { .track_pointer = 1, .fixed_pointer = 1, .rest_from = walked, .px = from ? 345 : 290, .py = 450,
                                                             .move_at = walked + 2, .px_then = from ? 290 : 345 } };
        m.finish = 1;
        run(&m, KEYS(OPEN_TUNING_BARS, 0, 0, 0, 0, 0), PADS(idle()));
        CHECK_EQ_INT(m.fake.arrow_lit[from ? 0 : 1], 1);
        CHECK_EQ_INT(m.fake.arrow_lit[from ? 1 : 0], 0);
    }
}

/* the end stop keeps at least 10 above the dead zone: a dead zone at the end stop is on or off */
static void test_the_end_stop_stays_above_the_dead_zone(void)
{
    static const struct { int dead, end; } PAIR[] = { { TUNE_DEADZONE, TUNE_ENDSTOP }, { TUNE_GAS_DEADZONE, TUNE_GAS_ENDSTOP }, { TUNE_BRAKE_DEADZONE, TUNE_BRAKE_ENDSTOP } };
    for (int k = 0; k < 3; k++) {
        PortControls c = port_controls_defaults();
        int *dead = k == 0 ? &c.deadzone : &c.pedal[k - 1].deadzone, *end = k == 0 ? &c.endstop : &c.pedal[k - 1].endstop;
        for (int i = 0; i < 20; i++) controls_plus_tune(&c, PAIR[k].dead, 1);
        for (int i = 0; i < 20; i++) controls_plus_tune(&c, PAIR[k].end, -1);
        CHECK_EQ_INT(*dead, 50);
        CHECK_EQ_INT(*end, 60);
        *dead = 0, *end = 50;
        for (int i = 0; i < 20; i++) controls_plus_tune(&c, PAIR[k].dead, 1);
        CHECK_EQ_INT(*dead, 40);
    }
    Run a = { .port = port_controls_defaults() };   /* Enter on the end stop wraps to its floor */
    a.port.deadzone = 50;
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(a.port.endstop, 60);
}

/* the bars show the pedal's or stick's own travel, the dead zone shaded and the end stop marked, with what the game reads in words */
static void test_the_bars_show_travel_dead_zone_and_end_stop(void)
{
    PortControls c = port_controls_defaults();
    c.deadzone = 20, c.endstop = 50, c.curve = CURVE_SOFT;
    RawPad half = with_axis(0, 16384);
    CHECK_EQ_INT(controls_plus_travel(&c, &half, BAR_STEER), 50);
    CHECK(controls_plus_bar(&c, &half, BAR_STEER) != 50);
    Run a = { .port = c, .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING, 0, 0), PADS(idle(), half));
    CHECK_EQ_INT(panels_of(&a.fake, PANEL_DEAD), 1);
    CHECK_EQ_INT(panels_of(&a.fake, PANEL_MARK), 3);   /* the centre and an end stop each way */
    char game[16];
    snprintf(game, sizeof game, "%d%%", controls_plus_bar(&c, &half, BAR_STEER));
    CHECK(shown(&a.fake, game));
    for (int i = 0; i < a.fake.drawn_count; i++) CHECK(strstr(a.fake.drawn[i].text, "game:") == NULL);
}

/* the steering reads -100 at full left, 0 at the centre and 100 at full right */
static void test_full_lock_reads_one_hundred(void)
{
    PortControls c = port_controls_defaults();
    RawPad right = with_axis(0, 32767), left = with_axis(0, -32768), rest = idle();
    CHECK_EQ_INT(controls_plus_bar(&c, &right, BAR_STEER), 100);
    CHECK_EQ_INT(controls_plus_travel(&c, &right, BAR_STEER), 100);
    CHECK_EQ_INT(controls_plus_bar(&c, &left, BAR_STEER), -100);
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_STEER), 0);
    RawPad pressed = with_axis(5, 32767);
    CHECK_EQ_INT(controls_plus_bar(&c, &pressed, BAR_GAS), 100);   /* a trigger to the floor */
    CHECK_EQ_INT(controls_plus_bar(&c, &rest, BAR_GAS), 0);
}

/* how far right of its left end (from its centre for the steering) the red fill of a tuning page's one moved slider goes, -1 with no fill */
static int filled_to(const PortControls *c, const char *keys_page, RawPad moved, int from_centre)
{
    Run a = { .port = *c, .fake = { .last_frame = 1 } };
    a.finish = 1;
    if (keys_page == NULL) run(&a, KEYS(OPEN_TUNING, 0, 0), PADS(idle(), moved));
    else run(&a, KEYS(OPEN_PEDALS, 0, 0), PADS(idle(), moved));
    int x0 = -1, x1 = -1, fill = -1;
    for (int i = 0; i < a.fake.panels && i < 64; i++) {
        if (a.fake.panel[i].style == PANEL_SLIDER && x0 < 0) x0 = a.fake.panel[i].x0, x1 = a.fake.panel[i].x1;
        if (a.fake.panel[i].style == PANEL_FILL) fill = i;
    }
    if (fill < 0 || x0 < 0) return -1;
    const int from = from_centre ? (x0 + x1) / 2 : x0, span = from_centre ? (x1 - x0) / 2 : x1 - x0;
    return (a.fake.panel[fill].x1 - from) * 100 / span;   /* percent of the slider */
}

/* the fill follows the pad inside the dead zone, then what the game gets between the dead zone and the end stop, where it stops */
/* the fill follows the pad inside the dead zone, then is what the game gets laid between the dead zone and the end stop */
static void test_the_fill_moves_as_configured_and_stops_at_the_end_stop(void)
{
    PortControls c = port_controls_defaults();
    c.deadzone = 20, c.endstop = 80, c.curve = CURVE_ORIGINAL;
    c.pedal[PEDAL_GAS].deadzone = 20, c.pedal[PEDAL_GAS].endstop = 80;
    CHECK(abs(filled_to(&c, NULL, with_axis(0, 32767), 1) - 80) <= 1);
    CHECK(abs(filled_to(&c, NULL, with_axis(0, 3277), 1) - 10) <= 1);   /* a drift: seen, inside the dead zone */
    CHECK(abs(filled_to(&c, "pedals", with_axis(5, 32767), 0) - 80) <= 1);
    c.sensitivity = 200;
    CHECK(abs(filled_to(&c, NULL, with_axis(0, 16384), 1) - 80) <= 1);   /* half a push is full steer: at the stop */
    for (int sens = 50; sens <= 200; sens += 75)   /* a full push ends on the end stop's mark, whatever the sensitivity and curve */
        for (int curve = CURVE_LINEAR; curve <= CURVE_VERY_SOFT; curve++) {
            c.sensitivity = sens, c.curve = curve;
            CHECK(abs(filled_to(&c, NULL, with_axis(0, 32767), 1) - 80) <= 1);
        }
    c.sensitivity = 100, c.curve = CURVE_ORIGINAL;   /* a part push moves with them */
    const int plain = filled_to(&c, NULL, with_axis(0, 16384), 1);
    c.sensitivity = 50;
    CHECK(filled_to(&c, NULL, with_axis(0, 16384), 1) < plain);
    c.sensitivity = 100, c.curve = CURVE_VERY_SOFT;
    CHECK(filled_to(&c, NULL, with_axis(0, 16384), 1) < plain);
}

/* the two pedals are apart */
static void test_the_pedal_sliders_do_not_touch(void)
{
    Run b = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    b.finish = 1;
    run(&b, KEYS(OPEN_PEDALS, 0), PADS(idle()));
    int frame[2] = { -1, -1 }, n = 0;
    for (int i = 0; i < b.fake.panels && i < 64; i++)
        if (b.fake.panel[i].style == PANEL_OUTLINE && n < 2) frame[n++] = i;
    CHECK_EQ_INT(n, 2);
    if (n == 2) CHECK(b.fake.panel[frame[1]].y0 - b.fake.panel[frame[0]].y1 >= 6);
}

/* each pedal has its own focus: Up from the first row goes to Done, to the brake, then to the throttle */
static void test_each_pedal_slider_has_its_own_focus(void)
{
    int lit_y[2] = { 0, 0 };
    for (int k = 0; k < 2; k++) {
        Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
        a.finish = 1;
        if (k == 0) run(&a, KEYS(OPEN_PEDALS, UP, 0, UP, 0, UP, 0), PADS(idle()));
        else run(&a, KEYS(OPEN_PEDALS, UP, 0, UP, 0), PADS(idle()));
        CHECK_EQ_INT(panels_of(&a.fake, PANEL_FOCUS), 1);
        CHECK_EQ_INT(panels_of(&a.fake, PANEL_OUTLINE), 1);
        for (int i = 0; i < a.fake.panels && i < 64; i++)
            if (a.fake.panel[i].style == PANEL_FOCUS) lit_y[k] = a.fake.panel[i].y0;
    }
    CHECK(lit_y[0] < lit_y[1]);   /* the throttle's is above the brake's */
}

static const Text *drawn_as(const Fake *f, const char *text);

/* the mouse over a pedal's slider gives it the focus, at its top edge and at its bottom one; the pointer the keys park on the bars is on the first */
static void test_the_mouse_reaches_each_pedal_slider(void)
{
    int top[2] = { 0, 0 }, sliders = 0;
    Run look = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .track_pointer = 1 } };
    look.finish = 1;
    run(&look, KEYS(OPEN_PEDALS, UP, 0, UP, 0, UP, 0), PADS(idle()));
    for (int i = 0; i < look.fake.panels && i < 64; i++)
        if (look.fake.panel[i].style == PANEL_SLIDER && sliders < 2) top[sliders++] = look.fake.panel[i].y0;
    CHECK_EQ_INT(sliders, 2);
    CHECK(look.fake.py >= top[0] && look.fake.py < top[0] + 22);
    for (int k = 0; k < 2; k++)
        for (int edge = 0; edge < 2; edge++) {
            const int walked = (int)(sizeof((const int[]){ OPEN_PEDALS }) / sizeof(int));
            Run m = { .port = port_controls_defaults(), .fake = { .last_frame = 1, .track_pointer = 1, .fixed_pointer = 1, .px = 200, .rest_from = walked } };
            m.fake.py = top[k] + (edge ? 21 : 0);
            m.finish = 1;
            run(&m, KEYS(OPEN_PEDALS, 0, 0, 0, 0), PADS(idle()));
            int lit = -1;
            for (int i = 0; i < m.fake.panels && i < 64; i++)
                if (m.fake.panel[i].style == PANEL_FOCUS) lit = m.fake.panel[i].y0;
            CHECK_EQ_INT(lit, top[k] - 8);
        }
}

/* the input test is a group of its own, well under Defaults; each slider has the Audio screen's outline around it, yellow while it has the focus,
 * and its fill is as tall as its track */
static void test_the_input_test_looks_like_the_audio_sliders(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_TUNING_BARS, 0, 0), PADS(idle(), with_axis(0, 32767)));
    CHECK_EQ_INT(panels_of(&a.fake, PANEL_FOCUS), 1);
    CHECK_EQ_INT(panels_of(&a.fake, PANEL_OUTLINE), 0);
    int track = -1, fill = -1, outline = -1;
    for (int i = 0; i < a.fake.panels && i < 64; i++) {
        if (a.fake.panel[i].style == PANEL_SLIDER) track = i;   /* a plain shade, the fill's own size */
        if (a.fake.panel[i].style == PANEL_FILL) fill = i;
        if (a.fake.panel[i].style == PANEL_FOCUS) outline = i;
    }
    CHECK(track >= 0 && fill >= 0 && outline >= 0);
    if (track >= 0 && fill >= 0 && outline >= 0) {
        CHECK_EQ_INT(a.fake.panel[fill].y0, a.fake.panel[track].y0);
        CHECK_EQ_INT(a.fake.panel[fill].y1, a.fake.panel[track].y1);
        CHECK(a.fake.panel[track].y0 - a.fake.panel[outline].y0 >= 4 && a.fake.panel[outline].y1 - a.fake.panel[track].y1 >= 4);
    }
    const Text *const defaults = drawn_as(&a.fake, "Defaults");
    const Text *header = NULL;
    for (int i = 0; i < a.fake.drawn_count; i++)
        if (strcmp(a.fake.drawn[i].text, "Input test: D-pad leaves") == 0) header = &a.fake.drawn[i];
    CHECK(defaults != NULL && header != NULL);
    if (defaults != NULL && header != NULL) CHECK(header->y - defaults->y >= 34);
    Run b = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    b.finish = 1;
    run(&b, KEYS(OPEN_PEDALS, 0), PADS(idle()));
    CHECK_EQ_INT(panels_of(&b.fake, PANEL_OUTLINE), 2);
    CHECK_EQ_INT(panels_of(&b.fake, PANEL_FOCUS), 0);
    CHECK(shown(&b.fake, "Input test"));
    for (int i = 0; i < b.fake.panels && i < 64; i++) CHECK(b.fake.panel[i].y1 <= 432);   /* above the page number */
}

static void test_the_clean_background_and_the_title(void)
{
    Run r = { .port = port_controls_defaults() };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(r.fake.composed, 1);
    CHECK(r.fake.put >= 1);
    CHECK_EQ_INT(r.fake.legacy_bgnd, 0);   /* the controls' own picture is not what shows */
    CHECK(shown_as(&r.fake, "Controls Setup", TITLE));
}

static void test_headers_and_labels_use_the_port_ops(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, DONE_ROW, DOWN, 0, ENTER, 0), PADS(idle()));   /* both pages are looked at */
    CHECK(shown_as(&r.fake, "Driving", HEADER));
    CHECK(shown_as(&r.fake, "Other", HEADER));
    CHECK(shown_as(&r.fake, "Steer left", SMOOTH));
    CHECK(shown_as(&r.fake, "Nitro", SMOOTH));
    CHECK(!shown_as(&r.fake, "Steer left", PLAIN));   /* the labels go over the background, not onto the picture */
    Run t = { .port = port_controls_defaults() };
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING, RIGHT, 0), PADS(idle()));
    CHECK(shown_as(&t.fake, "Steering", HEADER));
    CHECK(shown_as(&t.fake, "Defaults", SMOOTH));
    CHECK(shown_as(&t.fake, "Dead zone", SMOOTH));
}

/* every row, header and title sits between the band the configuration screens leave to their words: 96 to 430 */
static void test_the_rows_stay_in_their_band(void)
{
    Run r = { .port = port_controls_defaults() };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    Run t = { .port = port_controls_defaults() };
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING, RIGHT, 0), PADS(idle()));
    const Run *runs[2] = { &r, &t };
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < runs[k]->fake.drawn_count; i++) {
            const Text *w = &runs[k]->fake.drawn[i];
            if (w->kind == TITLE || w->kind == SUBTITLE || strchr(w->text, '/') != NULL) continue;   /* the title, its subtitle and the page indicator */
            CHECK(w->y >= BAND_TOP && w->y <= BAND_BOTTOM);
        }
}

static void test_the_tuning_page(void)
{
    Run r = { .port = port_controls_defaults() };
    /* Right on Dead zone is 5 %, Down to Sensitivity, Left is 95 % */
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, RIGHT, 0, DOWN, 0, LEFT, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.deadzone, 5);
    CHECK_EQ_INT(r.port.sensitivity, 95);
    CHECK(shown(&r.fake, "Speed sensitivity (gamepad)"));
}

/* graver18's '%' reaches y 5..21 of its line and the smooth draw keeps a shadow and the background's cover below that
 * (own_plus_text: 2 above, 6 of room below), so a row that starts less than that under the one above clears the
 * tail of its '%' */
static void test_the_tuning_rows_clear_the_percent_sign(void)
{
    enum { PERCENT_ROW = 28 };
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING_BARS), PADS(idle()));
    int last = -1, seen = 0;
    for (int i = 0; i < r.fake.drawn_count; i++) {
        const Text *w = &r.fake.drawn[i];
        const size_t n = strlen(w->text);
        if (n == 0 || w->text[n - 1] != '%') continue;
        if (last >= 0) CHECK(w->y - last >= PERCENT_ROW);
        last = w->y;
        seen++;
    }
    CHECK_EQ_INT(seen, 5);   /* four rows and what the game reads */
}

/* the background cover that goes under a row's smooth text (own_plus_text) starts a little above the letters: the next row's cover must not
 * reach into this row's glyphs. The Controller buttons and Race hotkeys pages are 20 apart and their values were cut under the baseline */
static void check_rows_do_not_cut_the_row_above(const Run *r)
{
    int last = -1, rows = 0;
    for (int i = 0; i < r->fake.drawn_count; i++) {
        const Text *w = &r->fake.drawn[i];
        if (w->kind != SMOOTH) continue;
        if (w->y < last) last = -1;   /* a redraw starts again from the top */
        if (w->y == last) continue;
        if (last >= 0 && w->y - last < 40) {
            int left, top, cw, ch;
            own_cover_box(0, w->y, 10, 22, &left, &top, &cw, &ch);
            CHECK(top >= last + OWN_GLYPH_END);   /* the cover's top is below the row above's last letter row (and its shadow) */
            rows++;
        }
        last = w->y;
    }
    CHECK(rows >= 10);
}

static void test_the_buttons_and_hotkeys_rows_do_not_cut_each_other(void)
{
    Run b = { .port = port_controls_defaults() };
    b.finish = 1;
    run(&b, KEYS(OPEN_BUTTONS), PADS(idle()));
    check_rows_do_not_cut_the_row_above(&b);
    Run h = { .port = port_controls_defaults() };
    h.finish = 1;
    run(&h, KEYS(OPEN_HOTKEYS), PADS(idle()));
    check_rows_do_not_cut_the_row_above(&h);
}

static const Text *drawn_as(const Fake *f, const char *text);

/* the keyboard's keys and the controller's buttons are the same list: the same names, order, places and group headers */
static void test_the_keyboard_and_buttons_pages_match(void)
{
    static const char *const NAME[] = { "Steer left", "Steer right", "Accelerate", "Brake", "Gear up", "Gear down",
                                        "Handbrake", "Horn", "Camera", "Nitro", "Look back", "Defaults" };
    Run k = { .port = port_controls_defaults(), .three = 1 };
    k.finish = 1;
    run(&k, KEYS(OPEN_KEYBOARD, 0), PADS(idle()));
    Run b = { .port = port_controls_defaults(), .three = 1 };
    b.finish = 1;
    run(&b, KEYS(OPEN_BUTTONS, 0), PADS(idle()));
    for (size_t i = 0; i < sizeof NAME / sizeof NAME[0]; i++) {
        const Text *const key = drawn_as(&k.fake, NAME[i]), *const pad = drawn_as(&b.fake, NAME[i]);
        CHECK(key != NULL && pad != NULL);
        if (key != NULL && pad != NULL) CHECK_EQ_INT(pad->y, key->y);
    }
    CHECK(!shown(&b.fake, "Pause") && !shown(&b.fake, "Race menu"));
    CHECK(shown(&k.fake, "Driving") && shown(&b.fake, "Driving") && shown(&k.fake, "Other") && shown(&b.fake, "Other"));
}

/* a tuning page's Defaults are its own values: what is bound stays; with nothing else of the player's left, as without a controls.cfg */
static void test_tuning_defaults_leave_the_bindings(void)
{
    Run r = { .port = port_controls_defaults() };
    r.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
    r.port.deadzone = 20;
    r.port.custom = 1;
    /* six rows, then Defaults */
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.bind[ACT_GAS][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.deadzone, 0);
    CHECK_EQ_INT(r.port.custom, 1);
    Run t = { .port = port_controls_defaults() };
    t.port.deadzone = 20, t.port.custom = 1;
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(t.port.custom, 0);   /* a wheel passes straight through again */
}

static void test_a_wheel_shows_its_own_numbers(void)
{
    Run r = { .port = port_controls_defaults() };
    RawPad wheel = idle();
    wheel.gamepad = 0;
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS), PADS(wheel));
    CHECK(shown(&r.fake, "Button 13, Axis 5+") == 0);
    CHECK(shown(&r.fake, "Axis 0-, Button 13"));
    CHECK(shown(&r.fake, "Axis 5+"));
}


/* ---- the keyboard page: its keys are config.dat's until the player assigns one ---- */

enum { SC_Q = 0x10, SC_LEFT = 0x4b, SC_RIGHT = 0x4d, SC_F1 = 0x3b, SC_ESC = 0x01, SC_W = 0x11 };

static void test_the_keyboard_page_shows_the_exe_keys_and_says_so(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD), PADS(idle()));
    CHECK(shown_as(&r.fake, "Keyboard", SUBTITLE));
    CHECK(!shown_as(&r.fake, "Game controller", SUBTITLE));   /* each page sets its own device */
    CHECK(shown_as(&r.fake, "Steer left", SMOOTH));
    CHECK(shown_as(&r.fake, "K4b", SMOOTH));   /* Left arrow: config.dat's */
    CHECK(shown_as(&r.fake, "K1e", SMOOTH));   /* A: gear up */
    CHECK(shown_as(&r.fake, "K23", SMOOTH));   /* H: the horn */
    CHECK_EQ_INT(r.port.keys_custom, 0);       /* looking changes nothing */
    Run p = { .port = port_controls_defaults() };
    p.finish = 1;
    run(&p, KEYS(OPEN_BUTTONS), PADS(idle()));
    CHECK(shown_as(&p.fake, "Game controller", SUBTITLE));
    Run t = { .port = port_controls_defaults() };
    t.finish = 1;
    run(&t, KEYS(OPEN_TUNING), PADS(idle()));
    CHECK(shown_as(&t.fake, "Game controller", SUBTITLE));
}

/* W1 (#549): a wheel's buttons page has two more rows, Menu accept and Menu back (a pad's and the keyboard's stay as they were); with no source of their own they show the
 * button they default to; a source captured for one is kept; the page's Defaults takes it back; and the last row still fits above Done and Cancel. */
static RawPad a_wheel(void)
{
    RawPad p = idle();
    p.gamepad = 0, p.wheel = 1, p.buttons = 14, p.axes = 3, p.hats = 1;
    return p;
}

static int y_of(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (f->drawn[i].kind == SMOOTH && strcmp(f->drawn[i].text, text) == 0) return f->drawn[i].y;
    return -1;
}

static void test_a_wheel_has_the_menu_rows(void)
{
    Run pad_run = { .port = port_controls_defaults() };
    pad_run.finish = 1;
    run(&pad_run, KEYS(OPEN_BUTTONS), PADS(idle()));
    CHECK(!shown(&pad_run.fake, "Menu accept"));
    CHECK(!shown(&pad_run.fake, "Menu back"));
    Run w = { .port = port_controls_defaults() };
    w.finish = 1;
    run(&w, KEYS(OPEN_BUTTONS), PADS(a_wheel()));
    CHECK(shown_as(&w.fake, "Menu accept", SMOOTH));
    CHECK(shown_as(&w.fake, "Menu back", SMOOTH));
    CHECK(shown(&w.fake, "Button 0"));   /* the defaults show: the first buttons (the gears here are on them) */
    CHECK(shown(&w.fake, "Button 1"));
    Run paddles = { .port = port_controls_defaults() };   /* gears on a wheel's paddles: the defaults name them too */
    paddles.port.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 5, 0, 0 };
    paddles.port.bind[ACT_GEAR_DOWN][0] = (ControlSource){ SRC_BUTTON, 6, 0, 0 };
    paddles.finish = 1;
    run(&paddles, KEYS(OPEN_BUTTONS), PADS(a_wheel()));
    CHECK(shown(&paddles.fake, "Button 0, Button 5"));
    CHECK(shown(&paddles.fake, "Button 1, Button 6"));
    CHECK(y_of(&w.fake, "Menu back") > y_of(&w.fake, "Menu accept"));
    CHECK(y_of(&w.fake, "Defaults") > y_of(&w.fake, "Menu back"));
    CHECK(y_of(&w.fake, "Defaults") + 19 <= 430);   /* above the buttons' band */
    Run hidden = { .port = port_controls_defaults(), .hide_look_back = 1 };
    hidden.finish = 1;
    run(&hidden, KEYS(OPEN_BUTTONS), PADS(a_wheel()));
    CHECK(shown(&hidden.fake, "Menu back"));
    CHECK(!shown(&hidden.fake, "Look back"));
}

/* A wheel SDL maps as a gamepad has wheel = 1 and gamepad = 1: the menus read it as a pad (control_map_menu gives 0), so its buttons page has no menu rows */
static void test_a_gamepad_mapped_wheel_has_no_menu_rows(void)
{
    RawPad p = a_wheel();
    p.gamepad = 1;
    Run g = { .port = port_controls_defaults() };
    g.finish = 1;
    run(&g, KEYS(OPEN_BUTTONS), PADS(p));
    CHECK(!shown(&g.fake, "Menu accept"));
    CHECK(!shown(&g.fake, "Menu back"));
}

static void test_a_wheel_captures_menu_accept(void)
{
    RawPad pressed = a_wheel();
    pressed.button[5] = 1;
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    /* down to Menu accept (row 11, after Look back), capture button 5 there */
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0),
        PADS(a_wheel(), a_wheel(), pressed));
    CHECK_EQ_INT(r.port.bind[ACT_MENU_ACCEPT][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.bind[ACT_MENU_ACCEPT][0].index, 5);
    CHECK_EQ_INT(r.port.bind[ACT_MENU_BACK][0].kind, SRC_NONE);   /* Menu back is still the default */
    CHECK_EQ_INT(r.port.bind[ACT_GEAR_UP][0].index, 0);           /* the driving buttons are as they were */
}

/* the button gear up has in the race (0) can be Menu accept too: gear up keeps it */
static void test_a_wheel_gives_menu_accept_a_race_button(void)
{
    RawPad pressed = a_wheel();
    pressed.button[0] = 1;
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0),
        PADS(a_wheel(), a_wheel(), pressed));
    CHECK_EQ_INT(r.port.bind[ACT_MENU_ACCEPT][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.bind[ACT_MENU_ACCEPT][0].index, 0);
    CHECK_EQ_INT(r.port.bind[ACT_GEAR_UP][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.bind[ACT_GEAR_UP][0].index, 0);
}

/* a default the other menu action took for itself is not listed: Menu back on button 0 leaves Menu accept its paddle */
static void test_a_menu_default_taken_by_the_other_is_not_listed(void)
{
    Run r = { .port = port_controls_defaults() };
    r.port.bind[ACT_GEAR_UP][0] = (ControlSource){ SRC_BUTTON, 5, 0, 0 };
    r.port.bind[ACT_MENU_BACK][0] = (ControlSource){ SRC_BUTTON, 0, 0, 0 };
    r.finish = 1;
    run(&r, KEYS(OPEN_BUTTONS), PADS(a_wheel()));
    CHECK(shown(&r.fake, "Button 5"));
    CHECK(!shown(&r.fake, "Button 0, Button 5"));
}

/* what the pages change is what the menus play with at once, not only once the screen is left (the menus read the pad through the applied bindings) */
static void test_a_rebind_is_played_with_at_once(void)
{
    RawPad pressed = a_wheel();
    pressed.button[5] = 1;
    Run r = { .port = port_controls_defaults() };
    r.finish = 1, f_applies = 0;
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0),
        PADS(a_wheel(), a_wheel(), pressed));
    CHECK(f_applies > 0);
    CHECK_EQ_INT(f_applied.bind[ACT_MENU_ACCEPT][0].index, 5);
}

/* Cancel on the page undoes the rebind: the game is given the old bindings again at once */
static void test_a_cancelled_rebind_is_taken_back_at_once(void)
{
    RawPad pressed = a_wheel();
    pressed.button[5] = 1;
    Run r = { .port = port_controls_defaults() };
    const int before = r.port.bind[ACT_MENU_ACCEPT][0].index;
    r.finish = 1, f_applies = 0;
    run(&r, KEYS(OPEN_BUTTONS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, 0, ESCAPE, 0),
        PADS(a_wheel(), a_wheel(), pressed, a_wheel()));
    CHECK(f_applies > 1);
    CHECK_EQ_INT(f_applied.bind[ACT_MENU_ACCEPT][0].index, before);
}

/* a mode with no 360 camera: no Look back on either page; Nitro stays, with its note, and Defaults stands right after it */
static void test_the_mode_hides_look_back(void)
{
    Run r = { .port = port_controls_defaults(), .hide_look_back = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD), PADS(idle()));
    CHECK(shown_as(&r.fake, "Nitro", SMOOTH));
    CHECK(shown_as(&r.fake, "only when cheat enabled", NOTE));
    CHECK(!shown(&r.fake, "Look back"));
    CHECK(!shown(&r.fake, "only with 360 camera"));
    int32_t nitro_y = -1, defaults_y = -1;
    for (int i = 0; i < r.fake.drawn_count; i++) {
        const Text *w = &r.fake.drawn[i];
        if (w->kind == SMOOTH && strcmp(w->text, "Nitro") == 0) nitro_y = w->y;
        if (w->kind == SMOOTH && strcmp(w->text, "Defaults") == 0) defaults_y = w->y;
    }
    CHECK(nitro_y >= 0 && defaults_y > nitro_y);
    Run p = { .port = port_controls_defaults(), .hide_look_back = 1 };
    p.finish = 1;
    run(&p, KEYS(OPEN_BUTTONS), PADS(idle()));
    CHECK(shown(&p.fake, "Nitro"));
    CHECK(!shown(&p.fake, "Look back"));
    CHECK(!shown(&p.fake, "only with 360 camera"));
}

static void test_nitro_and_look_back_rows_say_when_they_work(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD), PADS(idle()));
    CHECK(shown_as(&r.fake, "Nitro", SMOOTH));
    CHECK(shown_as(&r.fake, "only when cheat enabled", NOTE));
    CHECK(shown_as(&r.fake, "Look back", SMOOTH));
    CHECK(shown_as(&r.fake, "only with 360 camera", NOTE));
    int32_t nitro_y = -1, look_back_y = -1;
    for (int i = 0; i < r.fake.drawn_count; i++) {
        const Text *w = &r.fake.drawn[i];
        if (w->kind == SMOOTH && strcmp(w->text, "Nitro") == 0) nitro_y = w->y;
        if (w->kind == SMOOTH && strcmp(w->text, "Look back") == 0) look_back_y = w->y;
    }
    CHECK(nitro_y >= 0 && nitro_y < look_back_y);   /* Look back last: hiding it leaves no gap */
    Run p = { .port = port_controls_defaults() };
    p.finish = 1;
    run(&p, KEYS(OPEN_BUTTONS), PADS(idle()));
    CHECK(shown_as(&p.fake, "only when cheat enabled", NOTE));   /* the pad's rows too */
    CHECK(shown_as(&p.fake, "only with 360 camera", NOTE));
}

static void test_a_key_is_assigned_to_a_row(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, HOLD(SC_Q), 0, 0, RELEASE), PADS(idle()));
    CHECK_EQ_INT(r.port.keys_custom, 1);
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], SC_Q);
    CHECK_EQ_INT(r.port.key[PKEY_RIGHT], SC_RIGHT);   /* the others keep config.dat's, now the player's */
    CHECK_EQ_INT(r.port.key[PKEY_HORN], 0x23);
    CHECK_EQ_INT(r.port.custom, 0);                   /* the pad's bindings are another matter */
}

static void test_a_key_another_row_had_is_swapped_with_it(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, HOLD(SC_RIGHT), 0, 0, RELEASE), PADS(idle()));
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], SC_RIGHT);
    CHECK_EQ_INT(r.port.key[PKEY_RIGHT], SC_LEFT);    /* swapped: the row that had it gets Steer left's old key, no control is bare */
}

static void test_escape_in_a_key_capture_assigns_nothing(void)
{
    Run r = { .port = port_controls_defaults() };
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, ESCAPE, 0), PADS(idle()));   /* Escape leaves the capture; the next ones are the page's Cancel and the hub's */
    CHECK_EQ_INT(r.port.keys_custom, 0);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);
}

static void test_a_key_held_when_the_capture_began_is_not_a_press(void)
{
    Run r = { .port = port_controls_defaults() };
    r.fake.held = SC_Q;
    r.fake.deadline_calls = 10;
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, 0, 0, 0, 0, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.keys_custom, 0);
}

static void test_the_games_own_keys_are_refused(void)
{
    Run r = { .port = port_controls_defaults() };
    /* F1 (the view) is refused and said so, then Q is taken */
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, HOLD(SC_F1), 0, RELEASE, 0, HOLD(SC_Q), 0, RELEASE), PADS(idle()));
    CHECK(shown(&r.fake, "Key not available"));
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], SC_Q);
    CHECK(port_controls_key_reserved(SC_ESC));
    CHECK(port_controls_key_reserved(0x19));          /* P: pause */
    CHECK(port_controls_key_reserved(0x58));          /* F12 */
    CHECK(!port_controls_key_reserved(SC_Q));
    CHECK(!port_controls_key_reserved(0x39));         /* Space is free */
}

static void test_delete_leaves_a_key_with_none_and_defaults_gives_config_dats_back(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, DELETE, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.keys_custom, 1);
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], 0);
    CHECK_EQ_INT(r.port.key[PKEY_RIGHT], SC_RIGHT);
    Run d = { .port = port_controls_defaults() };
    d.port.keys_custom = 1;
    d.port.key[PKEY_LEFT] = SC_Q;
    int keys[PKEY_COUNT * 2 + 8], n = 0;
    keys[n++] = ENTER, keys[n++] = 0;   /* the keyboard's Assignments, the first row */
    for (int i = 0; i < PKEY_COUNT; i++) keys[n++] = DOWN, keys[n++] = 0;   /* the Defaults row after the keys */
    keys[n++] = ENTER, keys[n++] = 0;
    d.finish = 1;
    run(&d, keys, n, PADS(idle()));
    CHECK_EQ_INT(d.port.keys_custom, 0);
    CHECK_EQ_INT(d.port.key[PKEY_LEFT], 0);
}

static void test_the_pad_defaults_leave_the_keyboard_alone(void)
{
    Run r = { .port = port_controls_defaults() };
    r.port.keys_custom = 1;
    r.port.key[PKEY_LEFT] = SC_Q;
    r.port.deadzone = 20;
    r.port.custom = 1;
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.deadzone, 0);
    CHECK_EQ_INT(r.port.keys_custom, 1);
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], SC_Q);
}

static void no_pad_read(void *ctx, int32_t player, int16_t stand_in) { (void)ctx, (void)player, (void)stand_in; }

/* assign -> save -> load -> the race reads it: Q steers left, the arrow no longer does */
static uint32_t steering_with(const int32_t *codes, int sc)
{
    uint8_t keys[256] = { 0 };
    int16_t stand_in[RACE_PLAYERS] = { 0 };
    static ControlSetup controls[RACE_PLAYERS];
    static RaceEntry entries[RACE_PLAYERS];
    InputPad pad = { 0 };
    MouseSteerWords mouse = { 0 };
    const InputReadOps ops = { .pad_read = no_pad_read };
    keys[sc] = 1;
    const InputReadInputs in = { keys, codes, stand_in, controls, entries, 0, 0, 0, 0 };
    return input_read(&ops, &pad, &mouse, &in) & 0x3f;
}

static void test_a_remapped_key_reaches_the_race(void)
{
    Run r = { .port = port_controls_defaults() };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, ENTER, HOLD(SC_Q), 0, 0, RELEASE), PADS(idle()));
    char text[2048];
    const size_t size = port_controls_format(&r.port, text, sizeof text);
    CHECK(size > 0);
    CHECK(strstr(text, "key_left=16\n") != NULL);
    const PortControls loaded = port_controls_parse(text, size);
    CHECK_EQ_INT(loaded.keys_custom, 1);
    CHECK_EQ_INT(loaded.key[PKEY_LEFT], SC_Q);
    int32_t codes[10] = { SC_LEFT, SC_RIGHT, 0x48, 0x50, 0x1e, 0x2c, 0x39, 0x23, 0x2e, 0 };   /* config.dat's */
    CHECK_EQ_INT(steering_with(codes, SC_LEFT), 0);        /* before: the arrow steers left (0) */
    port_controls_apply_keys(&loaded, codes);
    CHECK_EQ_INT(steering_with(codes, SC_Q), 0);           /* after: Q steers left */
    CHECK_EQ_INT(steering_with(codes, SC_LEFT), 0x20);     /* and the arrow is the centre */
    CHECK_EQ_INT(steering_with(codes, SC_RIGHT), 0x3c);    /* Right keeps its key */
}

/* The CD's files are not read by this test (the tables start as the built-in defaults). */
uint8_t *platform_read_file(const char *path, size_t *size) { (void)path; (void)size; return NULL; }

/* ---- the two levels (layout A): the hub, and today's three pages below it ---- */
static int count_shown(const Fake *f, const char *text)
{
    int n = 0;
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i].text, text) == 0) n++;
    return n;
}

static void test_the_hub_opens_first(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&r.fake, "Device") && shown(&r.fake, "Test"));
    CHECK(shown(&r.fake, "Assignments") && shown(&r.fake, "Tuning") && shown(&r.fake, "Hotkeys"));
    CHECK(shown(&r.fake, "Restore all defaults"));
    CHECK(shown_as(&r.fake, "Keyboard", HEADER) && shown_as(&r.fake, "Controller", HEADER));
    CHECK(!shown(&r.fake, "Set up"));
    CHECK(shown_as(&r.fake, "Controls Setup", TITLE));
    CHECK(!shown(&r.fake, "< 1/3 >") && !shown(&r.fake, "< 2/3 >"));   /* no page indicator on any level */
    CHECK(!shown(&r.fake, "Steer left"));                               /* the pages are one level down */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);                        /* Escape at the hub: the caller puts everything back */
}

/* the hub in two groups: the keyboard's two rows, the controller's five (the pages apart from Test), Restore all defaults; no Calibrate row */
static const Text *row_between(const Fake *f, const char *text, int above, int below)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (f->drawn[i].kind != HEADER && f->drawn[i].y > above && f->drawn[i].y < below && strcmp(f->drawn[i].text, text) == 0) return &f->drawn[i];
    return NULL;
}

static void test_the_hub_is_two_groups(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK(!shown(&r.fake, "Calibrate"));
    int keyboard = -1, controller = -1;
    for (int i = 0; i < r.fake.drawn_count; i++) {
        if (r.fake.drawn[i].kind != HEADER) continue;
        if (strcmp(r.fake.drawn[i].text, "Keyboard") == 0) keyboard = r.fake.drawn[i].y;
        if (strcmp(r.fake.drawn[i].text, "Controller") == 0) controller = r.fake.drawn[i].y;
    }
    CHECK(keyboard >= 96 && controller > keyboard);
    const Text *keys = row_between(&r.fake, "Assignments", keyboard, controller), *help = row_between(&r.fake, "Hotkeys", keyboard, controller);
    const Text *device = row_between(&r.fake, "Device", controller, 420), *test = row_between(&r.fake, "Test", controller, 420), *type = row_between(&r.fake, "Device type", controller, 420);
    const Text *buttons = row_between(&r.fake, "Assignments", controller, 420), *tune = row_between(&r.fake, "Tuning", controller, 420), *hot = row_between(&r.fake, "Hotkeys", controller, 420);
    const Text *all = row_between(&r.fake, "Restore all defaults", controller, 420);
    CHECK(keys != NULL && help != NULL && device != NULL && type != NULL && test != NULL && buttons != NULL && tune != NULL && hot != NULL && all != NULL);
    if (keys == NULL || help == NULL || device == NULL || type == NULL || test == NULL || buttons == NULL || tune == NULL || hot == NULL || all == NULL) return;
    CHECK(keys->y < help->y && device->y < type->y && type->y < test->y && test->y < buttons->y && buttons->y < tune->y && tune->y < hot->y && hot->y < all->y);
    CHECK(controller - help->y >= 40);        /* the groups well apart */
    CHECK(buttons->y - test->y >= 32);        /* and the pages apart from the line that only reads */
    CHECK(all->y - hot->y >= 40 && all->y + 21 <= 420);
}

static void test_the_hub_says_default_or_changed(void)
{
    Run d = { .port = port_controls_defaults(), .three = 1 };
    run(&d, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&d.fake, "Default"), 5);
    CHECK_EQ_INT(count_shown(&d.fake, "Changed"), 0);
    Run t = { .port = port_controls_defaults(), .three = 1 };
    t.port.deadzone = 20, t.port.custom = 1;
    run(&t, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&t.fake, "Changed"), 1);   /* the tuning only */
    CHECK_EQ_INT(count_shown(&t.fake, "Default"), 4);
    Run b = { .port = port_controls_defaults(), .three = 1 };
    b.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 }, b.port.custom = 1;
    run(&b, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&b.fake, "Changed"), 1);   /* the buttons only */
    Run k = { .port = port_controls_defaults(), .three = 1 };
    k.port.keys_custom = 1;
    run(&k, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&k.fake, "Changed"), 1);   /* the keyboard only */
}

static void test_the_test_row_follows_the_pad(void)
{
    Run none = { .port = port_controls_defaults(), .three = 1 };
    run(&none, KEYS(ESCAPE), NULL, 0);
    CHECK(shown(&none.fake, "No controller"));
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.fake.hub_pads = 1;
    run(&r, KEYS(0, ESCAPE), PADS(idle(), with_button(0)));   /* the button pressed after the screen opened */
    CHECK(shown(&r.fake, "A"));
    CHECK(!shown(&r.fake, "No controller"));
}

static void test_each_row_opens_its_page(void)
{
    Run k = { .port = port_controls_defaults(), .three = 1 };
    run(&k, KEYS(OPEN_KEYBOARD, ESCAPE), PADS(idle()));
    CHECK_EQ_INT(shown_as(&k.fake, "Keyboard", SUBTITLE), 1);
    CHECK(shown(&k.fake, "Steer left") && !shown(&k.fake, "< 1/3 >"));
    Run b = { .port = port_controls_defaults(), .three = 1 };
    run(&b, KEYS(OPEN_BUTTONS, ESCAPE), PADS(idle()));
    CHECK_EQ_INT(shown_as(&b.fake, "Game controller", SUBTITLE), 1);
    CHECK(shown(&b.fake, "Steer left"));
    Run t = { .port = port_controls_defaults(), .three = 1 };
    run(&t, KEYS(OPEN_TUNING, ESCAPE), PADS(idle()));
    CHECK(shown(&t.fake, "Dead zone") && shown(&t.fake, "Speed sensitivity (gamepad)"));
}

/* Done keeps and Cancel undoes, and either goes up one level */
static void test_done_on_a_page_keeps_its_changes_and_goes_up(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(OPEN_KEYBOARD, DELETE, 0, DONE_ROW, HUB_DONE_FROM_KEYBOARD), PADS(idle()));   /* Delete clears Steer left; Done; Done at the hub */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    CHECK_EQ_INT(r.port.keys_custom, 1);
    CHECK_EQ_INT(r.port.key[PKEY_LEFT], 0);
    CHECK(count_shown(&r.fake, "Restore all defaults") >= 2);   /* the hub was drawn again after the page */
}

static void test_cancel_on_a_page_undoes_only_that_page(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.port.deadzone = 10, r.port.custom = 1;   /* made before the page opened: stays */
    run(&r, KEYS(OPEN_TUNING, RIGHT, 0, RIGHT, 0, TUNE_CANCEL, HUB_DONE_FROM_TUNING), PADS(idle()));   /* 10 -> 20, Cancel, then Done at the hub */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    CHECK_EQ_INT(r.port.deadzone, 10);
    Run e = { .port = port_controls_defaults(), .three = 1 };
    run(&e, KEYS(OPEN_KEYBOARD, DELETE, 0, ESCAPE, 0, HUB_DONE_FROM_KEYBOARD), PADS(idle()));   /* Esc on a page is its Cancel: back at the hub, the key as it was */
    CHECK_EQ_INT(e.result, CONTROLS_PAGE_DONE);
    CHECK_EQ_INT(e.port.keys_custom, 0);
    CHECK_EQ_INT(count_shown(&e.fake, "Restore all defaults") >= 2, 1);
}

static void test_cancel_at_the_hub_leaves_for_the_caller_to_undo(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(CANCEL_ROW), PADS(idle()));
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);
}

static void test_restore_all_defaults(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    r.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
    r.port.deadzone = 20, r.port.custom = 1;
    r.port.keys_custom = 1, r.port.key[PKEY_LEFT] = 0x1e;
    run(&r, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* the ninth row: Restore all defaults */
    CHECK_EQ_INT(r.port.bind[ACT_GAS][0].kind, SRC_AXIS_POS);
    CHECK_EQ_INT(r.port.deadzone, 0);
    CHECK_EQ_INT(r.port.custom, 0);
    CHECK_EQ_INT(r.port.keys_custom, 0);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
}

static void test_the_idle_deadline_and_quit_are_done_for_the_whole_screen(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_TUNING, RIGHT, 0), PADS(idle()));   /* on a page, quit: Done, everything kept */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    CHECK_EQ_INT(r.port.deadzone, 5);
}

static void test_left_and_right_do_nothing_on_the_hub(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(DOWN, 0, RIGHT, 0, LEFT, 0, ESCAPE), PADS(idle()));
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);
    CHECK(!shown(&r.fake, "Dead zone") && !shown(&r.fake, "Steer left"));
}

/* ---- the Device row ---- */
static void add_device(Run *r, const char *guid, const char *name, int in_use)
{
    ControlsDevice *d = &r->fake.devs[r->fake.ndevs++];
    snprintf(d->guid, sizeof d->guid, "%s", guid), snprintf(d->name, sizeof d->name, "%s", name);
    d->in_use = in_use;
}

/* the style a drawn text had (0 cream, 1 yellow, 2 red), -1 when it was not drawn */
static int style_of(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i].text, text) == 0) return f->drawn[i].style;
    return -1;
}

static void test_the_device_row_in_each_state(void)
{
    Run a = { .port = port_controls_defaults(), .three = 1 };
    add_device(&a, "AA", "Xbox Wireless Controller", 1);
    run(&a, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&a.fake, "Auto: Xbox Wireless Controller"));
    CHECK(style_of(&a.fake, "Auto: Xbox Wireless Controller") != 2);
    Run n = { .port = port_controls_defaults(), .three = 1 };
    run(&n, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&n.fake, "Auto: none connected"));
    CHECK_EQ_INT(style_of(&n.fake, "Auto: none connected"), 2);   /* red */
    Run c = { .port = port_controls_defaults(), .three = 1 };
    add_device(&c, "AA", "Xbox Wireless Controller", 1), add_device(&c, "BB", "DualSense Wireless Controller", 0);
    snprintf(c.port.pad_guid, sizeof c.port.pad_guid, "BB"), snprintf(c.port.pad_name, sizeof c.port.pad_name, "DualSense Wireless Controller");
    run(&c, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&c.fake, "DualSense Wireless Controller"));
    CHECK(style_of(&c.fake, "DualSense Wireless Controller") != 2);
    Run m = { .port = port_controls_defaults(), .three = 1 };
    add_device(&m, "AA", "Xbox Wireless Controller", 1);
    snprintf(m.port.pad_guid, sizeof m.port.pad_guid, "ZZ"), snprintf(m.port.pad_name, sizeof m.port.pad_name, "Old Pad");
    run(&m, KEYS(ESCAPE), PADS(idle()));
    CHECK(shown(&m.fake, "Old Pad (not connected)"));
    CHECK_EQ_INT(style_of(&m.fake, "Old Pad (not connected)"), 2);
}

static void test_a_capture_takes_the_device_that_moves(void)
{
    /* two devices, the second not the one in use: its stick moved, so the binding is its and it is the device chosen */
    Run r = { .port = port_controls_defaults(), .finish = 1 };
    add_device(&r, "AA", "Wheel", 1), add_device(&r, "BB", "Pedals", 0);
    r.fake.dev_moves = 1, r.fake.dev_which = 1, r.fake.dev_after = 6, r.fake.dev_moved = with_axis(2, -30000);
    run(&r, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(r.port.bind[ACT_STEER_LEFT][0].index, 2);
    CHECK(strcmp(r.port.pad_guid, "BB") == 0 && strcmp(r.port.pad_name, "Pedals") == 0);
    CHECK(strcmp(r.fake.chose_last, "BB") == 0);
    /* Cancel on the page puts the device back too: the game plays with what it played with before */
    Run c = { .port = port_controls_defaults() };
    add_device(&c, "AA", "Wheel", 1), add_device(&c, "BB", "Pedals", 0);
    c.fake.dev_moves = 1, c.fake.dev_which = 1, c.fake.dev_after = 6, c.fake.dev_moved = with_axis(2, -30000);
    run(&c, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0, 0, 0, CANCEL_ROW), PADS(idle()));
    CHECK_EQ_INT(c.port.pad_guid[0], '\0');
    CHECK_EQ_INT(c.fake.chose_last[0], '\0');
    CHECK_EQ_INT(c.fake.chose_calls, 2);   /* BB, then auto again */
    /* the device in use moving changes nothing about the choice (auto stays auto) */
    Run u = { .port = port_controls_defaults(), .finish = 1 };
    add_device(&u, "AA", "Wheel", 1), add_device(&u, "BB", "Pedals", 0);
    u.fake.dev_moves = 1, u.fake.dev_which = 0, u.fake.dev_after = 6, u.fake.dev_moved = with_axis(2, -30000);
    run(&u, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(u.port.bind[ACT_STEER_LEFT][0].kind, SRC_AXIS_NEG);
    CHECK_EQ_INT(u.port.pad_guid[0], '\0');
    CHECK_EQ_INT(u.fake.chose_calls, 0);
    /* a second entry of the same device (one GUID) that moves is not another device */
    Run t = { .port = port_controls_defaults(), .finish = 1 };
    add_device(&t, "AA", "Wheel", 1), add_device(&t, "AA", "Wheel", 0);
    t.fake.dev_moves = 1, t.fake.dev_which = 1, t.fake.dev_after = 6, t.fake.dev_moved = with_axis(2, -30000);
    run(&t, KEYS(OPEN_BUTTONS, ENTER, 0, 0), PADS(idle()));
    CHECK_EQ_INT(t.fake.chose_calls, 0);
    CHECK_EQ_INT(t.port.pad_guid[0], '\0');
    /* nothing moves: nothing is bound or chosen */
    Run n = { .port = port_controls_defaults(), .finish = 1 };
    add_device(&n, "AA", "Wheel", 1), add_device(&n, "BB", "Pedals", 0);
    n.fake.deadline_calls = 11;
    run(&n, KEYS(OPEN_BUTTONS, ENTER, 0, 0, 0, 0, 0), PADS(idle()));
    CHECK_EQ_INT(n.fake.chose_calls, 0);
}

static void test_left_and_right_step_through_auto_and_the_devices(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&r, "AA", "Xbox Wireless Controller", 1), add_device(&r, "BB", "DualSense Wireless Controller", 0);
    run(&r, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle()));   /* Device is the third row: Right is the next of Auto, Xbox, DualSense */
    CHECK(strcmp(r.port.pad_guid, "AA") == 0 && strcmp(r.port.pad_name, "Xbox Wireless Controller") == 0);
    CHECK(strcmp(r.fake.chose_last, "AA") == 0);   /* it takes effect at once */
    Run s = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&s, "AA", "Xbox Wireless Controller", 1), add_device(&s, "BB", "DualSense Wireless Controller", 0);
    run(&s, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, RIGHT, 0), PADS(idle()));   /* ... and round to Auto again */
    CHECK_EQ_INT(s.port.pad_guid[0], '\0');
    CHECK_EQ_INT(s.port.pad_name[0], '\0');
    CHECK_EQ_INT(s.fake.chose_last[0], '\0');
    CHECK_EQ_INT(s.fake.chose_calls, 3);
    Run l = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&l, "AA", "Xbox Wireless Controller", 1), add_device(&l, "BB", "DualSense Wireless Controller", 0);
    run(&l, KEYS(DOWN, 0, DOWN, 0, LEFT, 0), PADS(idle()));   /* Left from Auto is the last device */
    CHECK(strcmp(l.port.pad_guid, "BB") == 0);
    Run e = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&e, "AA", "Xbox Wireless Controller", 1);
    run(&e, KEYS(DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* Enter on Device steps forward too */
    CHECK(strcmp(e.port.pad_guid, "AA") == 0);
    Run none = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&none, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle()));   /* nothing to choose: stays auto */
    CHECK_EQ_INT(none.port.pad_guid[0], '\0');
    CHECK_EQ_INT(none.fake.chose_calls, 0);
}

/* the hub's last row opens the folder the devices' files are in, and leaves the screen as it was */
static void test_the_last_row_opens_the_controls_folder(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    f_folders = 0;
    run(&r, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(f_folders, 1);
    CHECK(shown(&r.fake, "Open the controls folder"));
}

static void test_the_device_row_shows_that_device_s_own_controls(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&r, "AA", "Xbox Wireless Controller", 1), add_device(&r, "BB", "DualSense Wireless Controller", 0);
    f_applies = 0;
    run(&r, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0), PADS(idle()));
    CHECK(strcmp(r.port.pad_guid, "BB") == 0 && strcmp(r.port.pad_name, "DualSense Wireless Controller") == 0);
    CHECK_EQ_INT(r.port.deadzone, 12);
    CHECK_EQ_INT(f_applied.deadzone, 12);   /* and it is what the game plays with: not the last device's written over it */
}

static void test_cancel_puts_the_device_back_and_done_keeps_it(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    add_device(&r, "AA", "Xbox Wireless Controller", 1);
    run(&r, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0, ESCAPE), PADS(idle()));   /* chosen, then Cancel at the hub */
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_CANCEL);
    CHECK_EQ_INT(r.fake.chose_last[0], '\0');          /* the game goes back to what it played with at the start (the caller puts the setting back) */
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&d, "AA", "Xbox Wireless Controller", 1);
    run(&d, KEYS(DOWN, 0, DOWN, 0, RIGHT, 0), PADS(idle()));
    CHECK_EQ_INT(d.result, CONTROLS_PAGE_DONE);
    CHECK(strcmp(d.port.pad_guid, "AA") == 0 && strcmp(d.fake.chose_last, "AA") == 0);
}

static void test_the_defaults_keep_the_device(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    add_device(&r, "AA", "Xbox Wireless Controller", 1);
    snprintf(r.port.pad_guid, sizeof r.port.pad_guid, "AA"), snprintf(r.port.pad_name, sizeof r.port.pad_name, "Xbox Wireless Controller");
    r.port.deadzone = 20, r.port.custom = 1;
    run(&r, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* Restore all defaults */
    CHECK_EQ_INT(r.port.deadzone, 0);
    CHECK(strcmp(r.port.pad_guid, "AA") == 0 && strcmp(r.port.pad_name, "Xbox Wireless Controller") == 0);
    Run t = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    snprintf(t.port.pad_guid, sizeof t.port.pad_guid, "AA"), snprintf(t.port.pad_name, sizeof t.port.pad_name, "Xbox Wireless Controller");
    t.port.deadzone = 20, t.port.custom = 1;
    run(&t, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* the tuning page's own Defaults */
    CHECK_EQ_INT(t.port.deadzone, 0);
    CHECK(strcmp(t.port.pad_guid, "AA") == 0);
}

/* ---- the hub's Keyboard hotkeys row and its page, the keys of a race (fixed, read only) ---- */
#define OPEN_HELP DOWN, 0, ENTER, 0   /* the keyboard's Hotkeys row is the second */
#define STYLE_DIMMED 4                                                       /* text.h's TEXT_DIM */
#define STYLE_WHITE_TEXT 3                                                   /* text.h's TEXT_WHITE */

static const Text *drawn_as(const Fake *f, const char *text)
{
    const Text *w = NULL;
    for (int i = 0; i < f->drawn_count; i++)
        if (f->drawn[i].kind != HEADER && f->drawn[i].kind != TITLE && f->drawn[i].kind != SUBTITLE && strcmp(f->drawn[i].text, text) == 0) w = &f->drawn[i];
    return w;
}

/* ---- the Feedback page: Force and Rumble, off the steering page ---- */
static void test_the_feedback_page_has_force_and_rumble(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    r.port.ffb_strength = 40, r.port.rumble_strength = 60;
    run(&r, KEYS(OPEN_FEEDBACK, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* Force 40 -> 45, Rumble 60 -> 50, Done */
    CHECK_EQ_INT(r.port.ffb_strength, 45);
    CHECK_EQ_INT(r.port.rumble_strength, 50);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    Run c = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&c, KEYS(OPEN_FEEDBACK, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* Done, the page number, Cancel */
    CHECK_EQ_INT(c.port.ffb_strength, 30);                     /* Cancel puts both back */
    CHECK_EQ_INT(c.port.rumble_strength, 100);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.ffb_strength = 70, d.port.rumble_strength = 20, d.port.deadzone = 15, d.port.custom = 1, d.port.ffb_weight = 40, d.port.ffb_min = 7;
    run(&d, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* the page's own Defaults: only its own values */
    CHECK_EQ_INT(d.port.ffb_strength, 30);
    CHECK_EQ_INT(d.port.rumble_strength, 100);
    CHECK_EQ_INT(d.port.ffb_weight, 100);
    CHECK_EQ_INT(d.port.ffb_min, 0);
    CHECK_EQ_INT(d.port.deadzone, 15);
    Run t = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    t.port.ffb_strength = 70, t.port.rumble_strength = 20, t.port.deadzone = 15, t.port.custom = 1;
    run(&t, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* the steering page's Defaults leave the feedback page's values */
    CHECK_EQ_INT(t.port.deadzone, 0);
    CHECK_EQ_INT(t.port.ffb_strength, 70);
    CHECK_EQ_INT(t.port.rumble_strength, 20);
}

/* Road and Impacts: two rows of their own, 5 % a step, reset by the page's Defaults */
static void test_the_feedback_page_warns_of_forces_past_the_top(void)
{
    Run a = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(!shown(&a.fake, "Strong forces hide each other"));
    Run b = { .port = port_controls_defaults(), .fake = { .last_frame = 1 } };
    b.port.ffb_strength = 100;
    b.finish = 1;
    run(&b, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&b.fake, "Strong forces hide each other"));
}

static void test_the_feedback_page_has_road_and_impacts(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, DOWN, 0, LEFT, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));
    CHECK(shown(&r.fake, "Road effects"));
    CHECK(shown(&r.fake, "Impacts"));
    CHECK_EQ_INT(r.port.ffb_road, 95);
    CHECK_EQ_INT(r.port.ffb_impacts, 90);
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.ffb_road = 30, d.port.ffb_impacts = 0, d.port.custom = 1;
    run(&d, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));
    CHECK_EQ_INT(d.port.ffb_road, 100);
    CHECK_EQ_INT(d.port.ffb_impacts, 100);
}

/* Invert FFB: its own row on the Feedback page, On for a wheel and Off for a pad until the player says, put back by Defaults */
static void test_the_feedback_page_inverts_a_wheels_forces(void)
{
    RawPad wheel = idle();
    wheel.wheel = 1;
    Run a = { .port = port_controls_defaults() };
    a.finish = 1;
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&a.fake, "Invert FFB"));
    CHECK(shown(&a.fake, "Off"));
    Run b = { .port = port_controls_defaults() };
    b.finish = 1;
    run(&b, KEYS(OPEN_FEEDBACK, 0), PADS(wheel));
    CHECK(shown(&b.fake, "On"));
    Run c = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&c, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(wheel));   /* a wheel's Invert FFB is two rows lower... */
    CHECK_EQ_INT(c.port.ffb_invert, 0);
    /* a wheel SDL does not handle as a gamepad, with no bindings of its own, is read as before: its pedals stay on their axes */
    CHECK_EQ_INT(c.port.custom, 0);
    RawPad pedals = wheel;
    pedals.axes = 6, pedals.axis[2] = 20000, pedals.axis[3] = -20000;
    const PortControls untouched = port_controls_defaults();
    const VirtualPad was = control_map_apply(&untouched, &pedals), is = control_map_apply(&c.port, &pedals);
    CHECK(memcmp(was.axis, is.axis, sizeof was.axis) == 0);
    Run e = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&e, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, LEFT, 0, HUB_DONE_FROM_TUNING), PADS(idle()));
    CHECK_EQ_INT(e.port.ffb_invert, 1);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.ffb_invert = 1, d.port.custom = 1;
    run(&d, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(wheel));   /* ...and so is its Defaults (the Rumble row is a pad's) */
    CHECK_EQ_INT(d.port.ffb_invert, -1);
}

/* W5c: a wheel's Feedback page: Steering force, Centring and Tyre slip beside the strength, Road and Impacts; #549: and Rumble; a pad sees the same rows */
static void test_a_wheels_feedback_page_has_the_force_rows(void)
{
    RawPad wheel = idle();
    wheel.wheel = 1;
    Run a = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&a, KEYS(OPEN_FEEDBACK, 0), PADS(wheel));
    CHECK(shown(&a.fake, "Force feedback") && shown(&a.fake, "Steering force") && shown(&a.fake, "Centring") && shown(&a.fake, "Tyre slip"));
    CHECK(shown(&a.fake, "Road effects") && shown(&a.fake, "Impacts") && shown(&a.fake, "Invert FFB") && shown(&a.fake, "Defaults"));
    CHECK(shown(&a.fake, "Rumble"));
    Run p = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&p, KEYS(OPEN_FEEDBACK, 0), PADS(idle()));
    CHECK(shown(&p.fake, "Rumble") && shown(&p.fake, "Steering force") && shown(&p.fake, "Centring") && shown(&p.fake, "Tyre slip"));
    Run b = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&b, KEYS(OPEN_FEEDBACK, DOWN, 0, LEFT, 0, DOWN, 0, LEFT, 0, LEFT, 0, DOWN, 0, LEFT, 0, LEFT, 0, LEFT, 0, DOWN, 0, LEFT, 0, DOWN, 0, LEFT, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(wheel));   /* then down to Done */
    CHECK_EQ_INT(b.port.ffb_strength, 30);      /* the strength row is not the one that moved */
    CHECK_EQ_INT(b.port.ffb_steer, 95);
    CHECK_EQ_INT(b.port.ffb_centring, 90);
    CHECK_EQ_INT(b.port.ffb_slip, 85);
    CHECK_EQ_INT(b.port.ffb_road, 95);
    CHECK_EQ_INT(b.port.ffb_impacts, 90);
    CHECK_EQ_INT(b.port.custom, 1);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.ffb_steer = 10, d.port.ffb_centring = 20, d.port.ffb_slip = 30, d.port.custom = 1;
    run(&d, KEYS(OPEN_FEEDBACK, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, ENTER, 0), PADS(wheel));   /* the page's Defaults, then Done */
    CHECK_EQ_INT(d.port.ffb_steer, 100);
    CHECK_EQ_INT(d.port.ffb_centring, 100);
    CHECK_EQ_INT(d.port.ffb_slip, 100);
    CHECK_EQ_INT(d.port.custom, 0);             /* nothing of the player's is left */
}

/* each pedal's response curve, Linear / Soft / Very soft as the steering's, on its own row under that pedal's end stop */
static void test_each_pedal_has_its_curve(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_PEDALS), PADS(idle()));
    CHECK(drawn_as(&r.fake, "Gas curve") != NULL && drawn_as(&r.fake, "Brake curve") != NULL);
    CHECK(shown(&r.fake, "Linear"));
    Run s = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&s, KEYS(OPEN_PEDALS, DOWN, 0, DOWN, 0, RIGHT, 0, RIGHT, 0, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, RIGHT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));
    CHECK_EQ_INT(s.port.pedal[PEDAL_GAS].linearity, VERY_SOFT_AT);   /* it stops at the softest */
    CHECK_EQ_INT(s.port.pedal[PEDAL_BRAKE].linearity, SOFT_AT);
    CHECK_EQ_INT(s.port.custom, 1);
    Run w = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    w.port.pedal[PEDAL_GAS].linearity = VERY_SOFT_AT, w.port.pedal[PEDAL_BRAKE].linearity = 150, w.port.custom = 1;
    run(&w, KEYS(OPEN_PEDALS, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* Enter goes round */
    CHECK_EQ_INT(w.port.pedal[PEDAL_GAS].linearity, LINEAR_AT);
    char text[16];
    controls_plus_tune_text(&w.port, TUNE_BRAKE_CURVE, text);
    CHECK(strcmp(text, "Soft") == 0);   /* a file's own number reads as the nearest name, and stays */
    CHECK_EQ_INT(w.port.pedal[PEDAL_BRAKE].linearity, 150);
}

static void test_the_pedals_page_has_dead_zone_and_end_stop(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_PEDALS), PADS(idle()));
    CHECK(drawn_as(&r.fake, "Gas dead zone") != NULL && drawn_as(&r.fake, "Gas end stop") != NULL);
    CHECK(drawn_as(&r.fake, "Brake dead zone") != NULL && drawn_as(&r.fake, "Brake end stop") != NULL);
    Run s = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    s.port.pedal[PEDAL_BRAKE].deadzone = 10, s.port.pedal[PEDAL_GAS].linearity = 150;
    run(&s, KEYS(OPEN_PEDALS, RIGHT, 0, DOWN, 0, LEFT, 0, DOWN, 0, DOWN, 0, RIGHT, 0, DOWN, 0, LEFT, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* past Defaults and both pedals' sliders to Done */
    CHECK_EQ_INT(s.port.pedal[PEDAL_GAS].deadzone, 5);           /* a dead zone steps up from 0 */
    CHECK_EQ_INT(s.port.pedal[PEDAL_GAS].endstop, 95);           /* an end stop from the whole travel (0 counted as 100) down a step */
    CHECK_EQ_INT(s.port.pedal[PEDAL_BRAKE].deadzone, 15);
    CHECK_EQ_INT(s.port.pedal[PEDAL_BRAKE].endstop, 95);
    CHECK_EQ_INT(s.port.custom, 1);
    Run d = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    d.port.pedal[PEDAL_GAS].deadzone = 20, d.port.pedal[PEDAL_BRAKE].endstop = 70, d.port.pedal[PEDAL_BRAKE].invert = 1, d.port.deadzone = 15, d.port.custom = 1;
    run(&d, KEYS(OPEN_PEDALS, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, DOWN, 0, DOWN, 0, ENTER, 0, HUB_DONE_FROM_TUNING), PADS(idle()));   /* the page's Defaults put the pedals back, not the steering; then the bars and Done */
    CHECK_EQ_INT(d.port.pedal[PEDAL_GAS].deadzone, 0);
    CHECK_EQ_INT(d.port.pedal[PEDAL_BRAKE].invert, 0);
    CHECK(d.port.pedal[PEDAL_BRAKE].endstop == 100 || d.port.pedal[PEDAL_BRAKE].endstop == 0);
    CHECK_EQ_INT(d.port.deadzone, 15);
    Run t = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    t.port.pedal[PEDAL_GAS].deadzone = 20, t.port.deadzone = 15, t.port.custom = 1;
    run(&t, KEYS(OPEN_TUNING, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));   /* the steering page's Defaults leave the pedals */
    CHECK_EQ_INT(t.port.deadzone, 0);
    CHECK_EQ_INT(t.port.pedal[PEDAL_GAS].deadzone, 20);
    char text[16];
    PortControls c = port_controls_defaults();
    controls_plus_tune_text(&c, TUNE_GAS_ENDSTOP, text);
    CHECK(strcmp(text, "100%") == 0);                              /* a zero-initialised end stop reads as the whole travel */
}

static void test_the_tuning_page_no_longer_lists_force(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&r, KEYS(OPEN_TUNING), PADS(idle()));
    CHECK(drawn_as(&r.fake, "Rumble") == NULL);   /* Rumble is the feedback page's */
    CHECK(drawn_as(&r.fake, "Speed sensitivity (gamepad)") != NULL);
    Run f = { .port = port_controls_defaults(), .three = 1, .finish = 1 };
    run(&f, KEYS(OPEN_FEEDBACK), PADS(idle()));
    CHECK(drawn_as(&f.fake, "Force feedback") != NULL && drawn_as(&f.fake, "Rumble") != NULL);
}

static void test_the_hub_has_keyboard_hotkeys_after_keyboard_keys_and_a_fixed_line(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    CHECK(!shown(&r.fake, "Help"));                                /* no Help section any more */
    CHECK(!shown(&r.fake, "In-race hotkeys") && !shown(&r.fake, "Hotkey buttons"));
    CHECK_EQ_INT(count_shown(&r.fake, "Default"), 5);              /* the five page rows read Default, the keyboard hotkeys' always */
    CHECK(!shown(&r.fake, "Keyboard still works with a controller selected"));   /* no footnote */
    CHECK(drawn_as(&r.fake, "Force feedback") == NULL);   /* force feedback is Controller tuning's third page */
}

static void test_keys_in_a_race_opens_the_help_page_and_done_goes_back(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .restomod = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown_as(&r.fake, "In-race hotkeys", HEADER));
    CHECK(shown(&r.fake, "Sound on and off") && shown(&r.fake, "F5") && shown(&r.fake, "Pause") && shown(&r.fake, "Esc"));
    CHECK(shown(&r.fake, "Full screen") && shown(&r.fake, "Race menu"));
    CHECK(!shown(&r.fake, "Follow car 1 to 8") && !shown(&r.fake, "Alt+Ctrl+1-8"));   /* docs/keys.md has it, this page does not */
    CHECK(!shown(&r.fake, "< 1/2 >") && !shown(&r.fake, "< 2/2 >"));
    Run d = { .port = port_controls_defaults(), .three = 1 };
    d.finish = 1;
    run(&d, KEYS(OPEN_HELP, ENTER, 0), PADS(idle()));   /* Done on the page: back at the hub */
    CHECK(count_shown(&d.fake, "Restore all defaults") >= 2);
    Run c = { .port = port_controls_defaults(), .three = 1 };
    c.finish = 1;
    run(&c, KEYS(OPEN_HELP, ESCAPE, 0), PADS(idle()));   /* Esc is the page's Cancel: back at the hub too */
    CHECK(count_shown(&c.fake, "Restore all defaults") >= 2);
}

static void test_the_help_page_rows_are_not_selectable_and_its_keys_are_dimmed(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .restomod = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HELP, DOWN, 0, UP, 0), PADS(idle()));
    const char *const keys[] = { "F1", "F2", "F3", "F5", "F6", "F7", "F8", "F9", "F12", "M", "P", "Esc", FULL_SCREEN_KEY_TEXT };
    for (size_t k = 0; k < sizeof keys / sizeof keys[0]; k++) {
        const Text *w = drawn_as(&r.fake, keys[k]);
        CHECK(w != NULL);
        if (w != NULL) CHECK_EQ_INT(w->style, STYLE_DIMMED);          /* never yellow: nothing here looks editable */
    }
    for (int i = 0; i < r.fake.drawn_count; i++)   /* no label is ever lit: Up and Down move between Done and Cancel only */
        if (strcmp(r.fake.drawn[i].text, "Sound on and off") == 0 || strcmp(r.fake.drawn[i].text, "Pause") == 0) CHECK_EQ_INT(r.fake.drawn[i].style, 0);
    CHECK(shown(&r.fake, "Sound on and off"));
    CHECK_EQ_INT(r.result, CONTROLS_PAGE_DONE);
}

static void test_the_f7_row_is_in_every_mode_with_its_label_by_mode(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .restomod = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown(&r.fake, "F7") && shown(&r.fake, "Cycle HUDs and dials on and off") && !shown(&r.fake, "Top HUD on and off"));   /* Restomod '26 */
    Run o = { .port = port_controls_defaults(), .three = 1, .hide_look_back = 0, .restomod = 0 };   /* Stock '96 or Restored '96; hide_look_back says nothing of the mode */
    o.finish = 1;
    run(&o, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown(&o.fake, "F7") && shown(&o.fake, "Top HUD on and off") && !shown(&o.fake, "Cycle HUDs and dials on and off"));   /* Stock '96 and Restored '96 */
}

static void test_the_help_page_leaves_out_the_restomod_keys_in_other_modes(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1, .restomod = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown(&r.fake, "Rear-view mirror") && shown(&r.fake, "Police radar") && shown(&r.fake, "3D render stats"));
    Run o = { .port = port_controls_defaults(), .three = 1, .restomod = 0 };
    o.finish = 1;
    run(&o, KEYS(OPEN_HELP, 0), PADS(idle()));
    CHECK(shown(&o.fake, "Sound on and off"));
    CHECK(!shown(&o.fake, "Rear-view mirror") && !shown(&o.fake, "Police radar") && !shown(&o.fake, "3D render stats"));
}

/* the keys are right aligned at the value column's edge, as "Default" and "Auto: ..." are, and clear of the labels */
static void test_the_race_keys_are_right_aligned_and_clear_of_the_labels(void)
{
    enum { VALUE_EDGE = 600, GAP = 24 };
    const int saved = char_width;
    char_width = 13;   /* the font's real width is nearer 13 a letter than the tests' 10 */
    for (int mode = 0; mode < 2; mode++) {
        Run r = { .port = port_controls_defaults(), .three = 1, .restomod = mode };
        r.finish = 1;
        run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
        int from = 0;
        for (int i = 0; i < r.fake.drawn_count; i++)
            if (strcmp(r.fake.drawn[i].text, "In-race hotkeys") == 0) from = i;
        int rows = 0;
        for (int i = from; i < r.fake.drawn_count; i++) {
            const Text *k = &r.fake.drawn[i];
            if (k->style != STYLE_DIMMED || (k->kind != PLAIN && k->kind != SMOOTH)) continue;   /* a key; its label is the cream word at the same y (the other kinds keep the last text's style) */
            rows++;
            CHECK_EQ_INT(k->x + (int32_t)strlen(k->text) * char_width, VALUE_EDGE);   /* right aligned */
            for (int j = from; j < r.fake.drawn_count; j++) {
                const Text *w = &r.fake.drawn[j];
                if (w->style == STYLE_DIMMED || w->y != k->y || w->kind == TITLE || w->kind == SUBTITLE) continue;
                CHECK(w->x + (int32_t)strlen(w->text) * char_width + GAP <= k->x);   /* a clear gap between the label and its key */
            }
        }
        CHECK(rows >= 10);
    }
    char_width = saved;
}

static void test_the_help_rows_stay_in_the_band(void)
{
    Run t = { .port = port_controls_defaults(), .three = 1 };
    t.finish = 1;
    run(&t, KEYS(OPEN_HELP, 0), PADS(idle()));
    int from = 0;   /* the hub was drawn first: the page's words start at its header */
    for (int i = 0; i < t.fake.drawn_count; i++)
        if (strcmp(t.fake.drawn[i].text, "In-race hotkeys") == 0) from = i;
    CHECK(from > 0);
    for (int i = from; i < t.fake.drawn_count; i++) {
        const Text *w = &t.fake.drawn[i];
        if (w->kind == TITLE || w->kind == SUBTITLE) continue;
        CHECK(w->y >= BAND_TOP && w->y + 21 <= BAND_BOTTOM);
    }
}

static void test_keyboard_keys_is_one_page_again(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_KEYBOARD, RIGHT, 0, LEFT, 0), PADS(idle()));
    CHECK(!shown(&r.fake, "< 1/2 >") && !shown(&r.fake, "< 2/2 >"));
    CHECK(!shown(&r.fake, "In-race hotkeys") && !shown(&r.fake, "Sound on and off"));   /* nothing of the race's keys here */
    CHECK(shown(&r.fake, "Steer left"));
}

static void test_f8_is_top_hud_layout_in_every_mode(void)
{
    for (int mode = 0; mode < 2; mode++) {
        Run r = { .port = port_controls_defaults(), .three = 1, .restomod = mode };
        r.finish = 1;
        run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
        CHECK(shown(&r.fake, "F8") && shown(&r.fake, "Top HUD layout") && !shown(&r.fake, "Top row layout"));
    }
}

/* the race's newer keys are on the keyboard hotkeys page: T (Restomod's rev counter) and Alt + Ctrl + 1 to 8 (follow a car) */
static void test_help_lists_t_and_follow_car_keys(void)
{
    for (int mode = 0; mode < 2; mode++) {
        Run r = { .port = port_controls_defaults(), .three = 1, .restomod = mode };
        r.finish = 1;
        run(&r, KEYS(OPEN_HELP, 0), PADS(idle()));
        CHECK(shown(&r.fake, "Alt+Ctrl+1 to 8") && shown(&r.fake, "Follow a car"));
        CHECK_EQ_INT(shown(&r.fake, "Rev counter on and off") && shown(&r.fake, "T"), mode);   /* Restomod only: the key does nothing elsewhere */
        CHECK_EQ_INT(shown(&r.fake, "Ghost car on and off") && shown(&r.fake, "G"), mode);     /* the time trial's ghost, Restomod only too */
        const Text *last = drawn_as(&r.fake, "Race menu");
        CHECK(last != NULL && last->y <= 424);              /* the last row ends above DONE and CANCEL (their art from y 440) */
    }
}

/* the hotkey buttons page has a row for the rev counter, its Defaults after it */
static void test_the_hotkey_page_has_the_rev_counter_row(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HOTKEYS, 0), PADS(idle()));
    CHECK(shown(&r.fake, "Rev counter"));
}

/* one blank row before Defaults on Keyboard keys, as the hub has before Restore all defaults (the extra gap is not the rows' pitch) */
static void test_keyboard_keys_has_a_gap_before_defaults(void)
{
    for (int hide = 0; hide < 2; hide++) {
        Run r = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        r.finish = 1;
        run(&r, KEYS(OPEN_KEYBOARD, 0), PADS(idle()));
        const Text *last = drawn_as(&r.fake, hide ? "Nitro" : "Look back"), *defaults = drawn_as(&r.fake, "Defaults");
        CHECK(last != NULL && defaults != NULL);
        if (last != NULL && defaults != NULL) {
            CHECK(defaults->y - last->y >= 21 + 10);          /* more than a row apart: the blank row */
            CHECK(defaults->y + 21 <= BAND_BOTTOM);          /* and still inside the page's band */
        }
    }
}

/* the pointer over Keyboard keys' Defaults row, or Down onto it, lights Defaults and not Done: the row's band is inside the band Done takes (y 405 on), and Done won the pointer. Enter on it
 * restores the keys and stays on the page */
static void test_defaults_on_the_keyboard_page_is_not_done(void)
{
    for (int hide = 0; hide < 2; hide++) {
        Run probe = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        probe.finish = 1;
        run(&probe, KEYS(OPEN_KEYBOARD, 0), PADS(idle()));
        const Text *defaults = drawn_as(&probe.fake, "Defaults");
        CHECK(defaults != NULL);
        if (defaults == NULL) continue;
        /* the mouse rests on the row */
        Run m = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        m.finish = 1;
        m.fake.track_pointer = 1, m.fake.fixed_pointer = 1, m.fake.px = 200, m.fake.py = defaults->y + 17;   /* the row's lower part: its band reaches y + 19, and Done's starts at 405 */
        run(&m, KEYS(OPEN_KEYBOARD, 0, 0, 0), PADS(idle()));
        CHECK(m.fake.defaults_lit);
        CHECK(!m.fake.done_lit);
        /* Down walks onto it (the pointer follows the selection) */
        Run d = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        d.finish = 1;
        d.fake.track_pointer = 1;
        const int rows = PKEY_COUNT - hide;
        int keys[64], n = 0;
        keys[n++] = ENTER, keys[n++] = 0;   /* open the keyboard's Assignments, the first row */
        for (int i = 0; i < rows; i++) keys[n++] = DOWN, keys[n++] = 0;
        run(&d, keys, n, PADS(idle()));
        CHECK(d.fake.defaults_lit);
        CHECK(!d.fake.done_lit);
        /* Enter there restores the keys, and the page stays: it is not Done */
        d.port.key[PKEY_NITRO] = 'Q', d.port.keys_custom = 1;
        keys[n++] = ENTER, keys[n++] = 0;
        d.fake.key_next = 0, d.fake.pad_next = 0;   /* the script again, from its start */
        run(&d, keys, n, PADS(idle()));
        CHECK(d.fake.in_page);
        CHECK(d.port.key[PKEY_NITRO] != 'Q');
    }
}

/* a page opens and closes through black, as the other menus' screens do: the screen's own opening, then one fade out and in for each change of page (the hub, a page, the hub...), and none
 * for a change inside a page */
static void test_the_pages_fade_through_black(void)
{
    Run hub = { .port = port_controls_defaults(), .three = 1 };
    hub.finish = 1;
    run(&hub, KEYS(DOWN, 0, DOWN, 0, UP, 0), PADS(idle()));
    CHECK_EQ_INT(hub.fake.fades_out, 1);   /* the opening only: a move on the hub does not fade */
    CHECK_EQ_INT(hub.fake.fades_in, 1);
    Run in = { .port = port_controls_defaults(), .three = 1 };
    in.finish = 1;
    run(&in, KEYS(OPEN_KEYBOARD, DOWN, 0, DOWN, 0), PADS(idle()));
    CHECK_EQ_INT(in.fake.fades_out, 2);    /* the opening and the page; the rows inside the page do not fade */
    CHECK_EQ_INT(in.fake.fades_in, 2);
    Run back = { .port = port_controls_defaults(), .three = 1 };
    back.finish = 1;
    run(&back, KEYS(OPEN_KEYBOARD, ESCAPE, 0), PADS(idle()));
    CHECK_EQ_INT(back.fake.fades_out, 3);  /* and back to the hub */
    CHECK_EQ_INT(back.fake.fades_in, 3);
    Run help = { .port = port_controls_defaults(), .three = 1 };
    help.finish = 1;
    run(&help, KEYS(OPEN_HELP, ENTER, 0), PADS(idle()));   /* Keyboard hotkeys, then its Done */
    CHECK_EQ_INT(help.fake.fades_out, 3);
}

/* Test is a row: four Downs from the first row land on it, and with the focus there a controller's accept and cancel (Enter and Escape with a pad button held) change nothing and do not leave, so every
 * button can be tried; the keyboard's own Escape still leaves, and Enter there opens nothing */
static void test_the_test_row_takes_the_focus_and_the_pad_buttons_do_nothing_there(void)
{
    Run on = { .port = port_controls_defaults(), .three = 1 };
    on.finish = 1;
    on.fake.hub_pads = 1;
    run(&on, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0), PADS(idle()));
    const Text *test = drawn_as(&on.fake, "Test");
    CHECK(test != NULL && test->style == 1);   /* lit: it has the focus */
    /* a pad button held: its accept (Enter) and cancel (Escape, Space) do nothing on Test, and the screen is still the hub's */
    Run held = { .port = port_controls_defaults(), .three = 1 };
    held.finish = 1;
    held.fake.hub_pads = 1;
    snprintf(held.port.pad_guid, sizeof held.port.pad_guid, "%s", "guid-a");
    run(&held, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0, ESCAPE, 0, ' ', 0), PADS(idle(), with_button(0)));
    CHECK_EQ_INT(held.result, CONTROLS_PAGE_DONE);   /* only the end of the script left it (quit), the Escape did not cancel */
    CHECK_EQ_INT(held.fake.chose_calls, 0);
    CHECK(strcmp(held.port.pad_guid, "guid-a") == 0);
    CHECK(!held.fake.in_page);
    /* the same keys with no pad button down: Escape is the keyboard's, and leaves; Enter on Test opens nothing */
    Run kb = { .port = port_controls_defaults(), .three = 1 };
    run(&kb, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ESCAPE), PADS(idle()));
    CHECK_EQ_INT(kb.result, CONTROLS_PAGE_CANCEL);
    Run en = { .port = port_controls_defaults(), .three = 1 };
    en.finish = 1;
    run(&en, KEYS(DOWN, 0, DOWN, 0, DOWN, 0, DOWN, 0, ENTER, 0), PADS(idle()));
    CHECK_EQ_INT(en.result, CONTROLS_PAGE_DONE);
    CHECK(!en.fake.in_page);
    /* on another row the pad's Escape still cancels, as before */
    Run other = { .port = port_controls_defaults(), .three = 1 };
    other.fake.hub_pads = 1;
    run(&other, KEYS(0, ESCAPE), PADS(idle(), with_button(0)));
    CHECK_EQ_INT(other.result, CONTROLS_PAGE_CANCEL);
}

/* the hub is the same in every mode: Stock '96, Restored '96 and Restomod '26 draw the same words in the same places */
static void test_the_hub_is_the_same_in_every_mode(void)
{
    Run a = { .port = port_controls_defaults(), .three = 1, .restomod = 0 }, b = { .port = port_controls_defaults(), .three = 1, .restomod = 1, .hide_look_back = 1 };
    run(&a, KEYS(ESCAPE), PADS(idle()));
    run(&b, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(a.fake.drawn_count, b.fake.drawn_count);
    for (int i = 0; i < a.fake.drawn_count && i < b.fake.drawn_count; i++) {
        CHECK(strcmp(a.fake.drawn[i].text, b.fake.drawn[i].text) == 0);
        CHECK(a.fake.drawn[i].x == b.fake.drawn[i].x && a.fake.drawn[i].y == b.fake.drawn[i].y && a.fake.drawn[i].style == b.fake.drawn[i].style);
    }
}

/* the hub's triangles sit on the text of their rows: the middle of a triangle is the middle of the letters (graver18's capitals are y 5..21 of the line, middle 13) */
static void test_the_triangles_are_level_with_their_rows(void)
{
    enum { LETTERS_MIDDLE = 13 };
    Run r = { .port = port_controls_defaults(), .three = 1 };
    run(&r, KEYS(ESCAPE), PADS(idle()));
    const char *const rows[] = { "Assignments", "Hotkeys", "Assignments", "Tuning", "Hotkeys" };   /* from the top */
    int above = 0;
    CHECK_EQ_INT(r.fake.arrows, 5);
    for (int i = 0; i < 5 && i < r.fake.arrows; i++) {
        const Text *w = row_between(&r.fake, rows[i], above, 420);
        CHECK(w != NULL);
        if (w == NULL) return;
        above = w->y;
        CHECK_EQ_INT(r.fake.arrow_y[i] + r.fake.arrow_h[i] / 2, w->y + LETTERS_MIDDLE);
    }
}

/* the tuning page's Defaults: a blank row before it, more than the group's gap alone */
/* pad-only play, slice 3: the hotkey buttons page, a row for each in-race hotkey with no default button */
static void test_the_hotkey_page_binds_a_hotkey_and_the_hub_says_changed(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HOTKEYS, DOWN, 0, ENTER, 0, 0), PADS(idle(), idle(), with_button(7)));   /* the second row, Police radar: a button pressed */
    CHECK_EQ_INT(r.port.bind[ACT_RADAR][0].kind, SRC_BUTTON);
    CHECK_EQ_INT(r.port.bind[ACT_RADAR][0].index, 7);
    CHECK_EQ_INT(r.port.bind[ACT_MIRROR][0].kind, SRC_NONE);
    CHECK_EQ_INT(r.port.custom, 1);
    CHECK(shown(&r.fake, "Rear-view mirror") && shown(&r.fake, "Police radar") && shown(&r.fake, "Dash map") && shown(&r.fake, "In-race hotkeys"));
    CHECK(shown(&r.fake, "Pause") && shown(&r.fake, "Race menu"));   /* the race's keys, not the car's */
    Run h = { .port = port_controls_defaults(), .three = 1 };
    h.port.bind[ACT_REPLAY][0] = (ControlSource){ SRC_BUTTON, 7, 0, 0 }, h.port.custom = 1;
    run(&h, KEYS(ESCAPE), PADS(idle()));
    CHECK_EQ_INT(count_shown(&h.fake, "Changed"), 1);   /* the hotkey buttons only: Controller buttons stay Default */
    CHECK_EQ_INT(count_shown(&h.fake, "Default"), 4);
}

static void test_the_hotkey_page_defaults_and_cancel(void)
{
    Run d = { .port = port_controls_defaults(), .three = 1 };
    d.finish = 1;
    d.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
    d.port.bind[ACT_DASH_MAP][0] = (ControlSource){ SRC_BUTTON, 7, 0, 0 }, d.port.custom = 1;
    int keys[80], n = 0;
    for (int i = 0; i < 7; i++) keys[n++] = DOWN, keys[n++] = 0;
    keys[n++] = ENTER, keys[n++] = 0;
    for (int i = 0; i < ACT_MENU_ACCEPT - ACT_MIRROR + 2; i++) keys[n++] = DOWN, keys[n++] = 0;   /* Pause and Race menu are here too */
    keys[n++] = ENTER, keys[n++] = 0;   /* Defaults, the row after the hotkeys */
    run(&d, keys, n, PADS(idle()));
    CHECK_EQ_INT(d.port.bind[ACT_DASH_MAP][0].kind, SRC_NONE);
    CHECK_EQ_INT(d.port.bind[ACT_GAS][0].kind, SRC_BUTTON);   /* the driving buttons are the other page's */
    CHECK_EQ_INT(d.port.custom, 1);
    Run c = { .port = port_controls_defaults(), .three = 1 };
    c.finish = 1;
    run(&c, KEYS(OPEN_HOTKEYS, ENTER, 0, 0, DONE_ROW, HUB_DONE_FROM_HOTKEYS), PADS(idle(), idle(), with_button(7)));
    CHECK_EQ_INT(c.port.bind[ACT_MIRROR][0].index, 7);   /* Done keeps it */
    Run x = { .port = port_controls_defaults(), .three = 1 };
    x.finish = 1;
    run(&x, KEYS(OPEN_HOTKEYS, ENTER, 0, 0, CANCEL_ROW, HUB_DONE_FROM_HOTKEYS), PADS(idle(), idle(), with_button(7)));
    CHECK_EQ_INT(x.port.bind[ACT_MIRROR][0].kind, SRC_NONE);   /* Cancel puts it back */
}

static void test_the_hotkey_rows_stay_in_their_band(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_HOTKEYS, 0), PADS(idle()));
    const Text *const first = drawn_as(&r.fake, "Rear-view mirror"), *const last = drawn_as(&r.fake, "Rev counter"), *const defaults = drawn_as(&r.fake, "Defaults");
    CHECK(first != NULL && last != NULL && defaults != NULL);
    if (first != NULL && last != NULL && defaults != NULL) CHECK(first->y >= 100 && last->y > first->y && defaults->y > last->y && defaults->y + 21 <= 430);
}

static void test_the_tuning_page_has_a_gap_before_defaults(void)
{
    Run r = { .port = port_controls_defaults(), .three = 1 };
    r.finish = 1;
    run(&r, KEYS(OPEN_TUNING, 0), PADS(idle()));
    const Text *last = drawn_as(&r.fake, "Speed sensitivity (gamepad)"), *defaults = drawn_as(&r.fake, "Defaults");
    CHECK(last != NULL && defaults != NULL);
    if (last != NULL && defaults != NULL) {
        CHECK(defaults->y - last->y >= 28 + 8 + 10);   /* the pitch, the group's gap and the blank row */
        CHECK(defaults->y + 21 <= BAND_BOTTOM);
    }
}

/* Controller buttons has its own Defaults row after the actions, a blank row's worth below the last one and inside the band; the pointer on it lights it and not Done (as the keyboard's:
 * its band is inside the one Done takes). Enter on it puts the bindings back, and only them: the tuning, the keyboard's keys and the device stay as they are. The page stays */
static void test_controller_buttons_has_a_defaults_row(void)
{
    for (int hide = 0; hide < 2; hide++) {
        Run probe = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        probe.finish = 1;
        run(&probe, KEYS(OPEN_BUTTONS, 0), PADS(idle()));
        const Text *last = drawn_as(&probe.fake, hide ? "Nitro" : "Look back"), *defaults = drawn_as(&probe.fake, "Defaults");
        CHECK(last != NULL && defaults != NULL);
        if (last == NULL || defaults == NULL) continue;
        CHECK(defaults->y - last->y >= 21 + 10);   /* more than a row apart: the blank row */
        CHECK(defaults->y + 21 <= BAND_BOTTOM);
        Run m = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        m.finish = 1;
        m.fake.track_pointer = 1, m.fake.fixed_pointer = 1, m.fake.px = 200, m.fake.py = defaults->y + 17;
        run(&m, KEYS(OPEN_BUTTONS, 0, 0, 0), PADS(idle()));
        CHECK(m.fake.defaults_lit);
        CHECK(!m.fake.done_lit);
        /* Down from the first action reaches it, and Enter restores the bindings alone */
        Run d = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        d.finish = 1;
        d.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
        d.port.deadzone = 20, d.port.keys_custom = 1, d.port.key[PKEY_LEFT] = SC_Q, d.port.custom = 1;
        snprintf(d.port.pad_guid, sizeof d.port.pad_guid, "AA");
        int keys[80], n = 0;
        const int rows = ACT_MIRROR - 3 - hide;   /* not Analog steering, Pause or Race menu */
        for (int i = 0; i < 5; i++) keys[n++] = DOWN, keys[n++] = 0;   /* the hub's Buttons row, with Device type, Test and Keyboard hotkeys before it */
        keys[n++] = ENTER, keys[n++] = 0;
        for (int i = 0; i < rows; i++) keys[n++] = DOWN, keys[n++] = 0;
        keys[n++] = ENTER, keys[n++] = 0;
        run(&d, keys, n, PADS(idle()));
        CHECK(d.fake.in_page);
        CHECK_EQ_INT(d.port.bind[ACT_GAS][0].kind, SRC_AXIS_POS);   /* the default gas again */
        CHECK_EQ_INT(d.port.deadzone, 20);
        CHECK_EQ_INT(d.port.keys_custom, 1);
        CHECK_EQ_INT(d.port.key[PKEY_LEFT], SC_Q);
        CHECK(strcmp(d.port.pad_guid, "AA") == 0);
        CHECK_EQ_INT(d.port.custom, 1);   /* the tuning is still the player's */
        /* with the tuning at its defaults too, nothing of the player's is left */
        Run c = { .port = port_controls_defaults(), .three = 1, .hide_look_back = hide };
        c.finish = 1;
        c.port.bind[ACT_GAS][0] = (ControlSource){ SRC_BUTTON, 9, 0, 0 };
        c.port.custom = 1;
        run(&c, keys, n, PADS(idle()));
        CHECK_EQ_INT(c.port.bind[ACT_GAS][0].kind, SRC_AXIS_POS);
        CHECK_EQ_INT(c.port.custom, 0);
    }
}

/* a wheel turned a few degrees from the centre moves the input bar in proportion: the bar reads the wheel's fine steering, not the car's 33 steps (which left it at 0 until the turn
 * caught the first step and then jumped) */
static void test_a_small_wheel_turn_moves_the_steering_bar_in_proportion(void)
{
    PortControls c = port_controls_defaults();
    RawPad w = idle_wheel();
    w.wheel_turn = 360;   /* the wheel's own turn is the player's rotation: the whole axis is the full steer */
    for (int i = 0; i < 4; i++) {
        static const int PERCENT[4] = { 2, 4, 8, 20 };
        w.axis[0] = (int16_t)(32767 * PERCENT[i] / 100);
        const int right = controls_plus_bar(&c, &w, BAR_STEER);
        CHECK(right >= PERCENT[i] - 1 && right <= PERCENT[i] + 1);
        w.axis[0] = (int16_t)(-32768 * PERCENT[i] / 100);
        const int left = controls_plus_bar(&c, &w, BAR_STEER);
        CHECK(left <= -(PERCENT[i] - 1) && left >= -(PERCENT[i] + 1));
    }
}

int main(void)
{
    test_a_small_wheel_turn_moves_the_steering_bar_in_proportion();
    test_the_hub_opens_first();
    test_the_hub_is_two_groups();
    test_the_hub_has_keyboard_hotkeys_after_keyboard_keys_and_a_fixed_line();
    test_the_feedback_page_has_force_and_rumble();
    test_the_feedback_page_warns_of_forces_past_the_top();
    test_the_feedback_page_has_road_and_impacts();
    test_the_feedback_page_inverts_a_wheels_forces();
    test_a_wheels_feedback_page_has_the_force_rows();
    test_the_tuning_page_no_longer_lists_force();
    test_each_pedal_has_its_curve();
    test_the_pedals_page_has_dead_zone_and_end_stop();
    test_keys_in_a_race_opens_the_help_page_and_done_goes_back();
    test_the_help_page_rows_are_not_selectable_and_its_keys_are_dimmed();
    test_the_f7_row_is_in_every_mode_with_its_label_by_mode();
    test_the_help_page_leaves_out_the_restomod_keys_in_other_modes();
    test_the_race_keys_are_right_aligned_and_clear_of_the_labels();
    test_the_help_rows_stay_in_the_band();
    test_keyboard_keys_is_one_page_again();
    test_f8_is_top_hud_layout_in_every_mode();
    test_keyboard_keys_has_a_gap_before_defaults();
    test_the_hub_is_the_same_in_every_mode();
    test_the_triangles_are_level_with_their_rows();
    test_the_tuning_page_has_a_gap_before_defaults();
    test_controller_buttons_has_a_defaults_row();
    test_the_device_row_in_each_state();
    test_a_capture_takes_the_device_that_moves();
    test_left_and_right_step_through_auto_and_the_devices();
    test_the_last_row_opens_the_controls_folder();
    test_the_device_row_shows_that_device_s_own_controls();
    test_cancel_puts_the_device_back_and_done_keeps_it();
    test_the_defaults_keep_the_device();
    test_the_hub_says_default_or_changed();
    test_the_hotkey_page_binds_a_hotkey_and_the_hub_says_changed();
    test_the_hotkey_page_defaults_and_cancel();
    test_the_hotkey_rows_stay_in_their_band();
    test_the_test_row_follows_the_pad();
    test_each_row_opens_its_page();
    test_done_on_a_page_keeps_its_changes_and_goes_up();
    test_cancel_on_a_page_undoes_only_that_page();
    test_cancel_at_the_hub_leaves_for_the_caller_to_undo();
    test_restore_all_defaults();
    test_the_idle_deadline_and_quit_are_done_for_the_whole_screen();
    test_left_and_right_do_nothing_on_the_hub();
    test_tuning_stays_in_range();
    test_the_input_bars_read_what_the_game_would();
    test_nitro_and_look_back_rows_say_when_they_work();
    test_the_mode_hides_look_back();
    test_a_wheel_has_the_menu_rows();
    test_a_gamepad_mapped_wheel_has_no_menu_rows();
    test_a_rebind_is_played_with_at_once();
    test_a_cancelled_rebind_is_taken_back_at_once();
    test_a_wheel_captures_menu_accept();
    test_a_wheel_gives_menu_accept_a_race_button();
    test_a_menu_default_taken_by_the_other_is_not_listed();
    test_the_end_stop_row_steps_between_50_and_100();
    test_the_curve_row_cycles_the_named_curves();
    test_the_speed_sensitivity_row_steps_between_0_and_100();
    test_the_wheel_rotation_row_steps_between_180_and_900();
    test_every_device_sees_the_rotation_row();
    test_the_device_type_row();
    test_a_pad_steps_the_rotation();
    test_a_wheels_curve_row_is_linear_soft_very_soft();
    test_enter_captures_a_stick_for_both_ways_of_steering();
    test_the_prompt_gives_way_to_a_long_label();
    test_escape_in_a_capture_assigns_nothing();
    test_nothing_for_a_while_assigns_nothing();
    test_a_held_button_is_not_a_press();
    test_no_pad_waits_and_says_so();
    test_a_source_moves_from_the_action_that_had_it();
    test_enter_replaces_and_insert_adds();
    test_delete_clears();
    test_an_edit_makes_the_pad_custom();
    test_the_tuning_page();
    test_the_tuning_rows_clear_the_percent_sign();
    test_the_buttons_and_hotkeys_rows_do_not_cut_each_other();
    test_help_lists_t_and_follow_car_keys();
    test_the_hotkey_page_has_the_rev_counter_row();
    test_the_keyboard_and_buttons_pages_match();
    test_tuning_defaults_leave_the_bindings();
    test_a_wheel_shows_its_own_numbers();
    test_no_panel_and_no_key_hint();
    test_the_tuning_page_draws_the_bars_with_a_pad();
    test_the_tuning_has_three_pages();
    test_the_three_tuning_pages_are_one_visit();
    test_the_stick_moves_nothing_on_the_bars();
    test_each_feedback_row_tries_its_own_effect();
    test_the_feedback_test_uses_the_screen_s_value();
    test_the_mouse_tries_a_row_on_its_test_word();
    test_the_tuning_pages_name_the_device_under_the_title();
    test_the_test_word_follows_the_values();
    test_defaults_is_its_own_block();
    test_the_bars_show_travel_dead_zone_and_end_stop();
    test_full_lock_reads_one_hundred();
    test_the_input_test_looks_like_the_audio_sliders();
    test_the_fill_moves_as_configured_and_stops_at_the_end_stop();
    test_the_screen_stays_after_the_feedback_test();
    test_the_screen_stays_after_a_capture_timed_out();
    test_the_page_indicator_advances();
    test_each_page_triangle_lights_under_the_mouse();
    test_the_bars_are_drawn_empty_without_a_pad();
    test_the_end_stop_stays_above_the_dead_zone();
    test_the_pedal_sliders_do_not_touch();
    test_each_pedal_slider_has_its_own_focus();
    test_the_mouse_reaches_each_pedal_slider();
    test_the_clean_background_and_the_title();
    test_headers_and_labels_use_the_port_ops();
    test_the_rows_stay_in_their_band();
    test_the_keyboard_page_shows_the_exe_keys_and_says_so();
    test_a_key_is_assigned_to_a_row();
    test_a_key_another_row_had_is_swapped_with_it();
    test_escape_in_a_key_capture_assigns_nothing();
    test_a_key_held_when_the_capture_began_is_not_a_press();
    test_the_games_own_keys_are_refused();
    test_delete_leaves_a_key_with_none_and_defaults_gives_config_dats_back();
    test_the_pad_defaults_leave_the_keyboard_alone();
    test_a_remapped_key_reaches_the_race();
    test_defaults_on_the_keyboard_page_is_not_done();
    test_the_pages_fade_through_black();
    test_the_test_row_takes_the_focus_and_the_pad_buttons_do_nothing_there();
    return TEST_REPORT();
}
