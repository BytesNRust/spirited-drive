/* credits_pages_draw.h */
#include "game/frontend/credits_pages_draw.h"

#include "game/frontend/ui_kit.h"
#include "game/sys/text.h"
#include <stddef.h>

static void line_draw(void *ctx, uint32_t colour, const char *text, int x, int y, int num, int den)
{
    (void)ctx;
    text_select((TextStyle)colour);
    text_draw_item(text, x, y, num, den);   /* the soft shadow of the CD's own credits */
}

static int line_width(void *ctx, const char *text, int num, int den)
{
    (void)ctx;
    return text_width_scaled(text, num, den);
}

void credits_pages_draw_item(const CreditsItem *it)
{
    static const struct { int num, den; } SIZE[] = {
        [CREDITS_BIG] = { 2, 1 }, [CREDITS_TITLE] = { 1, 1 }, [CREDITS_LINE] = { 5, 4 }, [CREDITS_NAME] = { 4, 5 }, [CREDITS_HEADER] = { 2, 3 }, [CREDITS_NOTE] = { 3, 5 } };
    const int num = SIZE[it->kind].num, den = SIZE[it->kind].den;
    if (it->kind == CREDITS_HEADER) {
        text_draw_header_column(it->text, it->cx - CREDITS_COLUMN_W / 2, CREDITS_COLUMN_W, it->y, num, den);
        return;
    }
    static const UiNoteOps LINE = { NULL, line_draw, line_width };
    ui_centred(&LINE, it->colour == CREDITS_YELLOW ? TEXT_YELLOW : TEXT_CREAM, it->text, it->cx, it->y, (UiSize){ num, den });
}
