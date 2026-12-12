/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The rectangle of clean background that own_plus_text puts back under a line of smooth text before drawing it.
 * graver18's letters reach y 5..21 of their line (the shadow a pixel more), so the cover starts 2 above the first
 * of them, not above the line: a cover that starts higher cuts the bottom off the row above it when the rows are
 * drawn top to bottom and less than the glyphs' reach apart (the button assignments page is 21 apart, the hotkeys page 20). */
#ifndef OWN_COVER_H
#define OWN_COVER_H

enum { OWN_COVER_MARGIN = 2, OWN_COVER_SHADOW = 6, OWN_GLYPH_TOP = 5, OWN_GLYPH_END = 23 /* the last letter's row 21, its shadow 22 */,
       OWN_COVER_TOP = OWN_GLYPH_TOP - OWN_COVER_MARGIN };

static inline void own_cover_box(int x, int y, int text_w, int line_h, int *left, int *top, int *w, int *h)
{
    *left = x - OWN_COVER_MARGIN;
    *top = y + OWN_COVER_TOP;
    *w = text_w + OWN_COVER_MARGIN + OWN_COVER_SHADOW;
    *h = line_h + OWN_COVER_SHADOW - OWN_COVER_TOP;   /* its bottom where it always was: y + line_h + 6 */
}

#endif
