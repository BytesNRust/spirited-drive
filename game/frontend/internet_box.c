/* port (dep115): see internet_box.h */
#include "game/frontend/internet_box.h"

#include "game/frontend/addr_entry.h"
#include "game/net/net_invite.h"
#include "game/platform/platform.h"
#include "third_party/monocypher/monocypher.h"

#include <stdio.h>
#include <string.h>

enum {
    /* the address box's width and frame (addr_box.c), taller for the second field */
    BOX_X0 = 0x50, BOX_Y0 = 170, BOX_X1 = 0x50 + 0x1e0 - 1, BOX_Y1 = 310,
    FIELD_X0 = BOX_X0 + 20, FIELD_X1 = BOX_X1 - 20, FIELD_PAD = 6, LABEL_GAP = 12,
    TITLE_Y = BOX_Y0 + 14, ADDRESS_Y = BOX_Y0 + 46, KEY_Y = BOX_Y0 + 76, NOTE_Y = BOX_Y0 + 108,
    MAX_COLS = 60, MIN_COLS = 8, CLIP_MAX = 1024, ADDRESS = 0, KEY = 1
};

typedef struct {
    AddrEntry field[2];   /* ADDRESS, KEY */
    int focus;
    const char *banner;   /* what the last Enter or paste said, "" for nothing */
} Box;

static void centred(const ContentDialogOps *d, int32_t style, const char *t, int32_t y)
{
    d->text(d->ctx, style, t, DIALOG_CX - d->text_width(d->ctx, t, 1, 1) / 2, y, 1, 1);
}

/* a field's window: as many cells as fit in `width` */
static void view_of(const ContentDialogOps *d, AddrEntry *e, int32_t width, char *out, int *col)
{
    for (int cols = MAX_COLS; cols >= MIN_COLS; cols--) {
        addr_entry_view(e, cols, out, col);
        if (d->text_width(d->ctx, out, 1, 1) <= width) return;
    }
}

/* one row: its label, its field's text, and the caret when it has the focus */
static void row(const InternetBoxOps *o, Box *b, int which, int32_t x, int32_t y)
{
    const ContentDialogOps *const d = o->draw;
    char view[MAX_COLS + 2], before[MAX_COLS + 2];
    int col = 0;
    d->text(d->ctx, DIALOG_CREAM | DIALOG_PLAIN, which == ADDRESS ? o->address_label : o->key_label, FIELD_X0 + FIELD_PAD, y, 1, 1);
    view_of(d, &b->field[which], FIELD_X1 - FIELD_PAD - x, view, &col);
    d->text(d->ctx, DIALOG_YELLOW | DIALOG_PLAIN, view, x, y, 1, 1);
    if (b->focus == which) {
        snprintf(before, sizeof before, "%.*s", col, view);   /* the caret between the cells before it and the one it is on */
        d->text(d->ctx, DIALOG_YELLOW | DIALOG_PLAIN, "_", x + d->text_width(d->ctx, before, 1, 1), y, 1, 1);
    }
    crypto_wipe(view, sizeof view);   /* the key's characters */
    crypto_wipe(before, sizeof before);
}

static void draw(const InternetBoxOps *o, Box *b)
{
    const ContentDialogOps *const d = o->draw;
    const int32_t a = d->text_width(d->ctx, o->address_label, 1, 1), k = d->text_width(d->ctx, o->key_label, 1, 1);
    const int32_t x = FIELD_X0 + FIELD_PAD + (a > k ? a : k) + LABEL_GAP;   /* both fields start in one column */
    d->backdrop(d->ctx, DIALOG_DARKEN);
    d->panel(d->ctx, BOX_X0, BOX_Y0, BOX_X1, BOX_Y1);
    d->frame(d->ctx, BOX_X0, BOX_Y0, BOX_X1, BOX_Y1, DIALOG_RED_FRAME);
    centred(d, DIALOG_RED | DIALOG_PLAIN, o->title, TITLE_Y);
    row(o, b, ADDRESS, x, ADDRESS_Y);
    row(o, b, KEY, x, KEY_Y);
    if (b->banner[0] != '\0') centred(d, DIALOG_YELLOW | DIALOG_PLAIN, b->banner, NOTE_Y);
    d->show(d->ctx);
}

/* an invitation line in the address field: what follows its first '#' becomes the key field, the caret on it. 1 when split */
static int split(Box *b)
{
    AddrEntry *const a = &b->field[ADDRESS];
    const char *const hash = memchr(a->text, '#', (size_t)a->len);
    if (hash == NULL) return 0;
    addr_entry_init(&b->field[KEY], hash + 1);
    a->len = (int)(hash - a->text);
    a->text[a->len] = '\0';
    if (a->caret > a->len) a->caret = a->len;
    if (a->first > a->len) a->first = 0;
    b->focus = KEY;
    return 1;
}

