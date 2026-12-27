/* the fake ops, the rig and the script helpers of test_extras_menu.c and the files split from it, shared (each is its own executable, so
 * the functions are static inline) */
#ifndef TNFS_EXTRAS_RIG_H
#define TNFS_EXTRAS_RIG_H

#include "game/frontend/extras_menu.h"
#include "game/race/car_registry.h"
#include "game/sys/port_extras.h"
#include "game/sys/port_profile.h"
#include "test.h"

#include "game/platform/platform.h"

#include <string.h>

/* port_extras_load/save reads / writes user/extras.cfg through the platform; the test has no file */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }

enum { ENTER = 0xd, ESCAPE = 0x1b, SPACE = 0x20, UP = 0x4800, LEFT = 0x4b00, RIGHT = 0x4d00, DOWN = 0x5000,
       PAGE_DOWN = 0x5100 };
/* the player's hand in a key script, read where a key would be and answered as no key: AT(x, y) puts the pointer
 * there, CLICK has the left button down at the next poll (and up again after it), IDLE is a pass with nothing */
enum { SCRIPT_AT = 0x40000000, SCRIPT_CLICK = 0x20000000, IDLE = 0x10000000, FREEZE = 0x08000000, SCRIPT_RCLICK = 0x04000000 };   /* FREEZE: the screen draws nothing more once this key is read (the page the key leaves is the page looked at) */
#define AT(x, y) (SCRIPT_AT | ((x) << 12) | (y))
#define CLICK SCRIPT_CLICK
#define RCLICK SCRIPT_RCLICK   /* the right button down at the next poll, and up after it */
/* the game's text styles (text.h): 0 cream, 1 yellow, 2 red, 3 white */
enum { STYLE_CREAM = 0, STYLE_YELLOW = 1, STYLE_RED = 2, STYLE_DIM = 4 };

static int rig_held_named;   /* a test named its held rows (hold_level / hold_rows below); a run ends it, so the next test starts from the default */

typedef struct Fake {
    const int *keys;
    int key_count, key_next;
    int saves;
    int log_opens;   /* the Open the log folder row's action, run */
    int repo_opens;   /* the Star us on GitHub row's action, run */
    PortExtras saved;
    int16_t saved_unlock;
    char drawn[512][80];
    int drawn_count;
    int32_t style_of[512];   /* the style each word was drawn in */
    int32_t y_of[512];       /* and where, so a column can be checked */
    int smooth_draws;        /* words drawn through the background-restoring (smooth) op */
    int fade_ins;            /* times the screen's own palette was put on the display */
    int fade_outs;           /* times the display was faded out on the way out */
    int blits;               /* times a picture was drawn into the backbuffer */
    int flips;               /* times the page was presented, so the fade's place in the run is known */
    int pixels_drawn_before_fade_in;  /* the page was drawn before the palette went on the display */
    int style_rebuilds;      /* times the styles were rebuilt for the screen's palette */
    int styles_faded;        /* the rebuilds that came after the palette had already gone on */
    char events[16];         /* the order of the fades and the flips: I fade in, O fade out, F flip */
    int event_count;
    int pointer_in_nav;
    int32_t px, py;   /* where the pointer is: the screen's own moves and the script's AT; (0, 0) is on nothing */
    int click;        /* the left button down at the next poll */
    int clicks;       /* clicks the screen took (pointer_click) */
    int bgnd_asks;   /* how many times the screen asked for the clean background */
    int panel_after_bgnd;   /* the background was put on the screen */
    int panel_before_bgnd;  /* the dark panel was drawn before it, over the caller's picture */
    int bgnd_ok;          /* what config_bgnd_load gives: 0 as if the CD had none */
    int panels;           /* dark panels drawn */
    int titles;           /* titles drawn through the title op */
    int headers;          /* headers drawn through the header op */
    int32_t header_width; /* the last one's underline */
    int resets;           /* Restore's actions run */
    int hold;             /* a key a hand holds: each key of the script reads down this many times in a row (0: once), the loop 10 ms a read */
    int held_key, held_left;
    int gap;                         /* with hold: reads of no key after the script, so the hand is up before the Escape */
    int32_t clock_ms, ticks_at_ms;   /* with hold: the time the reads took, and where the screen last asked how long it was */
    int lit_y[256], lit_count;   /* where the words drawn lit (yellow) were since the page last changed: a held row's must not be here */
    char first_header[40];   /* the first group header of the last frame: a new one is a new page, and what was lit on the last is forgotten */
    int header_first;
    char last_header[40];   /* the words the header op drew last */
    int32_t last_header_y;
    int with_arrows;   /* the indicator's triangles drawn as masks (plus_arrow), not as "< 1/3 >" */
    int footer[4];     /* lit at the last draw: Done, the left triangle, the right one, Cancel */
    int frozen;        /* the script's last key was read: what the screen draws after it (the hub it returns to on that Escape) is not the page the test looks at */
} Fake;

