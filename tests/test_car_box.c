/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The half width of a made-up body (formats/car_box.h). */
#include "formats/car_box.h"

#include <stdio.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

int main(void)
{
    /* a slab 200 wide and 500 long (only its corners), a mirror out to 120 on each side over 10 of the length */
    static const MeshVertex mirrored[] = {
        { -100, 0, -250 }, { -100, 0, 250 }, { 100, 0, -250 }, { 100, 0, 250 },
        { 100, 40, 80 }, { 120, 40, 80 }, { 120, 40, 90 }, { -100, 40, 80 }, { -120, 40, 80 }, { -120, 40, 90 },
    };
    static const uint32_t edges[][2] = { { 0, 1 }, { 2, 3 }, { 0, 2 }, { 1, 3 }, { 4, 5 }, { 5, 6 }, { 7, 8 }, { 8, 9 } };
    CHECK(car_box_half_width(mirrored, 10, edges, 8) == 100);

    /* a trailer: the rear two fifths are wider than the cab, and count */
    static const MeshVertex trailer[] = {
        { -90, 0, 50 }, { -90, 0, 250 }, { 90, 0, 50 }, { 90, 0, 250 },
        { -150, 0, -250 }, { -150, 0, -50 }, { 150, 0, -250 }, { 150, 0, -50 },
    };
    static const uint32_t sides[][2] = { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 } };
    CHECK(car_box_half_width(trailer, 8, sides, 4) == 150);

    /* a mirror that straddles two twentieths still does not count */
    static const MeshVertex straddle[] = { { 100, 0, -250 }, { 100, 0, 250 }, { -100, 0, -250 }, { 125, 0, 70 }, { 125, 0, 80 } };
    static const uint32_t across[][2] = { { 0, 1 }, { 3, 4 } };
    CHECK(car_box_half_width(straddle, 5, across, 2) == 100);

    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
