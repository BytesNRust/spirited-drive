/* port: see addr_box.h */
#include "game/frontend/addr_box.h"

#include "game/frontend/addr_entry.h"
#include "game/frontend/pad_keyboard_draw.h"
#include "game/frontend/pad_keyboard_input.h"
#include "game/platform/platform.h"
#include "third_party/monocypher/monocypher.h"

#include <stdio.h>
#include <string.h>

enum {
    /* the name box's own size and place (name_box.c): 0x1e0 x 0x64 at (0x50, 0xbe) */
    BOX_X0 = 0x50, BOX_Y0 = 0xbe, BOX_X1 = 0x50 + 0x1e0 - 1, BOX_Y1 = 0xbe + 0x64 - 1,
    FIELD_X0 = BOX_X0 + 20, FIELD_X1 = BOX_X1 - 20, FIELD_PAD = 6, TITLE_Y = 0xbe + 14, FIELD_TEXT_Y = 0xbe + 44, NOTE_Y = 0xbe + 72, MAX_COLS = 60, MIN_COLS = 8, CLIP_MAX = 1024
};

typedef struct {
    AddrEntry entry;
    const char *banner;   /* what the last Enter or paste said, "" for nothing */
    int refused;          /* 1 when the banner is a refusal of the line (red), 0 a note (yellow) */
    int kb_on;            /* port: the pad keyboard is up */
    PadKb kb;
    PadKbInput kb_in;
} Box;

static void centred(const ContentDialogOps *d, int32_t style, const char *t, int32_t y, int32_t num, int32_t den)
{
    d->text(d->ctx, style, t, DIALOG_CX - d->text_width(d->ctx, t, num, den) / 2, y, num, den);
}

/* the field's window: as many cells as fit between the frame's sides */
static void view_of(const ContentDialogOps *d, AddrEntry *e, char *out, int *col)
{
    for (int cols = MAX_COLS; cols >= MIN_COLS; cols--) {
        addr_entry_view(e, cols, out, col);
        if (d->text_width(d->ctx, out, 1, 1) <= FIELD_X1 - FIELD_X0 - 2 * FIELD_PAD) return;
    }
}

/* the pad keyboard on the dialog's own drawing */
static void kb_panel(void *c, int x, int y, int w, int h)
{
    const ContentDialogOps *d = c;
    d->panel(d->ctx, x, y, x + w - 1, y + h - 1);
    d->frame(d->ctx, x, y, x + w - 1, y + h - 1, 0);
}
static void kb_cell(void *c, int x, int y, int w, int h, const char *glyph, int selected)
{
    const ContentDialogOps *d = c;
    if (selected) d->frame(d->ctx, x, y, x + w - 1, y + h - 1, 1);
    d->text(d->ctx, (selected ? DIALOG_YELLOW : DIALOG_CREAM) | DIALOG_PLAIN, glyph, x + (w - d->text_width(d->ctx, glyph, 1, 1)) / 2, y + 4, 1, 1);
}
static void kb_footer(void *c, const char *t, int cx, int y)
{
    const ContentDialogOps *d = c;
    /* smooth text (a PLAIN one ignores the size) at 5/6 of the size, smaller still when that is wider than the panel's text room (the small font runs wide) */
    int32_t num = 5;
    const int32_t w = d->text_width(d->ctx, t, 5, 6), room = PADKB_FOOT_MIN_W - 2 * PADKB_PANEL_PAD;
    if (w > room) num = 5 * room / w;
    d->text(d->ctx, DIALOG_DIM, t, cx - d->text_width(d->ctx, t, num, 6) / 2, y, num, 6);
}

static void draw(const AddrBoxOps *o, Box *b)
{
    const ContentDialogOps *const d = o->draw;
    char view[MAX_COLS + 2], before[MAX_COLS + 2];
    int col = 0;
    d->backdrop(d->ctx, DIALOG_DARKEN);
    d->panel(d->ctx, BOX_X0, BOX_Y0, BOX_X1, BOX_Y1);
    d->frame(d->ctx, BOX_X0, BOX_Y0, BOX_X1, BOX_Y1, DIALOG_RED_FRAME);
    centred(d, DIALOG_RED | DIALOG_PLAIN, o->title, TITLE_Y, 1, 1);
    view_of(d, &b->entry, view, &col);
    d->text(d->ctx, DIALOG_YELLOW | DIALOG_PLAIN, view, FIELD_X0 + FIELD_PAD, FIELD_TEXT_Y, 1, 1);
    snprintf(before, sizeof before, "%.*s", col, view);   /* the caret between the cells before it and the one it is on */
    d->text(d->ctx, DIALOG_YELLOW | DIALOG_PLAIN, "_", FIELD_X0 + FIELD_PAD + d->text_width(d->ctx, before, 1, 1), FIELD_TEXT_Y, 1, 1);
    crypto_wipe(view, sizeof view);   /* the field may hold a key: no copy of it is left on the stack */
    crypto_wipe(before, sizeof before);
    if (b->banner[0] != '\0') centred(d, (b->refused ? DIALOG_RED : DIALOG_YELLOW) | DIALOG_PLAIN, b->banner, NOTE_Y, 1, 1);
    if (b->kb_on) {
        char legend[48];
        const int named = o->pad->legend != NULL;
        if (named) o->pad->legend(o->ctx, legend, sizeof legend);
        const PadKbDraw k = { (void *)d, kb_panel, kb_cell, kb_footer, named ? legend : NULL };
        padkb_draw(&b->kb, &k);
    }
    d->show(d->ctx);
}

