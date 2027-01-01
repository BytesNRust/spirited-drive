/* The lamps of a track's boards from their yellow marks and lamps.txt (lamp_boards.h), on made-up boards. */
#include "game/race/lamp_boards.h"
#include "tests/test.h"

#include <string.h>

enum { W = 64, H = 32 };

static void mark(uint8_t *plane, int x0, int y0, int x1, int y1)
{
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) plane[y * W + x] = 1;
}

static void test_a_mark_alone_makes_a_lamp(void)
{
    uint8_t plane[W * H] = { 0 };
    mark(plane, 40, 7, 50, 9);
    const LampPlane b[1] = { { 10, W, H, plane } };
    StreetLamp l[8];
    CHECK_EQ_INT(lamp_boards_build(NULL, b, 1, l, 8), 1);
    CHECK_EQ_INT(l[0].scenery, 10);
    CHECK(l[0].width == W && l[0].height == H && l[0].lens == plane);
    CHECK(l[0].lens_rect[0] == 40 && l[0].lens_rect[1] == 7 && l[0].lens_rect[2] == 50 && l[0].lens_rect[3] == 9);
    CHECK(l[0].halo_x == 45 && l[0].halo_y == 10 && l[0].core == 5 && l[0].rim == 10 && !l[0].halo_around && !l[0].day);
    CHECK_EQ_INT(l[0].transparent, 255);
}

/* two bulbs on one board are two lamps; the line nearest to each gives its halo */
static void test_two_marks_and_their_lines(void)
{
    uint8_t plane[W * H] = { 0 };
    mark(plane, 4, 20, 12, 21);
    mark(plane, 40, 20, 41, 21), mark(plane, 44, 20, 46, 21);   /* a gap of two texels: the same bulb */
    const LampPlane b[1] = { { 22, W, H, plane } };
    StreetLamp l[8];
    CHECK_EQ_INT(lamp_boards_build("# comment\n22 43 19 3 6 around day\n22 8 19 2 4\n", b, 1, l, 8), 2);
    CHECK(l[0].lens_rect[0] == 4 && l[0].lens_rect[2] == 12 && l[0].halo_x == 8 && l[0].rim == 4 && !l[0].halo_around && !l[0].day);
    CHECK(l[1].lens_rect[0] == 40 && l[1].lens_rect[2] == 46 && l[1].halo_x == 43 && l[1].core == 3 && l[1].halo_around && l[1].day);
}

/* a line with no mark on its board is a glow with no lens (the burning barrels); a line for a board that is not there is nothing */
static void test_a_line_alone(void)
{
    const LampPlane b[1] = { { 29, W, H, NULL } };
    StreetLamp l[8];
    CHECK_EQ_INT(lamp_boards_build("29 25 24 6 20 around\n5 1 1 1 1\njunk\n", b, 1, l, 8), 1);
    CHECK(l[0].scenery == 29 && l[0].lens_rect[3] < l[0].lens_rect[1] && l[0].halo_x == 25 && l[0].halo_y == 24 && l[0].rim == 20 && l[0].halo_around);
    CHECK_EQ_INT(lamp_boards_build("29 25 24 6 20 around\n", b, 1, l, 0), 0);
}

/* the lens is the marked texels alone, not the whole box round them */
static void test_paint_takes_the_marked_texels(void)
{
    uint8_t plane[W * H] = { 0 }, px[W * H];
    memset(px, 9, sizeof px);
    plane[7 * W + 40] = plane[9 * W + 42] = 1;
    const LampPlane b[1] = { { 10, W, H, plane } };
    StreetLamp l[1];
    CHECK_EQ_INT(lamp_boards_build(NULL, b, 1, l, 1), 1);
    const uint8_t entry[STREET_LAMP_ENTRIES] = { 200, 201, 202 };
    const StreetLampPaint p = street_lamp_paint(&l[0], px, W, H, entry);
    CHECK_EQ_INT((int)p.lens, 2);
    CHECK(px[7 * W + 40] == 200 && px[9 * W + 42] == 200 && px[8 * W + 41] == 9);
}

int main(void)
{
    test_a_mark_alone_makes_a_lamp();
    test_two_marks_and_their_lines();
    test_a_line_alone();
    test_paint_takes_the_marked_texels();
    return TEST_REPORT();
}
