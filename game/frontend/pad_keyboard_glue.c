#include "game/frontend/pad_keyboard_glue.h"

#include "game/frontend/menu_glue_private.h"
#include "game/frontend/pad_keyboard_draw.h"
#include "game/frontend/pad_keyboard_input.h"

int pad_kb_glue_active(void *ctx) { (void)ctx; return platform_last_input_pad(); }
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
static void cell(void *ctx, int x, int y, int w, int h, const char *glyph, int selected)
{
    if (selected) frame(ctx, x, y, x + w - 1, y + h - 1, colour(ctx, 0xffff00));
    style(ctx, selected ? TEXT_YELLOW : TEXT_CREAM);   /* as the address and field boxes' keyboard: cream keys, the selected one yellow */
    centred(ctx, glyph, x + w / 2, y + 4);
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
    padkb_legend(&c, 1, legend, sizeof legend);
    const PadKbDraw d = { ctx, panel, cell, footer, legend };
    padkb_draw(kb, &d);
}
