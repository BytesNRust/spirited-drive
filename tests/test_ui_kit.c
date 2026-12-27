/* The UI kit's pager (ui_kit.h) against the measures taken on the CD's screens (ui_kit_metrics.h): the triangles' cream ink, the
 * gaps between them and the text, and the box they stay in. */
#include "game/frontend/ui_kit.h"
#include "game/sys/text.h"
#include "game/sys/text_soft.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

/* the box of a mask's solid pixels */
static void ink_box(const uint8_t *mask, int *x0, int *y0, int *x1, int *y1)
{
    *x0 = *y0 = 1 << 20, *x1 = *y1 = -1;
    for (int y = 0; y < UI_ARROW_MASK_H; y++)
        for (int x = 0; x < UI_ARROW_MASK_W; x++)
            if (mask[y * UI_ARROW_MASK_W + x] >= TEXT_SOFT_SOLID_FROM) {
                if (x < *x0) *x0 = x;
                if (x > *x1) *x1 = x;
                if (y < *y0) *y0 = y;
                if (y > *y1) *y1 = y;
            }
}

static void test_each_triangle_is_the_cds_size_with_room_for_its_outline_and_shadow(void)
{
    for (int right = 0; right < 2; right++) {
        uint8_t mask[UI_ARROW_MASK_W * UI_ARROW_MASK_H];
        ui_arrow_mask(right, mask);
        int x0, y0, x1, y1;
        ink_box(mask, &x0, &y0, &x1, &y1);
        CHECK_EQ_INT(x1 - x0 + 1, UI_ARROW_INK_W);
        CHECK_EQ_INT(y1 - y0 + 1, UI_ARROW_INK_H);
        CHECK_EQ_INT(x0, UI_ARROW_PAD);   /* the layout counts the ink from the padding's end */
        CHECK_EQ_INT(y0, UI_ARROW_PAD);
        CHECK(UI_ARROW_PAD >= 1 + TEXT_SOFT_BADGE_SHADOW_DEPTH);   /* the outline and the shadow fit in the padding */
    }
}

/* the CD's triangles' outline (measured on its track select): a column down the base two rows past the fill at each end and one pixel
 * along each slope, so the rows 2 above the fill to 2 under it hold 1, 2, 2 ... 2, 1 outline pixels; the slopes are not two thick */
static void test_the_outline_is_one_pixel_on_the_slopes_as_the_cds_is(void)
{
    for (int right = 0; right < 2; right++) {
        uint8_t mask[UI_ARROW_MASK_W * UI_ARROW_MASK_H];
        ui_arrow_mask(right, mask);
        for (int y = 0; y < UI_ARROW_MASK_H; y++) {
            int outline = 0;
            for (int x = 0; x < UI_ARROW_MASK_W; x++) outline += mask[y * UI_ARROW_MASK_W + x] == UI_ARROW_OUTLINE;
            const int first = UI_ARROW_PAD - 2, last = UI_ARROW_PAD + UI_ARROW_INK_H + 1;
            const int want = y < first || y > last ? 0 : y == first || y == last ? 1 : 2;
            CHECK_EQ_INT(outline, want);
        }
    }
}

static void test_the_triangles_point_outwards(void)
{
    uint8_t l[UI_ARROW_MASK_W * UI_ARROW_MASK_H], r[UI_ARROW_MASK_W * UI_ARROW_MASK_H];
    ui_arrow_mask(0, l), ui_arrow_mask(1, r);
    const int tip = UI_ARROW_PAD + UI_ARROW_INK_H / 2, top = UI_ARROW_PAD;
    const int first = UI_ARROW_PAD, last = UI_ARROW_PAD + UI_ARROW_INK_W - 1;
    CHECK(l[tip * UI_ARROW_MASK_W + first] != 0);   /* the left one's tip is in its first column, mid-height */
    CHECK_EQ_INT(l[top * UI_ARROW_MASK_W + first], 0);
    CHECK(l[top * UI_ARROW_MASK_W + last] != 0);    /* and the first row only has its base column */
    CHECK(r[tip * UI_ARROW_MASK_W + last] != 0);    /* the right one's, in its last */
    CHECK(r[top * UI_ARROW_MASK_W + first] != 0);
    CHECK_EQ_INT(r[top * UI_ARROW_MASK_W + last], 0);
}

