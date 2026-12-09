/* port (owner 2026-12-06, round 5): the card overlay (card_overlay.h): a strip of gradient where the badges stand, dark grey at each side edge
 * fading to nothing toward the centre, feathered at its top and bottom, the title under it and everything outside the strip left alone. */
#include "game/frontend/card_overlay.h"
#include "test.h"

#include <string.h>

enum { EDGE = 14, BELOW = CARD_BELOW_OTHER, W = 60, H = 120, CX = 10, CY = 20, CW = 41, CH = 90, LIGHT = 200 };

static void grey(uint8_t pal[768], uint8_t usable[256])
{
    for (int i = 0; i < 256; i++) pal[3 * i] = pal[3 * i + 1] = pal[3 * i + 2] = (uint8_t)i, usable[i] = 1;
}

static void flat(uint8_t *px) { memset(px, LIGHT, (size_t)W * H); }

static void paint(uint8_t *px, int lines)
{
    uint8_t pal[768], usable[256];
    grey(pal, usable);
    card_overlay_paint(px, W, H, pal, usable, CX, CY, CW, CH, BELOW, CARD_CAP_H, lines, lines);
}

static void test_the_strip_is_darkest_at_the_edges_and_clear_at_the_centre(void)
{
    uint8_t px[W * H];
    flat(px);
    paint(px, 2);
    const int floor_row = card_overlay_floor(CY, CH, BELOW, CARD_CAP_H), mid = floor_row - card_strip_height(2) / 2;
    CHECK(px[mid * W + CX] <= EDGE + 2);   /* the tiles' dark grey at the left edge */
    CHECK(px[mid * W + CX + CW - 1] <= EDGE + 2);   /* and the right */
    CHECK_EQ_INT(px[mid * W + CX + CW / 2], LIGHT);   /* nothing at the centre: the card's own picture */
    int last = 0;
    for (int col = CX; col <= CX + CW / 2; col++) {   /* lighter and lighter toward the centre, no step back */
        CHECK(px[mid * W + col] >= last);
        last = px[mid * W + col];
    }
    for (int col = CX; col < CX + CW; col++) CHECK_EQ_INT(px[mid * W + col], px[mid * W + CX + CW - 1 - (col - CX)]);   /* both sides alike */
    CHECK(px[mid * W + CX + CW / 4] > EDGE + 20 && px[mid * W + CX + CW / 4] < LIGHT);   /* a blend between */
}

static void test_the_strip_has_no_hard_top_or_bottom(void)
{
    uint8_t px[W * H];
    flat(px);
    paint(px, 2);
    const int floor_row = card_overlay_floor(CY, CH, BELOW, CARD_CAP_H), top = floor_row - card_strip_height(2) + 1, mid = (top + floor_row) / 2;
    CHECK(px[top * W + CX] > px[mid * W + CX] && px[top * W + CX] < LIGHT);   /* the first row is lighter than the middle, and not nothing */
    CHECK(px[floor_row * W + CX] > px[mid * W + CX] && px[floor_row * W + CX] < LIGHT);
    CHECK_EQ_INT(px[(top - 1) * W + CX], LIGHT);   /* the picture above is the picture */
    CHECK_EQ_INT(px[(floor_row + 1) * W + CX], LIGHT);   /* and the title's rows are left alone: nothing written over them */
    for (int row = floor_row + 1; row < CY + CH; row++)
        for (int col = 0; col < W; col++) CHECK_EQ_INT(px[row * W + col], LIGHT);
}

static void test_the_strip_is_as_high_as_the_lines(void)
{
    uint8_t two[W * H], three[W * H], none[W * H];
    flat(two), flat(three), flat(none);
    paint(two, 2), paint(three, 3), paint(none, 0);
    CHECK_EQ_INT(card_strip_height(0), 0);
    CHECK_EQ_INT(card_strip_height(3) - card_strip_height(2), CARD_LINE);
    for (size_t n = 0; n < sizeof none; n++) CHECK_EQ_INT(none[n], LIGHT);   /* no lines, no strip */
    const int floor_row = card_overlay_floor(CY, CH, BELOW, CARD_CAP_H), t2 = floor_row - card_strip_height(2), t3 = floor_row - card_strip_height(3);
    CHECK_EQ_INT(two[t2 * W + CX], LIGHT);
    CHECK(three[t2 * W + CX] < LIGHT);   /* the third line's room */
    CHECK_EQ_INT(three[t3 * W + CX], LIGHT);
}

static void test_nothing_outside_the_card(void)
{
    uint8_t px[W * H];
    flat(px);
    paint(px, 3);
    int outside = 0;
    for (int row = 0; row < H; row++)
        for (int col = 0; col < W; col++)
            if ((col < CX || col >= CX + CW) && px[row * W + col] != LIGHT) outside++;
    CHECK_EQ_INT(outside, 0);
}

