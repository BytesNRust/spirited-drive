/* port: the menu UI kit (docs/ui-kit.md). A screen of the front end draws a menu element only through these functions; the measures
 * they draw with are ui_kit_metrics.h's. Here so far: the pager of E4. */
#ifndef TNFS_UI_KIT_H
#define TNFS_UI_KIT_H

#include "game/frontend/page_arrows.h"
#include "game/frontend/ui_kit_metrics.h"

#include <stdint.h>

/* a triangle's coverage mask (0..15) of UI_ARROW_MASK_W x UI_ARROW_MASK_H, the one pointing right when `right` */
void ui_arrow_mask(int right, uint8_t mask[UI_ARROW_MASK_W * UI_ARROW_MASK_H]);

/* where a pager's parts go: the text's left column and each triangle mask's left column, for a text `text_w` wide centred on
 * PAGE_NAV_CENTRE, the right triangle mask `right_w` wide. The triangles keep the kit's gap from the text; `fits` is 0 when that puts one
 * outside the pointer's box (a label too wide for it), and ui_pager then draws "< label >" as text. */
typedef struct {
    int text_x, left_x, right_x, fits;
} UiPagerLayout;
UiPagerLayout ui_pager_layout(int text_w, int right_w);

/* where a pager stands: its centre column, the count's line top (the digits' rows start 8 below it; the triangles' middle row is 13 below it, so
 * they are centred on the digits) and the box the triangles must stay inside. The screens' footers (320, UI_PAGER_TEXT_Y) are UI_PAGER_FOOT;
 * a list's pager (CONTENT's) gives its own. */
typedef struct {
    int centre, text_y, x0, x1;
} UiPagerPlace;
extern const UiPagerPlace UI_PAGER_FOOT;
UiPagerLayout ui_pager_layout_at(const UiPagerPlace *at, int text_w, int right_w);

/* a selector's triangles ("< name >" with a note under the name): for a block centred on `centre` whose widest line is `line_w` wide, each
 * triangle mask's left column. The ink is UI_PAGER_GAP_LEFT / RIGHT columns from the widest line's edge, as the pager's is from its text. */
typedef struct {
    int left_x, right_x;
} UiSelectorLayout;
UiSelectorLayout ui_selector_layout(int centre, int line_w);

/* E2c, text that must fit a fixed width. UI_FIT_CUT: the text cut with "..." (the showcase's names and values: added_card_name_fit's rule).
 * UI_FIT_SHRINK: the first of `sizes` (largest first) it fits at, else the smallest cut. `measure` is a run's width at num/den. 1 with the
 * text in `out` (`size` bytes) and the size in `used`; 0 when nothing is left to draw (an empty text, or not even "..." fits) */
typedef struct {
    int num, den;
} UiSize;
typedef enum { UI_FIT_CUT, UI_FIT_SHRINK } UiFitMode;
typedef int (*UiMeasure)(void *ctx, const char *text, int num, int den);
int ui_fit(const char *text, int max_w, UiFitMode mode, const UiSize *sizes, int count, UiMeasure measure, void *ctx, char *out, int size,
           UiSize *used);

/* E10, a small note: `text` at UI_NOTE_NUM/UI_NOTE_DEN, its line top at (x, y), in `colour` (a screen that draws every note in one style ignores it). `max_w` > 0 cuts it with "..." (UI_FIT_CUT)
 * to that width; 0 leaves it whole. `draw` puts a run at that size; `width` measures one. */
typedef struct {
    void *ctx;
    void (*draw)(void *ctx, uint32_t colour, const char *text, int x, int y, int num, int den);
    int (*width)(void *ctx, const char *text, int num, int den);
} UiNoteOps;
void ui_note(const UiNoteOps *o, uint32_t colour, const char *text, int x, int y, int max_w);
// One line with its middle at `cx`, measured at the size it is drawn.
void ui_centred(const UiNoteOps *o, uint32_t colour, const char *text, int cx, int y, UiSize size);

/* a screen's title ("Network Setup", a Lunar results name): at the originals' title place and size (title_art.h, mode_choices.h); its colour and
 * shadow are the screen's ink, which `draw` knows */
typedef struct {
    void *ctx;
    void (*draw)(void *ctx, const char *text, int x, int y, int num, int den);
} UiTitleOps;
void ui_title(const UiTitleOps *o, const char *text);

/* E6, a column head: `text` at UI_HEADER_NUM/UI_HEADER_DEN with its line top at (x, y); its colour (red) and shadow are the screen's ink, which `draw` knows. */
typedef struct {
    void *ctx;
    void (*draw)(void *ctx, const char *text, int x, int y, int num, int den);
} UiHeaderOps;
void ui_table_header(const UiHeaderOps *o, const char *text, int x, int y);

/* E7, a row of a label and its value on one baseline (the track screen's Weather, Reverse and variant switches): `select` sets the text style (1 lit,
 * 0 plain) before the label and the value are drawn at their own x on `y`, as the screen's text routine puts them (shadowed). */