static inline int32_t f_key(void *ctx)
{
    Fake *f = ctx;
    if (f->hold > 0) {
        f->clock_ms += 10;
        if (f->held_left > 0) return f->held_left--, f->held_key;
    }
    if (f->hold > 0 && f->key_next >= f->key_count && f->gap < 30) return f->gap++, 0;
    if (f->key_next >= f->key_count) f->frozen = 1;   /* the script is spent: the screen has drawn the last of what it did */
    int k = f->key_next < f->key_count ? f->keys[f->key_next++] : ESCAPE;
    if (k & FREEZE) f->frozen = 1, k &= ~FREEZE;
    if (f->key_next >= f->key_count && k == ESCAPE) f->frozen = 1;   /* the script's own last Escape: the hub it returns to is not the page looked at */
    if (f->hold > 0 && f->key_next >= f->key_count && k == ESCAPE && f->gap >= 30) f->gap = 0;   /* a hand lets go between two Escapes: one leaves a sub-screen, the next the hub */
    if (f->hold > 0 && !(k & (SCRIPT_AT | SCRIPT_CLICK | SCRIPT_RCLICK | IDLE))) f->held_key = k, f->held_left = f->hold - 1;
    if (k & SCRIPT_AT) f->px = (k >> 12) & 0xfff, f->py = k & 0xfff;
    if (k == SCRIPT_CLICK) f->click = 1;
    if (k == SCRIPT_RCLICK) f->click = 2;
    return k & (SCRIPT_AT | SCRIPT_CLICK | SCRIPT_RCLICK | IDLE) ? 0 : k;
}
static inline void f_styles(void *ctx)
{
    Fake *f = ctx;
    f->style_rebuilds++;
    /* the styles are a ramp matched to the palette on the display, so a rebuild that comes before the screen's own
     * palette has gone on rebuilds them from the caller's -- which is a different menu's menu */
    if (f->fade_ins > 0) f->styles_faded++;
}
static inline int32_t f_ticks(void *ctx)
{
    Fake *f = ctx;
    if (f->hold == 0) return 100;
    const int32_t ticks = (f->clock_ms - f->ticks_at_ms) / 10;   /* 100 ticks a second, since the last ask */
    f->ticks_at_ms = f->clock_ms;
    return ticks;
}
/* an ID to renew: New usage ID is a row that can change (without one it is held, and the keys go past it) */
static inline int f_usage_id_there(void *ctx, char out[33]) { (void)ctx; strcpy(out, "0123456789abcdef0123456789abcdef"); return 1; }
static inline int32_t f_zero(void *ctx) { (void)ctx; return 0; }
static inline void f_void(void *ctx) { (void)ctx; }
static inline void f_one(void *ctx, int32_t v) { (void)ctx, (void)v; }
static inline void f_move(void *ctx, int32_t x, int32_t y)
{
    Fake *f = ctx;
    f->px = x, f->py = y;
}
static inline int32_t f_art(void *ctx, const char *name) { (void)ctx, (void)name; return 1; }
static const uint8_t *f_shape(void *ctx, int32_t bank, const char *tag)
{
    static uint8_t shape[16];
    Fake *f = ctx;
    (void)bank;
    if (strncmp(tag, "Don", 3) == 0) f->footer[0] = tag[3] == 'l';
    if (strncmp(tag, "Can", 3) == 0) f->footer[3] = tag[3] == 'l';
    return shape;
}
static inline int32_t f_arrow_size(void *ctx, int32_t right, int32_t *w, int32_t *h)
{
    (void)ctx, (void)right;
    *w = 8, *h = 10;
    return 1;
}
static inline void f_arrow(void *ctx, int32_t right, int32_t lit, int32_t x, int32_t y)
{
    (void)x, (void)y;
    ((Fake *)ctx)->footer[1 + (right != 0)] = lit != 0;
}
static inline void f_palette(void *ctx, uint8_t *rgb, int32_t first, int32_t count, const uint8_t *src, int32_t mode)
{
    (void)ctx, (void)rgb, (void)first, (void)count, (void)src, (void)mode;
}
static inline int32_t f_in_rect(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1)
{
    Fake *f = ctx;
    return x0 <= f->px && f->px <= x1 && y0 <= f->py && f->py <= y1;
}
/* The screen starts a redraw by putting the caller's picture up, so that is where the log of words begins again:
 * the rig keeps the last frame the screen drew, which is the page as it stands, not every page it passed through. */
