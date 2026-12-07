/* The race's pause menu on Lunar Springs (lunar_pause.h): Rusty's map, drawn in the pause art's palette, made grey with its red racing
 * line kept; the greys in the palette entries the pause art does not use; banks it cannot read, or a palette with no room, untouched. */
#include "tests/test.h"

#include "game/frontend/lunar_pause.h"
#include "formats/shape_bank.h"

#include <stdlib.h>
#include <string.h>

enum { HEADER = 16, DIR = 8, ENTRY = 16, PAL = 768, W = 8, H = 4, PX = W * H };
enum { ORANGE = 10, DARK_ORANGE = 11, RED = 7, RED_FREE = 8, BG = 20 };   /* palette indices */

static void put16(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v, b[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *b, uint32_t v) { put16(b, v & 0xffff), put16(b + 2, v >> 16); }

/* a bank with a "!pal" (6-bit) then one 8-bit W x H bitmap named `name`, its pixels `px`; its size */
static size_t bank_of(uint8_t *bank, const char *name, const uint8_t *px)
{
    const uint32_t pal_at = HEADER + 2 * DIR, bmp_at = pal_at + ENTRY + PAL, size = bmp_at + ENTRY + PX;
    memset(bank, 0, size);
    memcpy(bank, "SHPI", 4), put32(bank + 4, size), put32(bank + 8, 2), memcpy(bank + 12, "GIMX", 4);
    memcpy(bank + HEADER, "!pal", 4), put32(bank + HEADER + 4, pal_at);
    memcpy(bank + HEADER + DIR, name, 4), put32(bank + HEADER + DIR + 4, bmp_at);
    bank[pal_at] = 0x22, put16(bank + pal_at + 4, 256), put16(bank + pal_at + 6, 3);
    uint8_t *rgb = bank + pal_at + ENTRY;
    const uint8_t colours[][4] = { { ORANGE, 49, 26, 8 }, { DARK_ORANGE, 35, 20, 2 }, { RED, 63, 0, 0 }, { RED_FREE, 63, 0, 0 }, { BG, 10, 40, 40 } };
    for (size_t i = 0; i < sizeof colours / sizeof colours[0]; i++) memcpy(rgb + 3 * colours[i][0], colours[i] + 1, 3);
    rgb[3 * 255] = rgb[3 * 255 + 1] = rgb[3 * 255 + 2] = 63;
    bank[bmp_at] = 0x7B, put16(bank + bmp_at + 4, W), put16(bank + bmp_at + 6, H);
    memcpy(bank + bmp_at + ENTRY, px, PX);
    return size;
}

static uint8_t *rgb_of(uint8_t *bank) { return shape_bank_find(bank, (const uint8_t *)"!pal") + ENTRY; }
static uint8_t *px_of(uint8_t *bank, const char *name) { return shape_bank_find(bank, (const uint8_t *)name) + ENTRY; }
static int grey(const uint8_t *c) { return c[0] == c[1] && c[1] == c[2]; }

int main(void)
{
    static uint8_t pause[4096], map[4096], before_pause[4096], before_map[4096];
    uint8_t art[PX], pic[PX];
    memset(art, BG, PX), art[0] = RED, art[1] = ORANGE, art[2] = 255, art[3] = 0;   /* the art uses BG, RED, ORANGE, 255 and 0 */
    memset(pic, ORANGE, PX), pic[0] = RED, pic[1] = RED_FREE, pic[2] = DARK_ORANGE, pic[3] = 255;
    const size_t ps = bank_of(pause, "bgnd", art), ms = bank_of(map, "0000", pic);
    CHECK(shape_bank_valid(pause, ps) && shape_bank_valid(map, ms));
    memcpy(before_pause, pause, ps), memcpy(before_map, map, ms);

    CHECK_EQ_INT(lunar_pause_grey(pause, ps, map, ms), 1);
    const uint8_t *rgb = rgb_of(pause);
    const uint8_t *out = px_of(map, "0000");
    /* the art's own entries and pixels as they were */
    CHECK(memcmp(rgb + 3 * BG, before_pause + (rgb - pause) + 3 * BG, 3) == 0);
    CHECK(memcmp(rgb + 3 * ORANGE, before_pause + (rgb - pause) + 3 * ORANGE, 3) == 0);
    CHECK(memcmp(px_of(pause, "bgnd"), art, PX) == 0);
    /* the racing line's red, an entry the art uses: kept */
    CHECK_EQ_INT(out[0], RED);
    /* every other map pixel: a grey entry the art does not use */
    for (int i = 1; i < PX; i++) {
        CHECK(grey(rgb + 3 * out[i]));
        CHECK(out[i] != BG && out[i] != RED && out[i] != ORANGE && out[i] != 255 && out[i] != 0);
    }
    /* a red the art does not use is overwritten by the ramp: grey too, and the brighter orange the brighter grey, white the whitest */
    CHECK(rgb[3 * out[4]] > rgb[3 * out[2]]);
    CHECK(rgb[3 * out[3]] >= 60);

    /* again on a fresh pair: the same result (nothing kept between calls) */
    uint8_t first_map[PX];
    memcpy(first_map, out, PX);
    memcpy(pause, before_pause, ps), memcpy(map, before_map, ms);
    CHECK_EQ_INT(lunar_pause_grey(pause, ps, map, ms), 1);
    CHECK(memcmp(px_of(map, "0000"), first_map, PX) == 0);

    /* a map with no "0000", or a bank cut short: both untouched */
    memcpy(pause, before_pause, ps), memcpy(map, before_map, ms);
    memcpy(map + HEADER + DIR, "xxxx", 4);
    CHECK_EQ_INT(lunar_pause_grey(pause, ps, map, ms), 0);
    CHECK(memcmp(pause, before_pause, ps) == 0);
    memcpy(map, before_map, ms);
    CHECK_EQ_INT(lunar_pause_grey(pause, ps, map, ms - 4), 0);
    CHECK(memcmp(pause, before_pause, ps) == 0 && memcmp(map, before_map, ms) == 0);
    CHECK_EQ_INT(lunar_pause_grey(NULL, 0, map, ms), 0);

    /* an art that uses every entry but a few: no room for the greys, both untouched */
    {
        static uint8_t full[70000];
        enum { FW = 256, FH = 1 };
        const uint32_t pal_at = HEADER + 2 * DIR, bmp_at = pal_at + ENTRY + PAL, size = bmp_at + ENTRY + FW * FH;
        memcpy(full, pause, pal_at + ENTRY + PAL);
        put32(full + 4, size), put32(full + HEADER + DIR + 4, bmp_at);
        full[bmp_at] = 0x7B, put16(full + bmp_at + 4, FW), put16(full + bmp_at + 6, FH);
        for (int i = 0; i < FW; i++) full[bmp_at + ENTRY + i] = (uint8_t)(i < 256 - (LUNAR_PAUSE_MIN_GREYS - 1) ? i : 0);
        CHECK(shape_bank_valid(full, size));
        memcpy(map, before_map, ms);
        CHECK_EQ_INT(lunar_pause_grey(full, size, map, ms), 0);
        CHECK(memcmp(map, before_map, ms) == 0);
    }
    return TEST_REPORT();
}