static void test_the_gaps_are_the_cds(void)
{
    const int text_w = 30;
    const UiPagerLayout l = ui_pager_layout(text_w, UI_ARROW_MASK_W);
    CHECK_EQ_INT(l.text_x, PAGE_NAV_CENTRE - text_w / 2);
    CHECK_EQ_INT(l.text_x - (l.left_x + UI_ARROW_PAD + UI_ARROW_INK_W), UI_PAGER_GAP_LEFT - UI_PAGER_BEARING_LEFT);
    /* ... which is the gap from the text's ink */
    CHECK_EQ_INT((l.right_x + UI_ARROW_PAD) - (l.text_x + text_w), UI_PAGER_GAP_RIGHT - UI_PAGER_BEARING_RIGHT);
}

static void test_a_wide_label_is_not_given_triangles_on_its_text(void)
{
    CHECK(ui_pager_layout(30, UI_ARROW_MASK_W).fits);
    const UiPagerLayout l = ui_pager_layout(90, UI_ARROW_MASK_W);
    CHECK(!l.fits);   /* the box has no room for the triangles at the kit's gaps: the text form is drawn */
    const UiPagerLayout edge = ui_pager_layout(44, UI_ARROW_MASK_W);
    CHECK(edge.fits ? edge.left_x + UI_ARROW_PAD + UI_ARROW_INK_W <= edge.text_x : 1);
}

/* a fake face: `px` pixels a character at 1/1, scaled by num/den */
static int px_per_char = 10;
static int fake_width(void *ctx, const char *text, int num, int den)
{
    (void)ctx;
    return (int)strlen(text) * px_per_char * num / den;
}

static const UiSize SIZES[] = { { 1, 1 }, { 5, 6 }, { 3, 4 } };

static void test_the_selector_triangles_keep_the_cds_gaps_from_the_widest_line(void)
{
    const UiSelectorLayout l = ui_selector_layout(400, 200);
    CHECK_EQ_INT(l.left_x + UI_ARROW_PAD + UI_ARROW_INK_W + UI_PAGER_GAP_LEFT, 400 - 100);    /* the left ink ends 14 columns before the line */
    CHECK_EQ_INT(l.right_x + UI_ARROW_PAD, 400 + 100 + UI_PAGER_GAP_RIGHT);                    /* the right ink starts 15 after it */
    const UiSelectorLayout wide = ui_selector_layout(400, 230);   /* the widest line the kit allows */
    CHECK(wide.left_x < l.left_x && wide.right_x > l.right_x);   /* a wider line pushes both outwards, the block stays centred */
    CHECK_EQ_INT(400 - (wide.left_x + UI_ARROW_PAD + UI_ARROW_INK_W), wide.right_x + UI_ARROW_PAD - 400 - 1);
}

static void test_a_name_that_fits_is_left_alone(void)
{
    char out[64];
    UiSize used = { 0, 0 };
    px_per_char = 10;
    CHECK(ui_fit("Restomod '26", UI_SELECTOR_TEXT_W, UI_FIT_SHRINK, SIZES, 3, fake_width, NULL, out, sizeof out, &used));
    CHECK(strcmp(out, "Restomod '26") == 0);
    CHECK(used.num == 1 && used.den == 1);
}

static void test_a_wide_name_shrinks_to_the_first_size_it_fits_at(void)
{
    char out[64];
    UiSize used = { 0, 0 };
    px_per_char = 20;   /* 12 characters: 240 at 1/1, 200 at 5/6 */
    CHECK(ui_fit("WWWWWWWWWWWW", UI_SELECTOR_TEXT_W, UI_FIT_SHRINK, SIZES, 3, fake_width, NULL, out, sizeof out, &used));
    CHECK(strcmp(out, "WWWWWWWWWWWW") == 0);
    CHECK(used.num == 5 && used.den == 6);
}

static void test_a_name_too_wide_even_at_the_smallest_size_is_cut(void)
{
    char out[64];
    UiSize used = { 0, 0 };
    px_per_char = 40;   /* 12 characters: 480 at 1/1, 360 at 3/4 */
    CHECK(ui_fit("WWWWWWWWWWWW", UI_SELECTOR_TEXT_W, UI_FIT_SHRINK, SIZES, 3, fake_width, NULL, out, sizeof out, &used));
    CHECK(used.num == 3 && used.den == 4);
    CHECK(strstr(out, "...") != NULL && fake_width(NULL, out, 3, 4) <= UI_SELECTOR_TEXT_W);
    CHECK(strlen(out) < 12 + 3);
}