static inline void f_select(void *ctx, int32_t picture)
{
    Fake *f = ctx;
    (void)picture;
    if (f->frozen) return;
    f->drawn_count = 0;
    f->header_first = 1;
    f->smooth_draws = 0;
}
/* the clean background, asked for once as the screen opens (config_bgnd_load takes about half a second) */
static inline int32_t f_bgnd(void *ctx, uint8_t *pixels, uint8_t *palette)
{
    Fake *f = ctx;
    f->bgnd_asks++;
    memset(pixels, 0x2a, EXTRAS_BGND_W * EXTRAS_BGND_H);
    memset(palette, 0x10, 768);
    return f->bgnd_ok;
}
static inline int32_t f_bgnd_shape(void *ctx, const uint8_t *pixels, const uint8_t *palette)
{
    Fake *f = ctx;
    (void)pixels, (void)palette;
    f->panel_after_bgnd = 1;   /* the background is down; whatever is drawn next lands on it */
    return 1;
}
static inline void f_blit(void *ctx, const uint8_t *shape)
{
    (void)shape;
    ((Fake *)ctx)->blits++;
}
static inline int32_t f_picture(void *ctx, int32_t picture) { (void)ctx; return picture; }
/* the present: from here the frame is on the display, which is what says whether the palette was already on it */
static inline void f_flip(void *ctx)
{
    Fake *f = ctx;
    f->flips++;
    f->events[f->event_count < 16 ? f->event_count++ : 15] = 'F';
}
static inline void f_fade_in(void *ctx, int32_t first, int32_t count, const uint8_t *rgb)
{
    (void)first, (void)count, (void)rgb;
    Fake *f = ctx;
    f->fade_ins++;
    /* where it fell in the run: the page must already be drawn when the palette goes on */
    if (f->blits > 0) f->pixels_drawn_before_fade_in = 1;
    f->events[f->event_count < 16 ? f->event_count++ : 15] = 'I';
}
static inline void f_fade_out(void *ctx, int32_t first, int32_t count)
{
    (void)first, (void)count;
    Fake *f = ctx;
    f->fade_outs++;
    f->events[f->event_count < 16 ? f->event_count++ : 15] = 'O';
}
static inline int32_t f_buttons(void *ctx)
{
    Fake *f = ctx;
    const int down = f->click;
    f->click = 0;
    return down;
}
static inline void f_click(void *ctx) { ((Fake *)ctx)->clicks++; }
static inline void f_text(void *ctx, int32_t style, const char *text, int32_t x, int32_t y)
{
    Fake *f = ctx;
    (void)x;
    if (f->frozen) return;
    if (style == STYLE_YELLOW && f->lit_count < 256) f->lit_y[f->lit_count++] = y;
    if (f->drawn_count < 512) {
        snprintf(f->drawn[f->drawn_count], sizeof f->drawn[0], "%s", text);
        f->style_of[f->drawn_count] = style;
        f->y_of[f->drawn_count] = y;
        f->drawn_count++;
    }
}
/* the smooth draw: the op that puts the clean background back under the letters before writing them, which the whole
 * page needs since every redraw repaints all of it */
