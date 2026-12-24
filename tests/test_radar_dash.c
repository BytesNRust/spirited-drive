/* port: the dashboard's picture as Studio shows it to place a car's radar detector (formats/radar_dash.h): the CD bank's dash art with the lights,
 * dark, where the game draws them, in their box when the card moves them, gone when it hides them. A made-up bank. */
#include "formats/radar_dash.h"
#include "game/race/cockpit.h"

#include "test.h"

#include <stdint.h>
#include <string.h>

enum { SHAPES = 32, HEAD = 16, RECORD = 8 + 8 * COCKPIT_DASH_POINTS, POINTS_TYPE = 0x7c, PICTURE_TYPE = 0x7b, PALETTE_TYPE = 0x22, W = 640, H = 480,
       DASH = 1, SMLT = 4, SMDK = 5, BGLT = 6, BGDK = 7, BIG_W = 40, BIG_H = 10, SMALL_W = 8, SMALL_H = 8,
       ART = 7, DARK = 11, LIT = 9 };

static const char *const names[SHAPES] = { "!pal", "dash", "tach", "sped", "smlt", "smdk", "bglt", "bgdk", "gate", "gbak", "wstr", "wl06",
    "wl14", "wl22", "wl32", "wl45", "wr06", "wr14", "wr22", "wr32", "wr45", "num0", "num1", "num2", "num3", "num4", "num5", "num6",
    "num7", "num8", "num9", "numb" };

static uint8_t bank[0x10 + SHAPES * (8 + HEAD + RECORD) + 0x300 + W * H + 4 * BIG_W * BIG_H];
static size_t shape_at[SHAPES];

static void put32(uint8_t *p, int32_t v)
{
    const uint32_t u = (uint32_t)v;
    p[0] = (uint8_t)u, p[1] = (uint8_t)(u >> 8), p[2] = (uint8_t)(u >> 16), p[3] = (uint8_t)(u >> 24);
}

static size_t shape_bytes(int i)
{
    if (i == 0) return HEAD + 0x300;
    if (i == DASH) return HEAD + (size_t)W * H;
    if (i == BGLT || i == BGDK) return HEAD + BIG_W * BIG_H;
    if (i == SMLT || i == SMDK) return HEAD + SMALL_W * SMALL_H;
    return HEAD;
}

static const int light_x[6] = { 100, 150, 160, 170, 180, 190 };   /* the big one, then the five small: together x 100..198, y 300..310 */

static void make_bank(void)
{
    memset(bank, 0, sizeof bank);
    memcpy(bank, "SHPI", 4);
    put32(bank + 4, (int32_t)sizeof bank);
    bank[8] = SHAPES;
    size_t at = 0x10 + 8 * SHAPES;
    for (int i = 0; i < SHAPES; i++) {
        const size_t n = shape_bytes(i);
        uint8_t *shape = bank + at;
        shape_at[i] = at;
        memcpy(bank + 0x10 + 8 * i, names[i], 4);
        put32(bank + 0x10 + 8 * i + 4, (int32_t)at);
        put32(shape, (int32_t)(n << 8));   /* its points record follows */
        shape[n] = POINTS_TYPE;
        shape[0] = i == 0 ? PALETTE_TYPE : PICTURE_TYPE;
        const int w = i == DASH ? W : i == BGLT || i == BGDK ? BIG_W : i == SMLT || i == SMDK ? SMALL_W : 0;
        const int h = i == DASH ? H : i == BGLT || i == BGDK ? BIG_H : i == SMLT || i == SMDK ? SMALL_H : 0;
        if (w != 0) {
            put32(shape + 4, w | h << 16);
            memset(shape + HEAD, i == DASH ? ART : LIT, (size_t)w * h);
        }
        at += n + RECORD;
    }
    for (int i = DASH; i <= BGDK; i += i == DASH ? SMDK - DASH : 2) memset(bank + shape_at[i] + HEAD, i == DASH ? ART : DARK, shape_bytes(i) - HEAD);
    uint8_t *pal = bank + shape_at[0] + HEAD;
    memset(pal, 63, 0x300);
    for (int k = 0; k < 3; k++) pal[3 * ART + k] = 10, pal[3 * DARK + k] = 20;
    bank[shape_at[DASH] + shape_bytes(DASH) + 4] = COCKPIT_DASH_POINTS;
    for (int k = 0; k < COCKPIT_DASH_POINTS; k++) {
        uint8_t *p = bank + shape_at[DASH] + shape_bytes(DASH) + 8 + 8 * k;
        const int light = k >= 2 && k <= 7;
        put32(p, light ? light_x[k - 2] : k == 1 ? 400 : 200), put32(p + 4, light ? 300 : k == 1 ? 60 : 20);
    }
}

static uint8_t rgba[RADAR_SCREEN_W * RADAR_SCREEN_H * 4];
static const uint8_t art[3] = { 40, 40, 40 }, dark[3] = { 80, 80, 80 };   /* 10 and 20 of the VGA's 63 */

static int is(int x, int y, const uint8_t c[3])
{
    const uint8_t *p = rgba + 4 * (y * RADAR_SCREEN_W + x);
    return p[0] == c[0] && p[1] == c[1] && p[2] == c[2] && p[3] == 255;
}

int main(void)
{
    static const uint8_t fill[3] = { 55, 55, 55 }, edge[3] = { 120, 120, 120 };
    make_bank();
    bank[shape_at[DASH] + HEAD + 20 * W + 30] = 255;   /* the windshield's key index: not its colour but a flat grey */
    RadarBox own = { RADAR_OFF, 0, 0 };

    CHECK(radar_dash_picture(bank, sizeof bank, (RadarBox){ RADAR_DASH, 0, 0 }, rgba, &own));
    CHECK_EQ_INT(own.kind, RADAR_AT);
    CHECK(is(30, 20, (const uint8_t[3]){ 70, 82, 96 }));
    CHECK_EQ_INT(own.x, 149); CHECK_EQ_INT(own.y, 305);   /* the middle of x 100..198, y 300..310 */
    CHECK(is(0, 0, art) && is(100, 300, dark) && is(150, 300, dark) && is(145, 300, art));

    CHECK(radar_dash_picture(bank, sizeof bank, (RadarBox){ RADAR_OFF, 0, 0 }, rgba, &own));
    CHECK(is(100, 300, art) && is(150, 300, art));

    CHECK(radar_dash_picture(bank, sizeof bank, (RadarBox){ RADAR_AT, 449, 105 }, rgba, &own));
    CHECK_EQ_INT(own.x, 149); CHECK_EQ_INT(own.y, 305);   /* the dash's own, wherever the card puts them */
    CHECK(is(100, 300, art));
    CHECK(is(400, 100, dark) && is(450, 100, dark));   /* the lights, moved 300 right and 200 up */
    CHECK(is(396, 96, edge) && is(397, 97, fill) && is(501, 113, edge) && is(502, 113, art));

    CHECK(!radar_dash_picture(bank, shape_at[DASH] + 100, (RadarBox){ RADAR_DASH, 0, 0 }, rgba, &own));   /* a cut bank */
    memcpy(bank + 0x10 + 8 * BGDK, "none", 4);
    CHECK(!radar_dash_picture(bank, sizeof bank, (RadarBox){ RADAR_DASH, 0, 0 }, rgba, &own));
    return TEST_REPORT();
}