static void test_the_cut_mode_never_shrinks(void)
{
    char out[64];
    UiSize used = { 0, 0 };
    px_per_char = 20;
    CHECK(ui_fit("Read only. Duplicate to edit.", UI_SELECTOR_TEXT_W, UI_FIT_CUT, SIZES, 3, fake_width, NULL, out, sizeof out, &used));
    CHECK(used.num == 1 && used.den == 1);   /* only the first size is tried */
    CHECK(strstr(out, "...") != NULL && fake_width(NULL, out, 1, 1) <= UI_SELECTOR_TEXT_W);
}

static void test_an_empty_text_draws_nothing(void)
{
    char out[64] = "x";
    UiSize used = { 0, 0 };
    CHECK(!ui_fit("", UI_SELECTOR_TEXT_W, UI_FIT_SHRINK, SIZES, 3, fake_width, NULL, out, sizeof out, &used));
    CHECK(out[0] == 0);
    CHECK(!ui_fit("   ", UI_SELECTOR_TEXT_W, UI_FIT_CUT, SIZES, 3, fake_width, NULL, out, sizeof out, &used));
}

/* the longest name an edition may have: EDITION_NAME_MAX, 12 (core/formats/edition_ini.h:21), is always drawn, cut or not */
static void test_the_longest_edition_name_is_drawn(void)
{
    char out[64];
    UiSize used = { 0, 0 };
    for (px_per_char = 8; px_per_char <= 60; px_per_char += 4)
        CHECK(ui_fit("MMMMMMMMMMMM", UI_SELECTOR_TEXT_W, UI_FIT_SHRINK, SIZES, 3, fake_width, NULL, out, sizeof out, &used) &&
              fake_width(NULL, out, used.num, used.den) <= UI_SELECTOR_TEXT_W);
}

/* the foot rule: the left ink at the margin, the right ink ending the same from the right edge, the group centred between them with equal gaps */
static void test_the_foot_has_its_margins_and_a_centred_group(void)
{
    const UiFootWord left = { 50, 2, 3 }, right = { 80, 1, 4 }, mid[3] = { { 30, 1, 2 }, { 60, 2, 1 }, { 40, 0, 3 } };
    const UiFootLayout l = ui_foot_layout(left, right, mid, 3, 18, 10, 640);
    CHECK_EQ_INT(l.left_x + left.lead, 10);                       /* the left ink starts at the margin */
    CHECK_EQ_INT(l.right_x + right.w - right.trail, 640 - 10);    /* the right ink ends the same from the right */
    int ink_l[3], ink_r[3];
    for (int i = 0; i < 3; i++) ink_l[i] = l.mid_x[i] + mid[i].lead, ink_r[i] = l.mid_x[i] + mid[i].w - mid[i].trail;
    CHECK_EQ_INT(ink_l[1] - ink_r[0], 18);
    CHECK_EQ_INT(ink_l[2] - ink_r[1], 18);
    const int before = ink_l[0] - (l.left_x + left.w - left.trail), after = (l.right_x + right.lead) - ink_r[2];
    CHECK(before - after >= -1 && before - after <= 1);          /* centred between the two inks */
    const UiFootLayout tight = ui_foot_layout(left, right, mid, 3, 400, 10, 640);   /* a group that does not fit starts at the left item's ink end */
    CHECK_EQ_INT(tight.mid_x[0] + mid[0].lead, 10 + left.w - left.lead - left.trail);
}

/* E9, the tile: the CD's frame, shadow and gaps (ui_kit_metrics.h, measured on the Showcase and Control Central: notes/captures/tiles-2026-12-03/tile-survey.md) */
static void test_the_tile_metrics_are_the_cds(void)
{
    CHECK_EQ_INT(UI_TILE_FRAME, 2);
    CHECK_EQ_INT(UI_TILE_SHADOW, 6);
    CHECK_EQ_INT(UI_TILE_GAP_SHOWCASE, 4);        /* Performance's bottom frame ends row 203, Video's frame starts 208 */
    CHECK_EQ_INT(UI_TILE_GAP_CENTRAL_SIDE, 7);    /* Player's frame ends column 331, Opponent's starts 339 */
    CHECK_EQ_INT(UI_TILE_GAP_CENTRAL_STACK, 12);  /* Opponent's frame ends row 240, Location's starts 253 */
    CHECK_EQ_INT(UI_TILE_LIT_RGB, 0xfccc00);
    CHECK_EQ_INT(UI_TILE_FRAME_RGB, 0x000000);
}