static inline void f_text_smooth(void *ctx, int32_t style, const char *text, int32_t x, int32_t y)
{
    ((Fake *)ctx)->smooth_draws++;
    f_text(ctx, style, text, x, y);
}
static inline int32_t f_text_width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * 10; }
static inline void f_panel(void *ctx, const uint8_t *rgb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t framed)
{
    Fake *f = ctx;
    (void)rgb, (void)x0, (void)y0, (void)x1, (void)y1, (void)framed;
    if (f->bgnd_asks == 0) f->panel_before_bgnd++;
    f->panels++;
}
/* the header op: recorded with the words, as the red they replace */
static inline void f_header(void *ctx, const char *text, int32_t x, int32_t y, int32_t width)
{
    Fake *f = ctx;
    f->headers++;
    f->header_width = width;
    f->last_header_y = y;
    snprintf(f->last_header, sizeof f->last_header, "%s", text);
    if (f->header_first) {
        f->header_first = 0;
        if (strcmp(f->first_header, text) != 0) f->lit_count = 0, snprintf(f->first_header, sizeof f->first_header, "%s", text);
    }
    f_text(ctx, 2, text, x, y);
}
/* the subtitle op (a sub-screen's name): a new name is a new page, so the lit words of the last one are forgotten */
static inline void f_subtitle(void *ctx, const char *text, int32_t x, int32_t y)
{
    Fake *f = ctx;
    if (strcmp(f->first_header, text) != 0) f->lit_count = 0, snprintf(f->first_header, sizeof f->first_header, "%s", text);
    f->titles++;
    f->header_first = 0;   /* the subtitle names the page: a group header under it is not a new one */
    f_text(ctx, 2, text, x, y);
}
/* the title op: recorded with the words, in red */
static inline void f_title(void *ctx, const char *text, int32_t x, int32_t y)
{
    ((Fake *)ctx)->titles++;
    f_text(ctx, 2, text, x, y);
}
static inline void f_open_log(void *ctx)
{
    Fake *f = ctx;
    f->log_opens++;
}
static inline void f_open_repo(void *ctx)
{
    Fake *f = ctx;
    f->repo_opens++;
}
static inline void f_save(void *ctx, const PortExtras *e, int16_t unlock)
{
    Fake *f = ctx;
    f->saves++;
    f->saved = *e;
    f->saved_unlock = unlock;
}

static inline int shown(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i], text) == 0) return 1;
    return 0;
}

/* the style `text` was drawn in, -1 if it was never drawn */
static inline int32_t style_in(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i], text) == 0) return f->style_of[i];
    return -1;
}

/* a row the last frame drew dimmed (held) was lit at some time in the run: the keys and the pointer must go past it */
static inline int held_was_lit(const Fake *f)
{
    for (int i = 0; i < f->drawn_count; i++) {
        if (f->style_of[i] != STYLE_DIM) continue;
        for (int j = 0; j < f->lit_count; j++)
            if (f->lit_y[j] == f->y_of[i]) return 1;
    }
    return 0;
}

/* the y `text` was drawn at, -1 if it was never drawn */
static inline int32_t y_in(const Fake *f, const char *text)
{
    for (int i = 0; i < f->drawn_count; i++)
        if (strcmp(f->drawn[i], text) == 0) return f->y_of[i];
    return -1;
}

/* one line of the front-end font, graver18 at 1/1, rounded up generously: the page has to fit between the title and
 * the DONE/CANCEL band, and the text's own height is what decides whether it does */
enum { LINE = 20 };

/* the pitch the rows are set at (extras_menu.c's ROW_PITCH): the spacing between two rows of a group */
enum { PITCH = 24 };

static inline void f_reset(void *ctx, PortExtras *e)
{
    Fake *f = ctx;
    f->resets++;
    e->units = UNITS_MPH;   /* what the mode's values have */
}

typedef struct Rig {
    Fake fake;
    PortExtras e;
    int16_t unlock;
    PortExtras saved;
    int16_t saved_unlock;
    int profile;
    const Edition *edition;   /* dep59 step 4: the edition in use, NULL the standard one */
    int host_game;            /* a guest in a host's game */
    const SessionRules *host;   /* the host's rules, NULL when none came */
} Rig;

static inline void setup(Rig *r)
{
    memset(r, 0, sizeof *r);
    r->profile = PROFILE_RESTOMOD;   /* the mode that leaves every row free */
    r->e = port_extras_defaults();
    r->unlock = 0;
    r->fake.bgnd_ok = 1;   /* the CD has the configuration screens */
}