static void test_the_baked_title_is_found_where_the_picture_has_it(void)
{
    int cap = 0;
    enum { INK = 77 };
    uint8_t pal[768], usable[256], px[W * H];
    grey(pal, usable);
    pal[3 * INK] = 238, pal[3 * INK + 1] = 0, pal[3 * INK + 2] = 0;
    flat(px);
    CHECK_EQ_INT(card_overlay_find_below(px, W, H, pal, CX, CY, CW, CH, BELOW, &cap), BELOW);   /* no title: the fallback */
    for (int i = 0; i < 5; i++) px[(CY + CH - 1 - 9) * W + CX + 3 + i] = INK;   /* a letter row, 9 rows above the last */
    px[(CY + CH - 1 - 2) * W + CX + 3] = INK;                                   /* one stray red pixel lower: not a title row */
    CHECK_EQ_INT(card_overlay_find_below(px, W, H, pal, CX, CY, CW, CH, BELOW, &cap), 9);
    for (int i = 0; i < 5; i++) px[(CY + CH - 1 - 6) * W + CX + 3 + i] = INK;   /* the capitals' last row is the lowest such row */
    CHECK_EQ_INT(card_overlay_find_below(px, W, H, pal, CX, CY, CW, CH, BELOW, &cap), 6);
    CHECK_EQ_INT(cap, 1);   /* one row of red: a capital one row high */
    for (int r = 1; r < 10; r++)   /* the race tile's capitals are ten rows */
        for (int i = 0; i < 5; i++) px[(CY + CH - 1 - 6 - r) * W + CX + 3 + i] = INK;
    CHECK_EQ_INT(card_overlay_find_below(px, W, H, pal, CX, CY, CW, CH, BELOW, &cap), 6);
    CHECK_EQ_INT(cap, 10);
    /* owner 2026-12-09: the car card's badges stand on the same row whatever the picture's title: only the other cards follow it */
    CHECK_EQ_INT(card_overlay_below_of(1, 1, px, W, H, pal, CX, CY, CW, CH, &cap), CARD_BELOW_CAR);
    CHECK_EQ_INT(cap, CARD_CAP_H);
    CHECK_EQ_INT(card_overlay_below_of(0, 1, px, W, H, pal, CX, CY, CW, CH, &cap), 6);
    CHECK_EQ_INT(cap, 10);
    CHECK_EQ_INT(card_overlay_below_of(0, 0, px, W, H, pal, CX, CY, CW, CH, &cap), CARD_BELOW_OTHER);
}

static void test_same_card_same_pixels(void)
{
    uint8_t a[W * H], b[W * H];
    flat(a);
    flat(b);
    paint(a, 2);
    paint(b, 2);
    CHECK(memcmp(a, b, sizeof a) == 0);
}

static void test_clipped_to_the_picture(void)
{
    uint8_t pal[768], usable[256], px[W * H];
    grey(pal, usable);
    flat(px);
    card_overlay_paint(px, W, H, pal, usable, -5, H - 30, W + 10, 60, BELOW, CARD_CAP_H, 3, 3);   /* off every side: no write outside px (ASan) */
    CHECK(px[(H - 1) * W + 0] <= LIGHT);
}

static void test_a_side_without_badges_has_no_gradient(void)
{
    uint8_t px[W * H];
    uint8_t pal[768], usable[256];
    grey(pal, usable);
    flat(px);
    card_overlay_paint(px, W, H, pal, usable, CX, CY, CW, CH, BELOW, CARD_CAP_H, 0, 2);   /* only the right has badges */
    const int floor_row = card_overlay_floor(CY, CH, BELOW, CARD_CAP_H), mid = floor_row - card_strip_height(2) / 2;
    for (int row = 0; row < H; row++)
        for (int col = 0; col < CX + CW / 2; col++) CHECK_EQ_INT(px[row * W + col], LIGHT);   /* the left half is the picture */
    CHECK(px[mid * W + CX + CW - 1] <= EDGE + 2);
    flat(px);
    card_overlay_paint(px, W, H, pal, usable, CX, CY, CW, CH, BELOW, CARD_CAP_H, 3, 1);   /* rows differ: each side as high as its own */
    const int t3 = floor_row - card_strip_height(3) + 1, t1 = floor_row - card_strip_height(1) + 1;
    CHECK(px[(t3 + 4) * W + CX] < LIGHT);
    CHECK(px[(t1 + 4) * W + CX + CW - 1] < LIGHT);
    CHECK_EQ_INT(px[(t1 - 2) * W + CX + CW - 1], LIGHT);   /* above the right's one line: nothing */
    flat(px);
    card_overlay_paint(px, W, H, pal, usable, CX, CY, CW, CH, BELOW, CARD_CAP_H, 0, 0);
    for (int i = 0; i < W * H; i++) CHECK_EQ_INT(px[i], LIGHT);
}

int main(void)
{
    test_the_strip_is_darkest_at_the_edges_and_clear_at_the_centre();
    test_the_strip_has_no_hard_top_or_bottom();
    test_the_strip_is_as_high_as_the_lines();
    test_a_side_without_badges_has_no_gradient();
    test_nothing_outside_the_card();
    test_the_baked_title_is_found_where_the_picture_has_it();
    test_same_card_same_pixels();
    test_clipped_to_the_picture();
    return TEST_REPORT();
}
