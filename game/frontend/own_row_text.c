/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "game/frontend/own_row_text.h"

#include "game/sys/text.h"

void own_row_text_draw(const uint8_t palette[768], int32_t style, const char *text, int32_t x, int32_t y)
{
    text_build_styles_from(palette);
    text_select((TextStyle)style);
    text_draw_item(text, x, y, 1, 1);   /* the soft shadow of the CD's own rows */
}
