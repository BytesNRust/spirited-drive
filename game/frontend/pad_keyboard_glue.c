#include "game/frontend/pad_keyboard_glue.h"

#include <string.h>

#include "game/frontend/menu_glue_private.h"
#include "game/frontend/pad_keyboard_draw.h"
#include "game/frontend/pad_keyboard_input.h"
#include "game/sys/port_extras.h"

int pad_kb_glue_enabled(void) { return port_extras_load().pad_keyboard != 0; }
int pad_kb_glue_active(void *ctx) { (void)ctx; return platform_last_input_pad() && pad_kb_glue_enabled(); }
uint32_t pad_kb_glue_mask(void *ctx)
{
    (void)ctx;
    RawPad raw;
    if (platform_joy_count() == 0 || !platform_joy_raw(0, &raw)) return 0;
    const PortControls c = platform_controls_get();
    return padkb_mask_bound(&c, &raw);
}
uint32_t pad_kb_glue_now(void *ctx) { (void)ctx; return platform_ticks_ms(); }

static void panel(void *ctx, int x, int y, int w, int h)
{
    uint8_t palette[768];
    uint8_t table[0x100];
    video_get_palette(palette);
    shade_table(ctx, 0x4000, 0x4000, 0x4000, palette, table);
    shade_set(ctx, table);
    const int32_t box[8] = { x, y, x + w - 1, y, x + w - 1, y + h - 1, x, y + h - 1 };
    shade_polygon(ctx, 4, box);
}
/* a key's ink columns, found once per label (text_ink_x_scaled builds a mask: no allocation per key per frame); the table is the keys' and
 * actions' words, about forty, and the font does not change while the keyboard is up. 0: no ink. */
static int key_ink(const char *label, int *left, int *right)
{
    enum { ROOM = 96, LABEL = 8 };
    static struct { char label[LABEL]; int left, right, ink; } seen[ROOM];
    static int n;
    if (strlen(label) >= LABEL) return text_ink_x_scaled(label, 1, 1, left, right);
    for (int i = 0; i < n; i++)
        if (strcmp(seen[i].label, label) == 0) return *left = seen[i].left, *right = seen[i].right, seen[i].ink;
    int l, r;
    const int ink = text_ink_x_scaled(label, 1, 1, &l, &r);
    if (n < ROOM && text_loaded()) {
        strcpy(seen[n].label, label);
        seen[n].left = l, seen[n].right = r, seen[n].ink = ink;
        n++;
    }
    return *left = l, *right = r, ink;
}
static void cell(void *ctx, int x, int y, int w, int h, const char *glyph, int selected)
{
    if (selected) frame(ctx, x, y, x + w - 1, y + h - 1, colour(ctx, 0xffff00));
    style(ctx, selected ? TEXT_YELLOW : TEXT_CREAM);   /* as the address and field boxes' keyboard: cream keys, the selected one yellow */
    enum { SHADOW = 2 };   /* text_draw_shadowed's, down and right of the letters */
    int left, right, top, bottom;
    if (!key_ink(glyph, &left, &right)) return;
    text_ink_scaled("H", 1, 1, &top, &bottom);   /* every key on one line: the capitals' height, not each glyph's own */
    /* across: the letters' own ink (counting the shadow too left them 2 px left of the box's middle in a capture); down: the ink and its shadow */
    text_draw_shadowed(glyph, x + padkb_ink_pen(w, left, right, 0), y + padkb_ink_pen(h, top, bottom - 1, SHADOW));
}
static void footer(void *ctx, const char *text, int cx, int y)
{
    enum { ROOM = PADKB_FOOT_MIN_W - 2 * PADKB_PANEL_PAD };
    style(ctx, TEXT_DIM);
    const int32_t w = text_width(text);
    if (w <= ROOM) centred(ctx, text, cx, y);
    else text_draw_smooth(text, cx - ROOM / 2, y, ROOM, w);   /* the line longer than the panel's text room is drawn smaller to fit it */
}

void pad_kb_glue_draw(void *ctx, const PadKb *kb)
{
    char legend[48];
    const PortControls c = platform_controls_get();
    RawPad raw;
    const int wheel = platform_joy_count() != 0 && platform_joy_raw(0, &raw) && !raw.gamepad;
    padkb_legend(&c, !wheel, legend, sizeof legend);
    const PadKbDraw d = { ctx, panel, cell, footer, legend };
    padkb_draw(kb, &d);
}
