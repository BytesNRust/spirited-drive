/* Where the pad keyboard's parts go (pad_keyboard_draw.h): inside the screen, under the name box, centred, the cells not overlapping, and what is drawn. */
#include "game/frontend/pad_keyboard_draw.h"
#include "test.h"

#include <string.h>

typedef struct {
    int panels, cells, selected, footers;
    int px, py, pw, ph;
    int cx[64], cy[64];
    char glyph[64];
    char glyphs[256];   /* every cell's text, one after the other */
    int cw[64];
    char foot[96];
    int foot_cx, foot_y;
    int selected_col_glyph;
} Rec;

static void r_panel(void *c, int x, int y, int w, int h)
{
    Rec *r = c;
    r->panels++, r->px = x, r->py = y, r->pw = w, r->ph = h;
}
static void r_cell(void *c, int x, int y, int w, int h, const char *glyph, int selected)
{
    Rec *r = c;
    CHECK(w >= PADKB_CELL_W);   /* the actions are wider than a key */
    CHECK_EQ_INT(h, PADKB_CELL_H);
    if (strlen(r->glyphs) + strlen(glyph) + 1 < sizeof r->glyphs) strcat(r->glyphs, glyph), strcat(r->glyphs, ",");
    if (r->cells < 64) r->cx[r->cells] = x, r->cy[r->cells] = y, r->cw[r->cells] = w, r->glyph[r->cells] = glyph[0];
    if (selected) r->selected++, r->selected_col_glyph = glyph[0];
    r->cells++;
}
static void r_footer(void *c, const char *text, int cx, int y)
{
    Rec *r = c;
    r->footers++, r->foot_cx = cx, r->foot_y = y;
    strncpy(r->foot, text, sizeof r->foot - 1);
}

static Rec draw(PadKbMode mode, int text_len)
{
    Rec r;
    memset(&r, 0, sizeof r);
    PadKb k;
    padkb_open(&k, mode, text_len);
    const PadKbDraw d = { &r, r_panel, r_cell, r_footer, NULL };
    padkb_draw(&k, &d);
    return r;
}

static void test_every_mode_fits_the_screen_under_the_name_box_and_is_centred(void)
{
    for (PadKbMode m = PADKB_NAME; m <= PADKB_KEY; m++) {
        PadKb k;
        padkb_open(&k, m, 0);
        const PadKbGeom g = padkb_geom(&k);
        CHECK(g.panel_x >= 0);
        CHECK(g.panel_x + g.panel_w <= PADKB_SCREEN_W);
        CHECK(g.panel_y >= 290);   /* the name box ends at 290 */
        CHECK(g.panel_y + g.panel_h + PADKB_BOTTOM_MARGIN <= PADKB_SCREEN_H);
        CHECK_EQ_INT(g.panel_x * 2 + g.panel_w, PADKB_SCREEN_W);
        CHECK(g.foot_y + PADKB_FOOT_H <= g.panel_y + g.panel_h);
        CHECK(g.grid_x >= g.panel_x + PADKB_PANEL_PAD);
    }
}

static void test_the_footer_stands_clear_of_the_last_row_of_keys_in_every_mode(void)
{
    for (PadKbMode m = PADKB_NAME; m <= PADKB_KEY; m++) {
        PadKb k;
        padkb_open(&k, m, 0);
        const PadKbGeom g = padkb_geom(&k);
        CHECK(g.foot_y - (g.grid_y + (padkb_rows(&k) + 1) * PADKB_CELL_H) >= PADKB_FOOT_GAP);   /* under the action row */
    }
}

static void test_the_name_keyboard_draws_forty_cells_one_selected_and_its_footer(void)
{
    const Rec r = draw(PADKB_NAME, 0);
    CHECK_EQ_INT(r.panels, 1);
    CHECK_EQ_INT(r.cells, 45);   /* the forty keys and Space, Shift, 123, OK, Cancel */
    CHECK_EQ_INT(r.selected, 1);
    CHECK_EQ_INT(r.selected_col_glyph, '1');   /* the cursor starts on the first cell */
    CHECK_EQ_INT(r.footers, 1);
    CHECK(strstr(r.foot, "Type") != NULL && strstr(r.foot, "Delete") != NULL);   /* the legend names the two buttons the keyboard needs */
    CHECK_EQ_INT(r.selected, 1);
    CHECK_EQ_INT(r.foot_cx, 320);
}