static void test_a_neighbour_stands_the_gap_from_the_frame(void)
{
    const UiTileRect host = { 19, 112, 288, 130 };
    CHECK_EQ_INT(ui_tile_next_x(host, 7), 19 + 288 + 7);
    CHECK_EQ_INT(ui_tile_next_y(host, 12), 112 + 130 + 12);
    /* the CD's Showcase: Performance 308,79 221x123 and its frame, Video 4 free pixels under it */
    const UiTileRect perf = { 308 - UI_TILE_FRAME, 79 - UI_TILE_FRAME, 221 + 2 * UI_TILE_FRAME, 123 + 2 * UI_TILE_FRAME };
    CHECK_EQ_INT(ui_tile_next_y(perf, UI_TILE_GAP_SHOWCASE) + UI_TILE_FRAME, 210);   /* Video's picture begins row 210 (frame rows 208-209) */
}

static void test_the_shadow_is_two_strips_with_a_square_corner(void)
{
    const UiTileRect tile = { 19, 112, 288, 130 };
    UiTileRect s[2];
    ui_tile_shadow_rects(tile, s);
    /* right of the tile, from UI_TILE_SHADOW below its top, as tall as the tile */
    CHECK_EQ_INT(s[0].x, 19 + 288);
    CHECK_EQ_INT(s[0].y, 112 + UI_TILE_SHADOW);
    CHECK_EQ_INT(s[0].w, UI_TILE_SHADOW);
    CHECK_EQ_INT(s[0].h, 130);
    /* under the tile, from UI_TILE_SHADOW in from its left, as far as the right strip (no pixel is in both) */
    CHECK_EQ_INT(s[1].x, 19 + UI_TILE_SHADOW);
    CHECK_EQ_INT(s[1].y, 112 + 130);
    CHECK_EQ_INT(s[1].w, 288 - UI_TILE_SHADOW);
    CHECK_EQ_INT(s[1].h, UI_TILE_SHADOW);
    CHECK_EQ_INT(s[1].x + s[1].w, s[0].x);
    /* the shadow's box is the tile moved by UI_TILE_SHADOW both ways: its area less the tile's overlap with it */
    CHECK_EQ_INT(s[0].w * s[0].h + s[1].w * s[1].h, 288 * 130 - (288 - UI_TILE_SHADOW) * (130 - UI_TILE_SHADOW));
}

/* a small note (E10): drawn at 3/5 where it is told, cut with "..." only when given a width it does not fit */
typedef struct { char text[64]; int x, y, num, den, calls; uint32_t colour; } NoteSeen;

static void note_draw(void *ctx, uint32_t colour, const char *text, int x, int y, int num, int den)
{
    NoteSeen *const n = ctx;
    snprintf(n->text, sizeof n->text, "%s", text);
    n->x = x, n->y = y, n->num = num, n->den = den, n->colour = colour, n->calls++;
}

static int note_width(void *ctx, const char *text, int num, int den)
{
    (void)ctx;
    return (int)strlen(text) * 6 * num / den;   /* a 6 px glyph at the size */
}

static void test_a_note_is_three_fifths_where_it_is_told(void)
{
    NoteSeen seen;
    memset(&seen, 0, sizeof seen);
    const UiNoteOps ops = { &seen, note_draw, note_width };
    ui_note(&ops, 0xfccc00, "only when cheat enabled", 150, 340, 0);
    CHECK_EQ_INT(seen.calls, 1);
    CHECK(strcmp(seen.text, "only when cheat enabled") == 0);
    CHECK_EQ_INT(seen.x, 150);
    CHECK_EQ_INT(seen.y, 340);
    CHECK_EQ_INT(seen.num, UI_NOTE_NUM);
    CHECK_EQ_INT(seen.den, UI_NOTE_DEN);
    CHECK_EQ_INT(UI_NOTE_NUM * 5, UI_NOTE_DEN * 3);   /* the measured 3/5 */
    CHECK_EQ_INT((int)seen.colour, 0xfccc00);
    ui_note(&ops, 0, "short", 10, 20, 400);   /* it fits: left whole */
    CHECK(strcmp(seen.text, "short") == 0);
    ui_note(&ops, 0, "a note far too long for its place", 10, 20, 60);   /* it does not: cut with the dots, never wider than the room */
    CHECK(strstr(seen.text, "...") != NULL);
    CHECK(note_width(NULL, seen.text, UI_NOTE_NUM, UI_NOTE_DEN) <= 60);
    const int calls = seen.calls;
    ui_note(&ops, 0, "", 10, 20, 0);   /* nothing to say: nothing drawn */
    CHECK_EQ_INT(seen.calls, calls);
}

