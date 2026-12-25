/* credits_pages_draw.h */
#include "game/frontend/credits_pages_draw.h"

#include "game/sys/text.h"

void credits_pages_draw_item(const CreditsItem *it)
{
    static const struct { int num, den; } SIZE[] = {
        [CREDITS_BIG] = { 2, 1 }, [CREDITS_TITLE] = { 1, 1 }, [CREDITS_LINE] = { 5, 4 }, [CREDITS_NAME] = { 4, 5 }, [CREDITS_HEADER] = { 2, 3 }, [CREDITS_NOTE] = { 3, 5 } };
    const int num = SIZE[it->kind].num, den = SIZE[it->kind].den;
    if (it->kind == CREDITS_HEADER) {
        text_draw_header_column(it->text, it->cx - CREDITS_COLUMN_W / 2, CREDITS_COLUMN_W, it->y, num, den);
        return;
    }
    text_select(it->colour == CREDITS_YELLOW ? TEXT_YELLOW : TEXT_CREAM);
    text_draw_item(it->text, it->cx - text_width_scaled(it->text, num, den) / 2, it->y, num, den);   /* the soft shadow of the CD's own credits */
}
