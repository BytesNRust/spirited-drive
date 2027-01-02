/* port (engine 2): the shade of a grey road is a grey, though a violet of the cars' colours is nearer (Alpine 3 at dawn in the Diablo: the car's shadow was a violet box), and it follows the palette, the tint and the usable
 * entries. With the matching off there is no such table: the exe's is used. */
#include "tests/test.h"

#include "game/sys/palette.h"
#include "viewer/modern_road.h"
#include "viewer/shade_shown.h"

#include <string.h>

enum { ROAD = 10, VIOLET = 11, GREY = 12, HALF_VIOLET = 13, HALF_GREY = 14 };

static uint8_t palette[768];

static void set(int e, int r, int g, int b) { palette[3 * e] = (uint8_t)r, palette[3 * e + 1] = (uint8_t)g, palette[3 * e + 2] = (uint8_t)b; }

static void test_shade_keeps_the_grey(void)
{
    set(ROAD, 112, 112, 112);          /* its shade: 67 */
    set(VIOLET, 56, 55, 76);
    set(GREY, 81, 81, 81);
    set(HALF_VIOLET, 94, 92, 104);     /* half way from 112 to 81: 96 */
    set(HALF_GREY, 104, 104, 104);
    const float white[3] = { 1, 1, 1 };
    CHECK(shade_shown(palette) == NULL);
    modern_tables_as_shown(white);
    const uint8_t *full = shade_shown(palette);
    CHECK(full != NULL);
    if (full == NULL) return;
    CHECK_EQ_INT(full[ROAD], GREY);
    CHECK_EQ_INT(full[0], 0);
    for (int seen = 0; seen < 2; seen++) {
        const uint8_t *half = shade_shown_half(palette, full, seen);
        CHECK(half != NULL);
        if (half != NULL) CHECK_EQ_INT(half[ROAD], HALF_GREY);
    }
    uint8_t hidden[256] = { 0 };
    hidden[GREY] = 1;   /* an entry given to the cars: not the world's to pick */
    palette_world_hide(hidden);
    CHECK(shade_shown(palette)[ROAD] != GREY);
    palette_world_hide(NULL);
    CHECK_EQ_INT(shade_shown(palette)[ROAD], GREY);
    set(GREY, 0, 0, 0), set(VIOLET, 67, 67, 67);   /* another palette: made again */
    CHECK_EQ_INT(shade_shown(palette)[ROAD], VIOLET);
    modern_tables_as_shown(NULL);
    CHECK(shade_shown(palette) == NULL);
    CHECK(shade_shown_half(palette, full, 0) == NULL);
}

int main(void)
{
    test_shade_keeps_the_grey();
    return TEST_REPORT();
}