/* a table's column head (E6): at 2/3 where it is told */
typedef struct { char text[32]; int x, y, num, den, calls; } HeadSeen;

static void head_draw(void *ctx, const char *text, int x, int y, int num, int den)
{
    HeadSeen *const h = ctx;
    snprintf(h->text, sizeof h->text, "%s", text);
    h->x = x, h->y = y, h->num = num, h->den = den, h->calls++;
}

static void test_a_column_head_is_two_thirds_where_it_is_told(void)
{
    HeadSeen seen;
    memset(&seen, 0, sizeof seen);
    const UiHeaderOps ops = { &seen, head_draw };
    ui_table_header(&ops, "BEST TIME", 372, 100);
    CHECK_EQ_INT(seen.calls, 1);
    CHECK(strcmp(seen.text, "BEST TIME") == 0);
    CHECK_EQ_INT(seen.x, 372);
    CHECK_EQ_INT(seen.y, 100);
    CHECK_EQ_INT(seen.num * 3, seen.den * 2);   /* the measured 2/3 */
    ui_table_header(&ops, "", 0, 0);            /* nothing to say: nothing drawn */
    CHECK_EQ_INT(seen.calls, 1);
}

/* E7, a label and its value on one baseline: the focus style is chosen first, then the label and the value at their own x, same y */
typedef struct { int style, calls; char text[2][16]; int x[2], y[2]; } RowSeen;

static void row_select(void *ctx, int style) { ((RowSeen *)ctx)->style = style; }

static void row_text(void *ctx, const char *text, int x, int y)
{
    RowSeen *const r = ctx;
    if (r->calls < 2) snprintf(r->text[r->calls], sizeof r->text[0], "%s", text), r->x[r->calls] = x, r->y[r->calls] = y;
    r->calls++;
}

static void test_a_row_is_a_label_and_a_value_on_one_baseline(void)
{
    RowSeen seen;
    memset(&seen, 0, sizeof seen);
    const UiRowOps ops = { &seen, row_select, row_text };
    ui_label_value_row(&ops, "Weather", "Rain", 6, 0xc3, 0x19c, 1);
    CHECK_EQ_INT(seen.calls, 2);
    CHECK_EQ_INT(seen.style, 1);
    CHECK(strcmp(seen.text[0], "Weather") == 0);
    CHECK(strcmp(seen.text[1], "Rain") == 0);
    CHECK_EQ_INT(seen.x[0], 6);
    CHECK_EQ_INT(seen.x[1], 0xc3);
    CHECK_EQ_INT(seen.y[0], 0x19c);
    CHECK_EQ_INT(seen.y[1], 0x19c);
    ui_label_value_row(&ops, "Reverse", "Off", 0x150, 0x1f0, 0x19c, 0);
    CHECK_EQ_INT(seen.style, 0);   /* not lit: the plain style, set again each row */
}

/* E9, a row of a list: the label at its x, the value ending at its right edge, both on one baseline in the style of the row's state */
typedef struct { int calls; int32_t style[2]; char text[2][16]; int x[2], y[2]; } ListSeen;

static void list_text(void *ctx, int32_t style, const char *text, int32_t x, int32_t y)
{
    ListSeen *const l = ctx;
    if (l->calls < 2) l->style[l->calls] = style, l->x[l->calls] = x, l->y[l->calls] = y, snprintf(l->text[l->calls], sizeof l->text[0], "%s", text);
    l->calls++;
}

static int32_t list_width(void *ctx, const char *text) { (void)ctx; return (int32_t)strlen(text) * 10; }

