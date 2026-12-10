/* The link game's chat screen (chat_screen, 0040a5d8, also the race's pause-menu chat) with a pad: when the last input was a pad's the on-screen
 * keyboard is up, A types the cell under its cursor, Start sends the line (Enter), B leaves (Escape); a key of the keyboard takes the on-screen
 * keyboard away and the keys are the chat's own again. */
#include "game/frontend/chat.h"
#include "game/frontend/pad_keyboard_input.h"
#include "test.h"

#include <string.h>

enum { STEPS = 16, ESCAPE = 0x1b };

typedef struct {
    uint32_t mask[STEPS];   /* the pad's buttons at its read i (read 0 is the opening's) */
    int32_t key[STEPS];     /* the key the chat reads at its read i (ESCAPE past the end, so no test hangs) */
    int masks, reads, drawn, sent, active;
    uint8_t sent_text[CHAT_LINE];
} Fake;

static const uint8_t ART[0x400];

static int32_t load_bank(void *c, const char *p) { (void)c, (void)p; return 1; }
static const uint8_t *shape(void *c, int32_t b, const char *t) { (void)c, (void)b, (void)t; return ART; }
static void palette_set(void *c, uint8_t *r, int32_t f, int32_t n, const uint8_t *s, int32_t m) { (void)c, (void)r, (void)f, (void)n, (void)s, (void)m; }
static void select_picture(void *c, int32_t p) { (void)c, (void)p; }
static void blit_shape(void *c, const uint8_t *s) { (void)c, (void)s; }
static void none(void *c) { (void)c; }
static int32_t picture_shape(void *c, int32_t p) { (void)c; return p; }
static void blit_word(void *c, int32_t s) { (void)c, (void)s; }
static int32_t zero(void *c) { (void)c; return 0; }
static void fade_in(void *c, int32_t f, int32_t n, const uint8_t *r) { (void)c, (void)f, (void)n, (void)r; }
static int32_t picture_new(void *c, int32_t w, int32_t h, int32_t f) { (void)c, (void)w, (void)h, (void)f; return 1; }
static void grab(void *c, int32_t s, int32_t x, int32_t y) { (void)c, (void)s, (void)x, (void)y; }
static void move_to(void *c, int32_t x, int32_t y) { (void)c, (void)x, (void)y; }
static int32_t in_rect(void *c, int32_t a, int32_t b, int32_t d, int32_t e) { (void)c, (void)a, (void)b, (void)d, (void)e; return 0; }
static void sound(void *c, int32_t s) { (void)c, (void)s; }
static int32_t lines_ready(void *c, uint32_t l) { (void)c, (void)l; return 0; }
static void text_select(void *c, int32_t s) { (void)c, (void)s; }
static void blit_at(void *c, int32_t s, int32_t x, int32_t y) { (void)c, (void)s, (void)x, (void)y; }
static void shadowed(void *c, const char *t, int32_t x, int32_t y) { (void)c, (void)t, (void)x, (void)y; }
static void yield(void *c, int32_t ms) { (void)c, (void)ms; }
static void lines_done(void *c, uint32_t l) { (void)c, (void)l; }
static int32_t key_read(void *c)
{
    Fake *f = c;
    const int32_t k = f->reads < STEPS ? f->key[f->reads] : ESCAPE;
    f->reads++;
    return k;
}
static int32_t width(void *c, const char *t) { (void)c; return (int32_t)strlen(t) * 8; }
static int32_t ticks(void *c) { (void)c; return 20; }
static void send(void *c, int32_t link, const uint8_t *m, int32_t n)
{
    Fake *f = c;
    (void)link, (void)n;
    f->sent++;
    memcpy(f->sent_text, m + CHAT_TEXT, sizeof f->sent_text);
}
static void picture_free(void *c, int32_t p) { (void)c, (void)p; }
static void fade_out(void *c, int32_t f, int32_t n) { (void)c, (void)f, (void)n; }
static void free_bank(void *c, int32_t b) { (void)c, (void)b; }