static void test_the_name_keyboard_draws_its_actions_in_a_row_under_the_keys(void)
{
    const Rec r = draw(PADKB_NAME, 0);
    CHECK(strstr(r.glyphs, "Space,Shift,123,OK,Cancel,") != NULL);
    CHECK_EQ_INT(r.cy[40], r.cy[39] + PADKB_CELL_H);   /* the first action is on the row under the last key's */
    CHECK_EQ_INT(r.cx[40], r.cx[0]);   /* from the grid's left edge */
    CHECK_EQ_INT(r.cx[44] + r.cw[44], r.cx[9] + PADKB_CELL_W);   /* to its right edge */
}

static void test_the_key_keyboard_leaves_its_blank_cells_out_and_has_no_case_hint(void)
{
    const Rec r = draw(PADKB_KEY, 0);
    CHECK_EQ_INT(r.cells, 39);   /* 37 keys, OK and Cancel */
    CHECK(strstr(r.glyphs, "Case") == NULL && strstr(r.glyphs, "Space") == NULL);
}

static void test_the_address_keyboard_is_twelve_cells(void)
{
    const Rec r = draw(PADKB_ADDRESS, 0);
    CHECK_EQ_INT(r.cells, 14);   /* 12 keys, OK and Cancel */
}

static void test_no_two_cells_overlap_and_all_lie_in_the_panel(void)
{
    const Rec r = draw(PADKB_NAME, 0);
    for (int i = 0; i < r.cells; i++) {
        CHECK(r.cx[i] >= r.px && r.cx[i] + r.cw[i] <= r.px + r.pw);
        CHECK(r.cy[i] >= r.py && r.cy[i] + PADKB_CELL_H <= r.py + r.ph - PADKB_FOOT_H - PADKB_FOOT_GAP);
        for (int j = i + 1; j < r.cells; j++)
            CHECK(r.cy[i] != r.cy[j] || r.cx[i] + r.cw[i] <= r.cx[j] || r.cx[j] + r.cw[j] <= r.cx[i]);
    }
}

static void test_the_legend_given_replaces_the_default_footer(void)
{
    Rec r;
    memset(&r, 0, sizeof r);
    PadKb k;
    padkb_open(&k, PADKB_NAME, 0);
    const PadKbDraw d = { &r, r_panel, r_cell, r_footer, "Y Type   LT Delete" };
    padkb_draw(&k, &d);
    CHECK(strcmp(r.foot, "Y Type   LT Delete") == 0);
    CHECK(strcmp(draw(PADKB_NAME, 0).foot, padkb_footer(PADKB_NAME)) == 0);   /* none given: the default */
}

static void test_the_ink_is_centred_in_the_cell_with_its_shadow(void)
{
    /* ink columns 3..12 and a 2 px shadow take 12 of 46: 17 free each side, the pen 14 in */
    CHECK_EQ_INT(padkb_ink_pen(46, 3, 12, 2), 14);
    /* the ink then spans 17 .. 26 + 2 shadow: 17 blank before, 17 after */
    const int pen = padkb_ink_pen(46, 3, 12, 2);
    CHECK_EQ_INT(pen + 3, 46 - (pen + 12 + 2) - 1);
    CHECK_EQ_INT(padkb_ink_pen(24, 4, 17, 2), 0);
}

int main(void)
{
    test_the_ink_is_centred_in_the_cell_with_its_shadow();
    test_the_legend_given_replaces_the_default_footer();
    test_every_mode_fits_the_screen_under_the_name_box_and_is_centred();
    test_the_footer_stands_clear_of_the_last_row_of_keys_in_every_mode();
    test_the_name_keyboard_draws_its_actions_in_a_row_under_the_keys();
    test_the_name_keyboard_draws_forty_cells_one_selected_and_its_footer();
    test_the_key_keyboard_leaves_its_blank_cells_out_and_has_no_case_hint();
    test_the_address_keyboard_is_twelve_cells();
    test_no_two_cells_overlap_and_all_lie_in_the_panel();
    return TEST_REPORT();
}