static void test_a_list_row_puts_the_value_against_its_right_edge_in_the_states_style(void)
{
    static const struct { UiRowState state; int32_t style; } WANT[] = { { UI_ROW_PLAIN, 0 }, { UI_ROW_LIT, 1 }, { UI_ROW_DIM, TEXT_DIM } };
    for (size_t i = 0; i < sizeof WANT / sizeof WANT[0]; i++) {
        ListSeen seen;
        memset(&seen, 0, sizeof seen);
        const UiListOps ops = { &seen, list_text, list_width };
        ui_list_row(&ops, "Sky", "Off", 9, 493, 120, WANT[i].state);
        CHECK_EQ_INT(seen.calls, 2);
        CHECK(strcmp(seen.text[0], "Sky") == 0);
        CHECK(strcmp(seen.text[1], "Off") == 0);
        CHECK_EQ_INT(seen.x[0], 9);
        CHECK_EQ_INT(seen.x[1], 493 - 30);
        CHECK_EQ_INT(seen.y[0], 120);
        CHECK_EQ_INT(seen.y[1], 120);
        CHECK_EQ_INT(seen.style[0], WANT[i].style);
        CHECK_EQ_INT(seen.style[1], WANT[i].style);
    }
}

static void test_a_list_row_without_a_label_is_its_value_alone(void)
{
    ListSeen seen;
    memset(&seen, 0, sizeof seen);
    const UiListOps ops = { &seen, list_text, list_width };
    ui_list_row(&ops, NULL, "Ultra", 0, 493, 262, UI_ROW_LIT);
    CHECK_EQ_INT(seen.calls, 1);
    CHECK_EQ_INT(seen.x[0], 493 - 50);
}

/* a screen's title stands where the originals' do, at their size; the screen puts the ink */
typedef struct {
    int calls, x, y, num, den;
    const char *text;
} TitleSeen;

static void title_draw(void *ctx, const char *text, int x, int y, int num, int den)
{
    TitleSeen *const s = ctx;
    s->calls++, s->text = text, s->x = x, s->y = y, s->num = num, s->den = den;
}

static void test_a_title_stands_at_the_originals_place_and_size(void)
{
    TitleSeen seen = { 0 };
    const UiTitleOps ops = { &seen, title_draw };
    ui_title(&ops, "Network Setup");
    CHECK_EQ_INT(seen.calls, 1);
    CHECK(strcmp(seen.text, "Network Setup") == 0);
    CHECK_EQ_INT(seen.x, 8);
    CHECK_EQ_INT(seen.y, 56);
    CHECK_EQ_INT(seen.num, 33);
    CHECK_EQ_INT(seen.den, 20);
}

/* the Car Setup panel's row: a cream label and a white value (both yellow lit, both dim off); a switch's value ends at the right edge, a choice's
 * is centred between its arrows */
static void test_a_setup_row_is_a_label_and_a_white_value(void)
{
    static const struct { UiRowState state; int choice; int32_t label, value; int x; } WANT[] = {
        { UI_ROW_PLAIN, 0, TEXT_CREAM, TEXT_WHITE, 400 - 50 }, { UI_ROW_PLAIN, 1, TEXT_CREAM, TEXT_WHITE, 200 + (100 - 50) / 2 },
        { UI_ROW_LIT, 0, TEXT_YELLOW, TEXT_YELLOW, 400 - 50 }, { UI_ROW_DIM, 0, TEXT_DIM, TEXT_DIM, 400 - 50 } };
    for (size_t i = 0; i < sizeof WANT / sizeof WANT[0]; i++) {
        ListSeen seen;
        memset(&seen, 0, sizeof seen);
        const UiListOps ops = { &seen, list_text, list_width };
        ui_setup_row(&ops, "Color", "Rosso", 100, (UiSetupSpan){ 200, 300, 400 }, 50, WANT[i].choice, WANT[i].state);
        CHECK_EQ_INT(seen.calls, 2);
        CHECK_EQ_INT(seen.x[0], 100);
        CHECK_EQ_INT(seen.x[1], WANT[i].x);
        CHECK_EQ_INT(seen.y[1], 50);
        CHECK_EQ_INT(seen.style[0], WANT[i].label);
        CHECK_EQ_INT(seen.style[1], WANT[i].value);
    }
}

/* E8: the ink stands the margin from the tile's left and bottom, whatever the mask's own blank columns and rows are; the gallery's margin is 7 */
static void test_a_tile_label_is_placed_by_its_ink(void)
{
    const UiTileLabelAt at = ui_tile_label_at(133, 173, 109, UI_TILE_LABEL_MARGIN_GALLERY, 2, 11);
    CHECK_EQ_INT(UI_TILE_LABEL_MARGIN_GALLERY, 7);
    CHECK_EQ_INT(at.x + 2, 133 + 7);                 /* the ink's first column */
    CHECK_EQ_INT(at.y + 11, 173 + 109 - 1 - 7);      /* the ink's last row */
    CHECK_EQ_INT(ui_tile_label_at(0, 0, 50, 5, 0, 0).x, 5);   /* a style's own margin is honoured */
}

