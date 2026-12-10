/* port: the Join box's dialog that asks for an address to join by (not an exe function): a panel over the screen as the CONTENT screen's
 * dialogs are (edition_name_box.h's ContentDialogOps draws it), a field of up to 255 characters that scrolls (addr_entry.h), Ctrl/Cmd+V paste,
 * Enter to take it, Escape to leave. A line that is no address stays in the field with a banner. */
#ifndef TNFS_ADDR_BOX_H
#define TNFS_ADDR_BOX_H

#include "game/frontend/edition_name_box.h"
#include "game/frontend/pad_keyboard.h"
#include "game/net/net_address.h"

#include <stddef.h>
#include <stdint.h>

/* port (pad-only play): what the box needs to open the on-screen pad keyboard under it (its drawing goes through `draw`) */
typedef struct {
    int (*active)(void *ctx);           /* 1 when the last input was a pad's: the keyboard opens */
    uint32_t (*pad_mask)(void *ctx);    /* the pad's buttons now (pad_keyboard_input.h's PADKB_PAD_*) */
    uint32_t (*now_ms)(void *ctx);
    void (*legend)(void *ctx, char *out, size_t size);   /* the keyboard footer line with the player's bound buttons (padkb_legend); NULL: the default one */
} AddrBoxPad;

typedef struct {
    const ContentDialogOps *draw;   /* backdrop, panel, frame, text, text_width, show, wait and close are used */
    uint32_t (*next)(void *ctx);    /* the next typed code (platform.h's PLATFORM_TEXT_*, or a character), 0 for none */
    size_t (*clipboard)(void *ctx, char *out, size_t n);   /* the clipboard's text into out (n bytes, terminated): its length, 0 for none */
    const char *title, *not_address, *no_clipboard;   /* the words, in the player's language */
    void *ctx;
    /* port (the Join screen's fields): the field's own rule, NULL for the address's. The whole line, empty included: 1 taken (out what to
     * keep, terminated), 0 refused (the line stays, with not_address) */
    int (*take)(void *ctx, const char *text, size_t n, char out[NET_ADDRESS_TEXT]);
    const AddrBoxPad *pad;   /* port: NULL, no pad keyboard */
    PadKbMode pad_mode;      /* the grid it opens with (the address's digits, or a key's letters) */
} AddrBoxOps;

/* `start` (NULL: empty) is the field's first text. 1: taken, out the canonical "a.b.c.d:port", or "" when the line was left empty (forget the
 * saved address); 0: Escape, out "". The caller closes: this calls draw->close once. */
int addr_box(const AddrBoxOps *o, const char *start, char out[NET_ADDRESS_TEXT]);

#endif