typedef struct {
    void *ctx;
    void (*select)(void *ctx, int style);
    void (*text)(void *ctx, const char *text, int x, int y);
} UiRowOps;
void ui_label_value_row(const UiRowOps *o, const char *label, const char *value, int label_x, int value_x, int y, int lit);
/* a row the player cannot change: its label as any other's, only its value shaded */
void ui_label_value_held_row(const UiRowOps *o, const char *label, const char *value, int label_x, int value_x, int y);

/* the pager "< label >" of E4: a triangle on each side that has somewhere to go, the `lit` one yellow (page_nav_lit's answer: 1 the
 * left, 2 the right). Without triangles from the screen, the text "< label >". */
void ui_pager(const PageNavOps *o, const char *label, int has_left, int has_right, int lit);
void ui_pager_at(const PageNavOps *o, const UiPagerPlace *at, const char *label, int has_left, int has_right, int lit);

/* the pager of a screen's pages: ui_pager's "n/m" for page `page` (0-based) of `pages` */
void ui_page_count(const PageNavOps *o, int page, int pages, int lit);
void ui_page_count_at(const PageNavOps *o, const UiPagerPlace *at, int page, int pages, int lit);

/* the foot rule (E3): a left item whose ink starts UI_FOOT_MARGIN from the left edge (the CD's DONE), a right item whose ink ends the same from the right
 * edge, and a group of buttons centred between those two inks with equal ink-to-ink gaps. A word is its advance width `w` and the blank columns
 * before its first ink (`lead`) and after its last (`trail`), so the ink, not the advance box, is what sits at a margin or a gap. A group wider than
 * the room starts at the left item's ink end (the caller shrinks or cuts). */
enum { UI_FOOT_MID_MAX = 6 };
typedef struct {
    int w, lead, trail;
} UiFootWord;
typedef struct {
    int left_x, right_x;          /* where the left and the right word are drawn from */
    int mid_x[UI_FOOT_MID_MAX];   /* and each of the group's, in order */
} UiFootLayout;
UiFootLayout ui_foot_layout(UiFootWord left, UiFootWord right, const UiFootWord *mid, int mid_n, int gap, int margin, int width);

/* E9, a tile's place (ui_kit_metrics.h): `outer` is the tile with its frame; a tile's neighbour stands `gap` free pixels from it, and the shadow is two
 * strips, the right one and the bottom one, both starting UI_TILE_SHADOW in from the tile's top and left so that the corner is square */
typedef struct {
    int x, y, w, h;
} UiTileRect;
int ui_tile_next_x(UiTileRect outer, int gap);   /* the left of the tile that stands to its right */
int ui_tile_next_y(UiTileRect outer, int gap);   /* the top of the tile under it */
void ui_tile_shadow_rects(UiTileRect outer, UiTileRect strips[2]);   /* right, bottom */

/* E8, a tile's label placed by its ink: the top-left of the label's mask (its ink starts `ink_left` columns in and ends on its row `ink_bottom`) for a tile at
 * (tile_x, tile_y), `tile_h` tall, so that the ink is `margin` pixels from the tile's left edge and from its bottom edge (UI_TILE_LABEL_MARGIN_*) */
typedef struct {
    int x, y;
} UiTileLabelAt;
UiTileLabelAt ui_tile_label_at(int tile_x, int tile_y, int tile_h, int margin, int ink_left, int ink_bottom);

/* E9, a row of a list (Graphics Detail): the label at `label_x`, the value ending at `value_right`, one baseline, both in the style of the row's state.
 * `label` NULL: the value alone. `text` takes the screen's text styles (0 cream, 1 yellow, TEXT_DIM), `width` the pen width of a text */
typedef enum { UI_ROW_PLAIN, UI_ROW_LIT, UI_ROW_DIM } UiRowState;
typedef struct {
    void *ctx;
    void (*text)(void *ctx, int32_t style, const char *text, int32_t x, int32_t y);
    int32_t (*width)(void *ctx, const char *text);
} UiListOps;
void ui_list_row(const UiListOps *o, const char *label, const char *value, int label_x, int value_right, int y, UiRowState state);

/* a row of the Car Setup panel: the label cream and the value white, both yellow when lit and both dim when off. A `choice`'s value is centred
 * between `name_x0` and `name_x1` (its arrows stand outside them); a switch's ends at `value_right` */
typedef struct {
    int name_x0, name_x1, value_right;
} UiSetupSpan;
void ui_setup_row(const UiListOps *o, const char *label, const char *value, int label_x, UiSetupSpan span, int y, int choice, UiRowState state);

/* the pager shows both triangles whenever there is more than one page (the CD's pagers wrap: a triangle past the last page goes to the first); with
 * one page there is nothing to turn to and neither is drawn. It has no disabled state: a triangle with no page to go to is not drawn (the CD's pagers wrap, so every triangle they show works; ours
 * never show one that does not), at any size, on every screen */

#endif
