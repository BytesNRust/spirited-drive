/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the words of the port's own sub-menus (Graphics Detail, Controls Setup, Customize): rows, values, the small explanatory lines and the
 * sub-screen's name */
#ifndef OWN_ROW_TEXT_H
#define OWN_ROW_TEXT_H

#include <stdint.h>

/* drawn in the styles of `palette` (the background that is showing). The page is repainted whole before its words are
 * drawn, so nothing is put back under a word: that would cut the shadow of the row above */
void own_row_text_draw(const uint8_t palette[768], int32_t style, const char *text, int32_t x, int32_t y, int32_t num, int32_t den);

#endif
