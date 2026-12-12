/* port: the Join box's dialog that asks for an address to join by (not an exe function): a panel over the screen as the CONTENT screen's
 * dialogs are (DialogOps draws it), a field of up to 255 characters that scrolls (addr_entry.h), Ctrl/Cmd+V paste,
 * Enter to take it, Escape to leave. A line that is no address stays in the field with a banner. */
#ifndef TNFS_ADDR_BOX_H
#define TNFS_ADDR_BOX_H

#include "game/frontend/pad_keyboard.h"
#include "game/net/net_address.h"

#include <stddef.h>
#include <stdint.h>

/* port (pad-only play): what the box needs to open the on-screen pad keyboard under it (its drawing goes through `draw`) */
/* the dialog drawn over the screen as it is, darkened: a panel with a frame */
enum {
    DIALOG_DARKEN = 45,   /* per cent */
    DIALOG_CX = 320,
    /* the text's styles (text.h's) */
    DIALOG_CREAM = 0, DIALOG_YELLOW = 1, DIALOG_RED = 2, DIALOG_DIM = 4,
    /* frame's lit codes: 0 dim, 1 yellow (double), DIALOG_RED_FRAME the name box's red double frame */
    DIALOG_RED_FRAME = 2,
    /* OR'd into a style: the name box's own face (text_draw), the typed text and its '_' as the original draws them */
    DIALOG_PLAIN = 0x100
};

typedef struct {
    void (*backdrop)(void *ctx, int32_t percent);   /* the screen as it was when the dialog opened, darkened `percent` per cent */
    void (*panel)(void *ctx, int32_t x0, int32_t y0, int32_t x1, int32_t y1);   /* the panel's dark ground */
    void (*frame)(void *ctx, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t lit);   /* a frame, yellow when lit, dim else */
    void (*text)(void *ctx, int32_t style, const char *text, int32_t x, int32_t y, int32_t num, int32_t den);
    int32_t (*text_width)(void *ctx, const char *text, int32_t num, int32_t den);
    void (*show)(void *ctx);
    void (*wait)(void *ctx);                        /* a frame */
    void (*close)(void *ctx);                       /* the screen as it was put back */
    void *ctx;
} DialogOps;

typedef struct {
    int (*active)(void *ctx);           /* 1 when the last input was a pad's: the keyboard opens */
    uint32_t (*pad_mask)(void *ctx);    /* the pad's buttons now (pad_keyboard_input.h's PADKB_PAD_*) */
    uint32_t (*now_ms)(void *ctx);
    void (*legend)(void *ctx, char *out, size_t size);   /* the keyboard footer line with the player's bound buttons (padkb_legend); NULL: the default one */
} AddrBoxPad;

typedef struct {
    const DialogOps *draw;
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