static int kb_active(void *c) { return ((Fake *)c)->active; }
static uint32_t kb_mask(void *c)
{
    Fake *f = c;
    const uint32_t m = f->masks < STEPS ? f->mask[f->masks] : 0;
    f->masks++;
    return m;
}
static uint32_t kb_now(void *c) { (void)c; return 1000; }
static void kb_draw(void *c, const PadKb *k) { (void)k; ((Fake *)c)->drawn++; }
static const ChatPadKb KB = { kb_active, kb_mask, kb_now, kb_draw };

static void run(Fake *f, const ChatPadKb *kb)
{
    const ChatOps ops = {
        .load_bank = load_bank, .shape = shape, .palette_set = palette_set, .select = select_picture, .blit_own = blit_shape,
        .blit_masked = blit_shape, .select_default = none, .picture_shape = picture_shape, .blit_word = blit_word, .flip = none,
        .pointer_poll = zero, .fade_in = fade_in, .inverse_build = none, .text_styles = none, .picture_new = picture_new,
        .grab = grab, .drain = none, .keys_pending = zero, .music = none, .layout_on = none, .pointer_move_to = move_to,
        .pointer_mark = none, .link_service = none, .pointer_in_rect = in_rect, .sound = sound, .lines_ready = lines_ready,
        .text_select = text_select, .blit = blit_at, .text_shadowed = shadowed, .show = blit_at, .yield = yield,
        .lines_done = lines_done, .key_read = key_read, .joystick_poll = zero, .text_width = width, .pointer_click = none,
        .ticks = ticks, .send = send, .on_chat = send, .surface_lock = none, .lock = none, .pointer_show = none,
        .pointer_buttons = zero, .picture_free = picture_free, .layout_off = none, .fade_out = fade_out, .art_free = none,
        .free = free_bank, .ctx = f, .pad_kb = kb };
    const uint8_t lines[CHAT_HISTORY * CHAT_HISTORY_LINE] = { 0 };
    const int16_t no = 0;
    int16_t arrived = 0, up = 0, redraw = 0, buttons = 0;
    const int32_t no_key = 0, screen = 2;
    const uint32_t lock = 0;
    ChatState st = { "me", &no, lines, &no, &arrived, &lock, &no_key, &no_key, &no, &no, &no, &up, &redraw, &no, &buttons, &screen };
    chat_screen(&st, &ops);
}

int main(void)
{
    PadKb kb;
    padkb_open(&kb, PADKB_NAME, 0);
    const int first = padkb_cell(&kb, kb.col, kb.row);

    /* a pad: A types the first cell, Start sends it, B leaves */
    Fake f = { .active = 1 };
    f.mask[1] = PADKB_PAD_A;
    f.mask[3] = PADKB_PAD_START;
    f.mask[5] = PADKB_PAD_B;
    run(&f, &KB);
    CHECK_EQ_INT(f.sent, 1);
    CHECK(f.sent_text[0] == (uint8_t)first && f.sent_text[1] == 0);
    CHECK(f.drawn > 0);

    /* the last input was not a pad's: no keyboard, no pad read */
    Fake g = { .active = 0 };
    g.key[0] = 'x', g.key[1] = ESCAPE;
    run(&g, &KB);
    CHECK_EQ_INT(g.masks, 0);
    CHECK_EQ_INT(g.drawn, 0);

    /* a key of the keyboard takes the on-screen keyboard away: the pad is read no more */
    Fake h = { .active = 1 };
    h.key[0] = 'x', h.key[1] = ESCAPE;
    h.mask[1] = PADKB_PAD_A;
    run(&h, &KB);
    CHECK_EQ_INT(h.masks, 1);   /* the opening's read only */

    /* no pad keyboard in the ops (an old caller) */
    Fake n = { .active = 1 };
    n.key[0] = ESCAPE;
    run(&n, NULL);
    CHECK_EQ_INT(n.masks, 0);

    return TEST_REPORT();
}