/* the line's own meaning when Enter is pressed: 1 taken (out set), 0 not an address (or not what the field's rule takes) */
static int take(const AddrBoxOps *o, const Box *b, char out[NET_ADDRESS_TEXT])
{
    if (o->take != NULL) return o->take(o->ctx, b->entry.text, (size_t)b->entry.len, out) != 0;
    if (net_address_parse(b->entry.text, (size_t)b->entry.len, out)) return 1;
    for (int i = 0; i < b->entry.len; i++)
        if (b->entry.text[i] != ' ') return 0;
    out[0] = '\0';   /* nothing but spaces: forget the saved one */
    return 1;
}

static void paste(const AddrBoxOps *o, Box *b)
{
    char text[CLIP_MAX];
    text[0] = '\0';
    const int pasted = o->clipboard != NULL && o->clipboard(o->ctx, text, sizeof text) != 0 && addr_entry_paste(&b->entry, text) != 0;
    crypto_wipe(text, sizeof text);   /* a pasted key is kept only in the field */
    b->banner = pasted ? "" : o->no_clipboard;
    b->refused = 0;
}

/* the code a pad keyboard event stands for (0 for none) */
static uint32_t kb_code(PadKbEvent e)
{
    switch (e.kind) {
    case PADKB_CHAR: return e.cp;
    case PADKB_BACKSPACE: return PLATFORM_TEXT_BACKSPACE;
    case PADKB_ENTER: return PLATFORM_TEXT_ENTER;
    case PADKB_ESCAPE: return PLATFORM_TEXT_ESCAPE;
    case PADKB_CURSOR_LEFT: return PLATFORM_TEXT_LEFT;
    case PADKB_CURSOR_RIGHT: return PLATFORM_TEXT_RIGHT;
    default: return 0;
    }
}

/* one code of the typed text on the box: 1 when it closes the dialog taken (out set), -1 when it leaves, 0 otherwise */
static int step(const AddrBoxOps *o, Box *b, uint32_t code, char out[NET_ADDRESS_TEXT])
{
    switch (code) {
    case PLATFORM_TEXT_ESCAPE: return -1;
    case PLATFORM_TEXT_ENTER:
        if (take(o, b, out)) return 1;
        b->banner = o->not_address;
        b->refused = 1;
        return 0;
    case PLATFORM_TEXT_BACKSPACE: addr_entry_backspace(&b->entry); break;
    case PLATFORM_TEXT_DELETE: addr_entry_delete(&b->entry); break;
    case PLATFORM_TEXT_LEFT: addr_entry_left(&b->entry); break;
    case PLATFORM_TEXT_RIGHT: addr_entry_right(&b->entry); break;
    case PLATFORM_TEXT_HOME: addr_entry_home(&b->entry); break;
    case PLATFORM_TEXT_END: addr_entry_end(&b->entry); break;
    case PLATFORM_TEXT_PASTE: paste(o, b); return 0;
    default:
        if (code >= 0x20 && code < 0x7f) addr_entry_type(&b->entry, (int)code);
        break;
    }
    b->banner = "";
    b->refused = 0;
    return 0;
}

int addr_box(const AddrBoxOps *o, const char *start, char out[NET_ADDRESS_TEXT])
{
    Box b = { .banner = "" };
    int result = 0;
    out[0] = '\0';
    addr_entry_init(&b.entry, start);
    if (o->pad != NULL && o->pad->active(o->ctx)) {   /* port: the last input was a pad's */
        padkb_open(&b.kb, o->pad_mode, b.entry.len);
        padkb_input_open(&b.kb_in, o->pad->pad_mask(o->ctx));
        b.kb_on = 1;
    }
    draw(o, &b);
    while (result == 0) {
        o->draw->wait(o->draw->ctx);
        int changed = 0;
        for (uint32_t code; result == 0 && (code = o->next(o->ctx)) != 0;) {
            if (b.kb_on) b.kb_on = 0, changed = 1;   /* a key was typed: the pad keyboard goes */
            result = step(o, &b, code, out);
            changed = 1;
        }
        if (b.kb_on && result == 0) {
            const int was_shift = b.kb.shift;
            const PadKbPoll p = padkb_poll(&b.kb, &b.kb_in, o->pad->pad_mask(o->ctx), o->pad->now_ms(o->ctx));
            const uint32_t code = kb_code(p.event);
            if (p.moved || b.kb.shift != was_shift) changed = 1;
            if (code != 0) result = step(o, &b, code, out), changed = 1;
        }
        if (changed && result == 0) draw(o, &b);
    }
    o->draw->close(o->draw->ctx);
    if (result < 0) out[0] = '\0';
    crypto_wipe(&b, sizeof b);   /* the typed line, a key's too */
    return result > 0;
}
