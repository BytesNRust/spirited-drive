/* port: the look of the port's large text (text_draw_smooth), as the menu art draws its items: solid letters with
 * a grain of a second tone and only their outline anti-aliased, a darker edge facing down-right, a light rim outside
 * the edge facing up-left and a hard near-black shadow. The mask holds each pixel's coverage by the letters, 0..15. */
#ifndef TNFS_TEXT_SOFT_H
#define TNFS_TEXT_SOFT_H

#include <stdint.h>

enum {
    TEXT_SOFT_SOLID_FROM = 8,     /* the scaled glyph's level its outline runs at, and the coverage of a letter pixel */
    TEXT_SOFT_BADGE_SHADOW_DEPTH = 5,   /* the triangles of the page indicator: the CD's shadow is the badge pushed 1 to 5 px down-right */
    TEXT_SOFT_SHADOW_DEPTH = 2,   /* the art's shadow: the letters pushed 1 and 2 px down-right */
    TEXT_SOFT_ITEM_OFFSET = 5,    /* a menu item's soft shadow: the letters pushed this far down-right ... */
    TEXT_SOFT_ITEM_BLUR = 3,      /* ... and blurred this far round (both fitted to the CD's Game Mode items) */
    TEXT_SOFT_ITEM_REACH = TEXT_SOFT_ITEM_OFFSET + TEXT_SOFT_ITEM_BLUR,   /* how far past a letter it shows */
    TEXT_SOFT_SHADOW_LEVEL = 12,  /* of 15 from what is under it towards black */
    /* a menu item's two shadows (fitted to the CD's Options labels, the soft one then lighter, as the owner asked: it melts into the background), of 15 towards black: the hard one in the
     * letters' shape, and the most the soft one reaches */
    TEXT_SOFT_ITEM_HARD_LEVEL = 14, TEXT_SOFT_ITEM_SOFT_LEVEL = 4,
    TEXT_SOFT_ITEM_LIGHTER = 5,   /* steps taken off the blurred coverage */
    /* the big titles' shadow (Game Mode's, measured against its background): 1 px down-right about 87% darker, at
     * 2 px about 40% */
    TEXT_SOFT_TITLE_HARD_LEVEL = 13, TEXT_SOFT_TITLE_SOFT_LEVEL = 6,
    /* the drawn items' cream and its grain (Network, Exit in Game Mode) */
    TEXT_SOFT_CREAM_R = 238, TEXT_SOFT_CREAM_G = 214, TEXT_SOFT_CREAM_B = 182,
    TEXT_SOFT_GRAIN_R = 222, TEXT_SOFT_GRAIN_G = 206, TEXT_SOFT_GRAIN_B = 190,
    /* the light rim of the red title letters ("Game Mode"); the items, cream or lit yellow, have none */
    TEXT_SOFT_RIM_R = 230, TEXT_SOFT_RIM_G = 222, TEXT_SOFT_RIM_B = 214,
    /* the lit items' yellow grain (ffce10 in "Network", "Load and save") */
    TEXT_SOFT_YELLOW_GRAIN_R = 255, TEXT_SOFT_YELLOW_GRAIN_G = 206, TEXT_SOFT_YELLOW_GRAIN_B = 16,
    TEXT_SOFT_EDGE_SIXTEENTHS = 14,  /* the edge facing down-right: the letter's colour times 14/16 */
    TEXT_SOFT_YELLOW_EDGE_SIXTEENTHS = 15,  /* the lit yellow's lighter, eec628 */
    /* the credits' section headers ("EA Seattle"): tan capitals with a hard black shadow 1 px down-right, underlined
     * by a tan line over a black one, the tan 3 px under the letters' last row */
    TEXT_SOFT_HEADER_R = 165, TEXT_SOFT_HEADER_G = 133, TEXT_SOFT_HEADER_B = 97,
    TEXT_SOFT_HEADER_UNDERLINE_GAP = 3
};

typedef enum {
    TEXT_SOFT_NONE,
    TEXT_SOFT_RIM,      /* outside, just up-left of a letter */
    TEXT_SOFT_SHADOW    /* within TEXT_SOFT_SHADOW_DEPTH down-right of a letter (text_soft_shadow says how dark) */
} TextSoftPart;

/* what lies under the letters at (x, y) of the coverage mask (w x h, outside counts 0) */
TextSoftPart text_soft_back(const uint8_t *mask, int w, int h, int x, int y);
/* 1 where the letters' colour at (x, y) is the darker edge's: the pixel down-right is not letter */
int text_soft_edge(const uint8_t *mask, int w, int h, int x, int y);
/* how dark the shadow is at (x, y), 0..TEXT_SOFT_SHADOW_LEVEL: the letters' coverage pushed down-right, so its
 * outline is anti-aliased like theirs */
int text_soft_shadow(const uint8_t *mask, int w, int h, int x, int y);
/* a menu item's: a harder one and the soft one, one over the other, 0..15 */
int text_soft_item_shadow(const uint8_t *mask, int w, int h, int x, int y);
/* the same for the big titles (text_draw_mask), as the original screens shadow theirs: nearly black 1 px
 * down-right (TEXT_SOFT_TITLE_HARD_LEVEL of 15), softer at 2 px (TEXT_SOFT_TITLE_SOFT_LEVEL) */
int text_soft_title_shadow(const uint8_t *mask, int w, int h, int x, int y);
/* 1 where the fill takes its grain tone instead, about one pixel in four, fixed by the screen position so a
 * redrawn label stays the same */
int text_soft_grain(int x, int y);
/* the header's shadow at (x, y): the letters' coverage 1 px up-left of it */
int text_soft_header_shadow(const uint8_t *mask, int w, int h, int x, int y);
/* the last mask row holding any letter pixel, -1 if none: where the header's underline is measured from */
int text_soft_last_row(const uint8_t *mask, int w, int h);

#endif
