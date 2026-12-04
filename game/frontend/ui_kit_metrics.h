/* port: the menu UI kit's measures (docs/ui-kit.md): every pixel the kit draws with, measured on 640x480 captures of the CD's own
 * screens (tools/ui_kit_check.sh measures them again on ours and fails when one is more than a pixel off). A screen never
 * carries one of these numbers: it asks ui_kit.h. */
#ifndef TNFS_UI_KIT_METRICS_H
#define TNFS_UI_KIT_METRICS_H

/* E4, the pager "< X >" (the track select's "Road/track", the showcase's "Next car"): the triangles' cream ink is 9 x 17, each
 * a solid triangle one pixel wider per row, 8 rows up to its base; the blank columns between a triangle and the text are
 * 14 on the left and 15 on the right, and the triangles' middle row is one below the text's */
enum {
    UI_ARROW_INK_W = 9, UI_ARROW_INK_H = 17,
    UI_PAGER_GAP_LEFT = 14, UI_PAGER_GAP_RIGHT = 15,
    UI_PAGER_ARROW_BELOW_TEXT = 1,
    UI_PAGER_TEXT_NUM = 11, UI_PAGER_TEXT_DEN = 10,   /* the count's size, num/den of graver18's: its digits are 10 rows and the buttons' letters 11 */
    UI_PAGER_MIDDLE_BELOW_TOP = 13,   /* the triangles' middle row below the count's line top: the middle of its digits (447..456 from 439) */
    UI_FOOT_MARGIN = 10,   /* the CD's DONE: its ink from x 10 (7-11 on the CD's screens), and the right item's ink ends this far from the right edge */
    UI_FOOT_GAP = 18,      /* the ink-to-ink gap between the middle buttons: 16-19 on our CONTENT foot at the CD's button size (the CD has no row of buttons) */
    UI_PAGER_TEXT_Y = 439,   /* the count's line top: its last row is 456, on the background's DONE and CANCEL */
    UI_PAGER_BEARING_LEFT = 2, UI_PAGER_BEARING_RIGHT = 3   /* graver18's own blank columns at each end of a count at that size: the gaps are from the ink, not the advance */
};

/* E9, the rows of a list (Options' rows, the Car Setup panels' rows): the CD's Options letters are 11 capital rows high (measured 2026-12-03 on
 * its Options screen: TRANSMISSION rows 110-120, Traction control 178-188); graver18 at this size draws them 11 rows high, as DONE's and the tiles' labels are */
enum { UI_ITEM_NUM = 11, UI_ITEM_DEN = 12 };

/* E10, the small notes ("only when cheat enabled", "Used in: 1 edition", "Read only."): graver18 at 3/5, measured on Controls Setup and CONTENT (docs/ui-kit.md) */
enum { UI_NOTE_NUM = 3, UI_NOTE_DEN = 5 };

/* E6, a table's red column heads (RECORDS' TRACK, BEST TIME and TOP SPEED; Best Times has them in its own art): graver18 at 2/3, as small as the art's own */
enum { UI_HEADER_NUM = 2, UI_HEADER_DEN = 3 };

/* E8, a tile's label: its ink stands this far from the tile's left edge and from its bottom edge. The gallery's tiles (measured on the CD's GENERAL page) have
 * 7; Control Central's red labels are the CD's own picture, about 5, and are not drawn by the port. The margin is a style's, so a screen gives its own to
 * ui_tile_label_at and the kit does not make the two the same */
enum { UI_TILE_LABEL_MARGIN_GALLERY = 7 };

/* E2b, a selector "< name >" (CONTENT's edition): a line of text has a fixed widest width, and the triangles hug the widest line the way the
 * pager's do, the same 14 and 15 blank columns from the text's edge (the advance, so the ink's gap is never less) */
enum { UI_SELECTOR_TEXT_W = 230 };   /* the widest line of a selector's block, name or note; wider is cut or shrunk (ui_fit) */

/* The mask a triangle is drawn from: the solid fill, one pixel wider per row, its outline as the CD has it (one pixel on each side, the base's
 * column two rows longer at each end), in the middle of a UI_ARROW_PAD of empty rows and columns, the room of the outline (1) and the shadow (5). */
enum {
    UI_ARROW_OUTLINE = 4,   /* the coverage of an outline pixel in the mask (text_draw_badge_mask: 1 to 7 is outline, 8 up the fill) */
    UI_ARROW_PAD = 6,
    UI_ARROW_MASK_W = UI_ARROW_INK_W + 2 * UI_ARROW_PAD, UI_ARROW_MASK_H = UI_ARROW_INK_H + 2 * UI_ARROW_PAD
};

/* E9, the tile (the CD's picture rectangles on Car Showcase and Control Central, measured in tiles-2026-12-03: notes/captures/tiles-2026-12-03/tile-survey.md): a 2 px frame
 * (black; the lit tile's frame is yellow and nothing else changes: no size, no offset, no thicker border), a shadow 6 px wide down and right whose corner is square (it starts
 * UI_TILE_SHADOW in from the tile's top and left), and the free pixels between a tile's frame and its neighbour's: 4 on the Showcase (the shadow fills them: one black band of 8
 * between the pictures), 7 sideways and 12 stacked on Control Central. Every tile the port adds takes these, by the kind of screen it stands on */
enum {
    UI_TILE_FRAME = 2, UI_TILE_SHADOW = 6,
    UI_TILE_GAP_SHOWCASE = 4, UI_TILE_GAP_CENTRAL_SIDE = 7, UI_TILE_GAP_CENTRAL_STACK = 12,
    UI_TILE_FRAME_RGB = 0x000000, UI_TILE_LIT_RGB = 0xfccc00
};

#endif