static inline void run_with(Rig *r, const int *keys, int count, void (*smooth)(void *, int32_t, const char *, int32_t,
                                                                        int32_t))
{
    r->fake.keys = keys;
    r->fake.key_count = count;
    const ExtrasMenuOps ops = {
        .pointer_move_to = f_move, .load_art = f_art, .shape = f_shape, .palette_set = f_palette,
        .pointer_in_rect = f_in_rect, .select = f_select, .blit_own = f_blit, .picture_shape = f_picture,
        .select_default = f_void, .pointer_hide = f_void, .flip = f_flip, .pointer_show = f_void,
        .pointer_buttons = f_buttons, .text_styles = f_styles, .fade_in = f_fade_in, .deadline_set = f_one,
        .fade_out = f_fade_out,
        .deadline_passed = f_zero, .sound = f_one, .ticks = f_ticks, .pointer_activate_if_moved = f_void,
        .key = f_key, .pointer_click = f_click, .pointer_off = f_void, .music = f_void,
        .plus_text = f_text, .plus_text_width = f_text_width, .plus_panel = f_panel,
        .plus_bgnd = f_bgnd, .plus_bgnd_shape = f_bgnd_shape,
        .plus_text_smooth = smooth, .plus_title = f_title, .plus_subtitle = f_subtitle, .plus_header = f_header,
        .extras_save = f_save, .ctx = &r->fake, .open_log_folder = f_open_log, .profile = r->profile, .reset_profile = f_reset,
        .open_repo = f_open_repo, .edition = r->edition, .host_game = r->host_game, .host = r->host,
        .usage_id = f_usage_id_there,
        .plus_arrow_size = r->fake.with_arrows ? f_arrow_size : NULL, .plus_arrow = r->fake.with_arrows ? f_arrow : NULL };
    (void)extras_menu_run(&r->e, &r->unlock, 1, &ops);
    rig_held_named = 0;
}

static inline void run(Rig *r, const int *keys, int count) { run_with(r, keys, count, f_text_smooth); }

/* DOWN `count` times, appended to keys from n on; returns the new count */
static inline int downs(int *keys, int n, int count)
{
    for (int i = 0; i < count; i++) keys[n++] = DOWN;
    return n;
}

/* the rows are on five sub-screens (EXTRAS_SCREEN); a "page" here is a sub-screen. The three actions (log folder, Star us, Restore profile
 * defaults) are on the hub: page_of is -1 for them */
static inline int page_of(int row)
{
    for (int s = 0; s < EXTRAS_SCREENS; s++)
        for (int i = 0; i < EXTRAS_SCREEN[s].count; i++)
            if (EXTRAS_SCREEN[s].rows[i] == row) return s;
    return -1;
}
/* a row's index on its own sub-screen */
static inline int index_of(int row)
{
    const int s = page_of(row);
    for (int i = 0; s >= 0 && i < EXTRAS_SCREEN[s].count; i++)
        if (EXTRAS_SCREEN[s].rows[i] == row) return i;
    return row == ROW_LOG_FOLDER ? EXTRAS_SCREENS : row == ROW_STAR ? EXTRAS_SCREENS + 1 : EXTRAS_SCREENS + 2;
}
static inline int rows_of_page(int page) { return EXTRAS_SCREEN[page].count; }
static inline int rows_on(int row) { return page_of(row) < 0 ? EXTRAS_HUB_ROWS : rows_of_page(page_of(row)); }

/* the DOWNs from a row to its page's Done, which is the row past the page's last switch */
/* the rows a scenario holds (dimmed, with their reason): the keys go past them, so a walk's press counts leave them out. The rig's default is
 * the level's: at unlock level 0 Lunar Springs Track is held, at 1 the Warrior Player Car as well, at 2 the Warrior Player Car alone. A test
 * with another scenario (a mode, a host, an edition) names its rows with hold_rows() before it builds its keys. */
enum { HELD_MAX = 64 };
static int rig_held[HELD_MAX];
/* the Police car row is held while no police car is installed, whatever else is */
static inline void hold_none(void)
{
    int16_t cars[CAR_ADDED_MAX];
    memset(rig_held, 0, sizeof rig_held), rig_held_named = 1;
    rig_held[ROW_POLICE_CAR] = 1;
    for (int i = car_registry_cars(cars, CAR_ADDED_MAX); i-- > 0;)
        if (car_registry_police(cars[i])) rig_held[ROW_POLICE_CAR] = 0;
}
static inline void hold_level(int unlock)
{
    hold_none();
    if (unlock >= 1) rig_held[ROW_WARRIOR] = 1;
    if (unlock < 2) rig_held[ROW_LUNAR] = 1;
}
static inline void hold_rows(const int *rows, int count)
{
    hold_none();
    for (int i = 0; i < count; i++) rig_held[rows[i]] = 1;
}
static inline void hold_default(void)
{
    if (!rig_held_named) hold_level(0), rig_held_named = 0;
}
/* the rows the Stock mode holds (dimmed): the keys go past them. The level's (the Warrior Player Car at 1 and up) and New usage ID without an ID are
 * held on their own account: hold_stock(unlock, no_id) names all of them */