static void test_a_list_row_without_a_value_is_its_label_alone(void)
{
    ListSeen seen;
    memset(&seen, 0, sizeof seen);
    const UiListOps ops = { &seen, list_text, list_width };
    ui_list_row(&ops, "Customize", NULL, 6, 493, 380, UI_ROW_LIT);
    ui_list_row(&ops, "Miscellaneous", "", 6, 493, 404, UI_ROW_PLAIN);
    CHECK_EQ_INT(seen.calls, 2);
    CHECK(strcmp(seen.text[0], "Customize") == 0);
    CHECK_EQ_INT(seen.x[0], 6);
    CHECK_EQ_INT(seen.y[1], 404);
}

/* a centred line (our credits pages): the text stands with its middle at cx, measured at the size it is drawn at, in the colour it is given */
typedef struct { uint32_t colour; char text[16]; int x, y, num, den, calls, measured_num, measured_den; } CentredSeen;

static void centred_draw(void *ctx, uint32_t colour, const char *text, int x, int y, int num, int den)
{
    CentredSeen *const c = ctx;
    c->colour = colour, c->x = x, c->y = y, c->num = num, c->den = den, c->calls++;
    snprintf(c->text, sizeof c->text, "%s", text);
}

static int centred_width(void *ctx, const char *text, int num, int den)
{
    CentredSeen *const c = ctx;
    c->measured_num = num, c->measured_den = den;
    return (int)strlen(text) * 10 * num / den;
}

static void test_a_centred_line_has_its_middle_at_cx_measured_at_its_size(void)
{
    CentredSeen seen;
    memset(&seen, 0, sizeof seen);
    const UiNoteOps ops = { &seen, centred_draw, centred_width };
    ui_centred(&ops, 7u, "Seattle", 320, 40, (UiSize){ 2, 1 });
    CHECK_EQ_INT(seen.calls, 1);
    CHECK(strcmp(seen.text, "Seattle") == 0);
    CHECK_EQ_INT(seen.x, 320 - 70);
    CHECK_EQ_INT(seen.y, 40);
    CHECK_EQ_INT((int)seen.colour, 7);
    CHECK_EQ_INT(seen.num, 2);
    CHECK_EQ_INT(seen.den, 1);
    CHECK_EQ_INT(seen.measured_num, 2);
    CHECK_EQ_INT(seen.measured_den, 1);
}

int main(void)
{
    test_a_list_row_puts_the_value_against_its_right_edge_in_the_states_style();
    test_a_list_row_without_a_label_is_its_value_alone();
    test_a_list_row_without_a_value_is_its_label_alone();
    test_a_centred_line_has_its_middle_at_cx_measured_at_its_size();
    test_a_tile_label_is_placed_by_its_ink();
    test_the_foot_has_its_margins_and_a_centred_group();
    test_the_selector_triangles_keep_the_cds_gaps_from_the_widest_line();
    test_a_name_that_fits_is_left_alone();
    test_a_wide_name_shrinks_to_the_first_size_it_fits_at();
    test_a_name_too_wide_even_at_the_smallest_size_is_cut();
    test_the_cut_mode_never_shrinks();
    test_an_empty_text_draws_nothing();
    test_the_longest_edition_name_is_drawn();
    test_each_triangle_is_the_cds_size_with_room_for_its_outline_and_shadow();
    test_the_outline_is_one_pixel_on_the_slopes_as_the_cds_is();
    test_the_triangles_point_outwards();
    test_the_gaps_are_the_cds();
    test_a_wide_label_is_not_given_triangles_on_its_text();
    test_the_tile_metrics_are_the_cds();
    test_a_neighbour_stands_the_gap_from_the_frame();
    test_the_shadow_is_two_strips_with_a_square_corner();
    test_a_note_is_three_fifths_where_it_is_told();
    test_a_column_head_is_two_thirds_where_it_is_told();
    test_a_row_is_a_label_and_a_value_on_one_baseline();
    test_a_setup_row_is_a_label_and_a_white_value();
    test_a_title_stands_at_the_originals_place_and_size();
    return TEST_REPORT();
}
