/* port (owner 2026-12-06, round 5): Restomod's Control Central player and track cards get a strip of gradient where the badges stand, just above the
 * title baked into the picture (which is left as the CD has it, nothing is written over it): from each side edge toward the card's centre, the
 * multiplayer tiles' dark grey at the edge fading out to see-through, blended over the picture, with a few rows of fade at the strip's top and
 * bottom so it has no hard edge. Each side's strip is as high as the badge lines that side shows, and is not drawn at all when it shows none. Painted into the screen's own picture right after the
 * card's, in the same draw: nothing of it is a frame early or late. */
#ifndef TNFS_CARD_OVERLAY_H
#define TNFS_CARD_OVERLAY_H

#include <stdint.h>

enum {
    CARD_BELOW_CAR = 4,         /* the capitals of a title end this many rows above a card's last (measured on Stock's Control Central: the player's card ends them on row 275 of 114..279) */
    CARD_BELOW_OTHER = 6,       /* the track's card: row 375 of 255..381 */
    CARD_CAP_H = 9,             /* the capitals' rows (151..159 of a car card) */
    CARD_LINE = 9,              /* a badge line's height at half size and a pixel between (car_card_marks.c) */
    CARD_EDGE_GAP = 3,          /* the margin round the badges: above the first line and under the last */
    CARD_FEATHER = 3,           /* the strip's top and bottom rows that fade out */
    CARD_ALPHA_STEPS = 16       /* the gradient's levels (a table each) */
};

/* the strip's height for `lines` badge lines (0: none) */
int card_strip_height(int lines);

/* the card at (x, y), w x h, in `px` (`stride` wide, `rows` high), through `pal` (768 bytes, as video_get_palette) choosing only `usable`
 * colours: each side's strip (`left_lines`, `right_lines` badge lines, 0: no gradient on that side) ending on the row above the title's capitals darkened toward the card's centre as above. Clipped to the picture. */
void card_overlay_paint(uint8_t *px, int stride, int rows, const uint8_t pal[768], const uint8_t usable[256], int x, int y, int w, int h, int below, int cap, int left_lines, int right_lines);

/* the gradient's last row: the row just above the title's capitals (the badges stand on it); `below` CARD_BELOW_CAR or CARD_BELOW_OTHER */
int card_overlay_floor(int y, int h, int below, int cap);

/* CARD_BELOW_CAR for the player's car card, CARD_BELOW_OTHER for the others */
int card_overlay_below(int is_car);

/* where a title baked into the card's picture stands: the `below` of its capitals' last row, found as the lowest row near the card's bottom (the
 * CARD_FIND_H rows) with a few pixels of the title's pure red (238, 0, 0), as the pictures differ in it by a row or two; `fallback` when none; `cap` the capitals' height there (the rows of red above it, CARD_CAP_H when none) */
enum { CARD_FIND_H = 24 };
int card_overlay_find_below(const uint8_t *px, int stride, int rows, const uint8_t pal[768], int x, int y, int w, int h, int fallback, int *cap);

/* the `below` and `cap` a card's gradient stands on: the player's car card always on CARD_BELOW_CAR and CARD_CAP_H, so its badges stand in one place on
 * every car (the pictures' baked titles differ by a few rows); a baked title elsewhere (`baked`) found with card_overlay_find_below, the rest on the fallback */
int card_overlay_below_of(int is_car, int baked, const uint8_t *px, int stride, int rows, const uint8_t pal[768], int x, int y, int w, int h, int *cap);

/* the row the title's capitals end on */
int card_overlay_base(int y, int h, int below);

#endif
