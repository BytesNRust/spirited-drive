/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The checkerboard the time-trial ghost is seen through (core/raster/checker.c). */
#include "raster/checker.h"
#include "test.h"

#include <string.h>

static void every_other_pixel_of_what_was_drawn_shows(void)
{
    uint8_t picture[4 * 4], drawn[4 * 4];
    memset(picture, 1, sizeof picture);
    memset(drawn, 2, sizeof drawn);
    const QuadTarget t = { picture, 4, 0, 0, 4, 4 };
    checker_compose(&t, drawn, 1);
    static const uint8_t board[4 * 4] = { 2, 1, 2, 1,  1, 2, 1, 2,  2, 1, 2, 1,  1, 2, 1, 2 };
    CHECK(memcmp(picture, board, sizeof board) == 0);
}

static void the_squares_grow_with_the_cell(void)
{
    uint8_t picture[4 * 4], drawn[4 * 4];
    memset(picture, 1, sizeof picture);
    memset(drawn, 2, sizeof drawn);
    const QuadTarget t = { picture, 4, 0, 0, 4, 4 };
    checker_compose(&t, drawn, 2);
    static const uint8_t board[4 * 4] = { 2, 2, 1, 1,  2, 2, 1, 1,  1, 1, 2, 2,  1, 1, 2, 2 };
    CHECK(memcmp(picture, board, sizeof board) == 0);
}

static void nothing_outside_the_clip_is_touched(void)
{
    uint8_t picture[5 * 3], drawn[5 * 3];
    memset(picture, 1, sizeof picture);
    memset(drawn, 2, sizeof drawn);
    const QuadTarget t = { picture, 5, 1, 1, 4, 2 };   /* pitch 5: row 1, columns 1..3 */
    checker_compose(&t, drawn, 0);
    static const uint8_t board[5 * 3] = { 1, 1, 1, 1, 1,  1, 2, 1, 2, 1,  1, 1, 1, 1, 1 };
    CHECK(memcmp(picture, board, sizeof board) == 0);
}

int main(void)
{
    every_other_pixel_of_what_was_drawn_shows();
    the_squares_grow_with_the_cell();
    nothing_outside_the_clip_is_touched();
    return TEST_REPORT();
}