static const int STOCK_HELD_ROWS[] = { ROW_RIVAL, ROW_LUNAR, ROW_LUNAR_GRAVITY, ROW_EXTRA_LIVERY, ROW_ASSISTS, ROW_MIRRORS, ROW_BUMPER_MIRROR, ROW_BUMPER_RADAR, ROW_RADAR_BEEP, ROW_REPLAY,
                                       ROW_MARKERS, ROW_STATS, ROW_DASH_BOX, ROW_TACH, ROW_PEDALS, ROW_FOLLOW_CAMERA, ROW_GHOST, ROW_DIFFICULTY, ROW_START, ROW_MOVIES, ROW_CARD_BADGES, ROW_REPLAY_VHS, ROW_REPLAY_VHS_DISPLAY, ROW_BODY_SHINE, ROW_PARTICLES, ROW_POLICE_CAR };
static inline void hold_stock(int unlock, int no_id)
{
    hold_none();
    for (size_t i = 0; i < sizeof STOCK_HELD_ROWS / sizeof STOCK_HELD_ROWS[0]; i++) rig_held[STOCK_HELD_ROWS[i]] = 1;
    if (unlock >= 1) rig_held[ROW_WARRIOR] = 1;
    if (no_id) rig_held[ROW_USAGE_ID] = 1;
}
static inline int is_held(int row) { hold_default(); return rig_held[row]; }
static inline int free_on_page(int page)
{
    int n = 0;
    hold_default();
    for (int i = 0; i < rows_of_page(page); i++) n += !rig_held[EXTRAS_SCREEN[page].rows[i]];
    return n;
}
/* a sub-screen with every row held is held on the hub */
static inline int screen_held(int page) { return free_on_page(page) == 0; }
/* the sub-screens from `from` to before `to` the keys stop on */
static inline int free_screens(int from, int to)
{
    int n = 0;
    for (int s = from; s < to; s++) n += !screen_held(s);
    return n;
}
/* the hub's actions as hub indexes */
static inline int hub_action_row(int index) { return index == EXTRAS_SCREENS ? ROW_LOG_FOLDER : index == EXTRAS_SCREENS + 1 ? ROW_STAR : ROW_RESET; }
/* the presses from `row` down to its level's Done: one per free row after it, and one for Done (a hub action's level is the hub) */
static inline int downs_to_done(int row)
{
    int n = 1;
    hold_default();
    if (page_of(row) < 0) {
        for (int i = index_of(row) + 1; i < EXTRAS_HUB_ROWS; i++) n += !rig_held[hub_action_row(i)];
        return n;
    }
    for (int i = index_of(row) + 1; i < rows_on(row); i++) n += !rig_held[EXTRAS_SCREEN[page_of(row)].rows[i]];
    return n;
}
/* the presses from the level's first free row down to `row` (a free one) */
static inline int downs_to_free_row(int row)
{
    int n = 0;
    hold_default();
    if (page_of(row) < 0) {
        for (int i = EXTRAS_SCREENS; i < index_of(row); i++) n += !rig_held[hub_action_row(i)];
        return n + free_screens(0, EXTRAS_SCREENS);
    }
    for (int i = 0; i < index_of(row); i++) n += !rig_held[EXTRAS_SCREEN[page_of(row)].rows[i]];
    return n;
}
/* the presses that save: down to the row's own Done, Return (a sub-screen's Done goes back to the hub, on its row), down to the hub's Done. The
 * caller's next key is the Return on the hub's Done. */
static inline int finish_downs(int *keys, int n, int row)
{
    n = downs(keys, n, downs_to_done(row));
    if (page_of(row) >= 0) {
        keys[n++] = ENTER | FREEZE;
        /* from the screen's hub row down to Done: the screens after it, the actions (Restore profile defaults is held in a host game) and Done */
        n = downs(keys, n, 1 + free_screens(page_of(row) + 1, EXTRAS_SCREENS) + (EXTRAS_HUB_ROWS - EXTRAS_SCREENS) - rig_held[ROW_RESET]);
    }
    return n;
}

/* the keys from the screen's opening to `row`: the first DOWN brings the selection to the hub's first row (the screen opens with none), then
 * DOWN to the row's sub-screen and Return opens it (its first free row is lit); then DOWN to the row. A hub action is DOWN to it. */
static inline int keys_to_row(int *keys, int row)
{
    int n = 0;
    keys[n++] = DOWN;
    if (page_of(row) < 0) return downs(keys, n, downs_to_free_row(row));
    n = downs(keys, n, free_screens(0, page_of(row)));
    keys[n++] = ENTER;
    return downs(keys, n, downs_to_free_row(row));
}
#endif