/* the address field as "a.b.c.d:port", `port` when it has none: 1, or 0 when it is no address */
static int address_of(const Box *b, int port, char out[NET_ADDRESS_TEXT])
{
    const AddrEntry *const a = &b->field[ADDRESS];
    int from = 0, to = a->len;
    while (from < to && a->text[from] == ' ') from++;
    while (to > from && a->text[to - 1] == ' ') to--;
    char line[ADDR_ENTRY_MAX + 8];
    if (memchr(a->text + from, ':', (size_t)(to - from)) != NULL) snprintf(line, sizeof line, "%.*s", to - from, a->text + from);
    else snprintf(line, sizeof line, "%.*s:%d", to - from, a->text + from, port);
    const int ok = memchr(line, '#', strlen(line)) == NULL && net_address_parse(line, strlen(line), out);
    crypto_wipe(line, sizeof line);   /* it holds a key typed after a '#' */
    return ok;
}

static int key_of(const Box *b, uint8_t key[NET_INVITE_BYTES])
{
    return net_invite_parse(key, b->field[KEY].text, (size_t)b->field[KEY].len);
}

/* Enter: 1 when both fields are good (out set); else the field at fault takes the focus, with its banner unless it is the key not yet
 * reached from the address */
static int enter(const InternetBoxOps *o, Box *b, int port, char out[NET_ADDRESS_TEXT])
{
    char address[NET_ADDRESS_TEXT], text[NET_INVITE_TEXT + 1];
    uint8_t key[NET_INVITE_BYTES];
    const int on_address = b->focus == ADDRESS && !split(b);
    if (!address_of(b, port, address)) {
        b->focus = ADDRESS, b->banner = o->not_address;
        return 0;
    }
    const int keyed = key_of(b, key);
    if (!keyed) {
        b->banner = on_address ? "" : o->not_key;
        b->focus = KEY;
    } else {
        net_invite_format(text, key);
        snprintf(out, NET_ADDRESS_TEXT, "%s#%s", address, text);
        crypto_wipe(text, sizeof text);
    }
    crypto_wipe(key, sizeof key);   /* a key half parsed too */
    return keyed;
}

static void paste(const InternetBoxOps *o, Box *b)
{
    char text[CLIP_MAX];
    text[0] = '\0';
    if (o->clipboard == NULL || o->clipboard(o->ctx, text, sizeof text) == 0 || addr_entry_paste(&b->field[b->focus], text) == 0) {
        b->banner = o->no_clipboard;
    } else {
        if (b->focus == ADDRESS) split(b);
        b->banner = "";
    }
    crypto_wipe(text, sizeof text);   /* a pasted invitation line */
}

/* one code of the typed text on the box: 1 when it closes the dialog taken (out set), -1 when it leaves, 0 otherwise */
static int step(const InternetBoxOps *o, Box *b, uint32_t code, int port, char out[NET_ADDRESS_TEXT])
{
    AddrEntry *const e = &b->field[b->focus];
    switch (code) {
    case PLATFORM_TEXT_ESCAPE: return -1;
    case PLATFORM_TEXT_ENTER: return enter(o, b, port, out);
    case PLATFORM_TEXT_PASTE: paste(o, b); return 0;
    case PLATFORM_TEXT_TAB:
    case PLATFORM_TEXT_UP:
    case PLATFORM_TEXT_DOWN: b->focus = !b->focus; break;
    case PLATFORM_TEXT_BACKSPACE: addr_entry_backspace(e); break;
    case PLATFORM_TEXT_DELETE: addr_entry_delete(e); break;
    case PLATFORM_TEXT_LEFT: addr_entry_left(e); break;
    case PLATFORM_TEXT_RIGHT: addr_entry_right(e); break;
    case PLATFORM_TEXT_HOME: addr_entry_home(e); break;
    case PLATFORM_TEXT_END: addr_entry_end(e); break;
    default:
        if (code >= 0x20 && code < 0x7f) addr_entry_type(e, (int)code);
        break;
    }
    b->banner = "";
    return 0;
}

int internet_box(const InternetBoxOps *o, int port, char out[NET_ADDRESS_TEXT])
{
    Box b = { .focus = ADDRESS, .banner = "" };
    int result = 0;
    out[0] = '\0';
    addr_entry_init(&b.field[ADDRESS], NULL);
    addr_entry_init(&b.field[KEY], NULL);
    draw(o, &b);
    while (result == 0) {
        o->draw->wait(o->draw->ctx);
        int changed = 0;
        for (uint32_t code; result == 0 && (code = o->next(o->ctx)) != 0;) {
            result = step(o, &b, code, port, out);
            changed = 1;
        }
        if (changed && result == 0) draw(o, &b);
    }
    o->draw->close(o->draw->ctx);
    crypto_wipe(&b, sizeof b);   /* both fields, the key's characters after their ends included */
    if (result < 0) out[0] = '\0';
    return result > 0;
}
