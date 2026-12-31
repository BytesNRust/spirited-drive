/* What draws over the generated sky (sky_behind.h): the marker stays and the sky's own colour takes the effect. */
#include "tests/test.h"

#include "game/gfx/raster_record.h"
#include "game/gfx/sky_behind.h"
#include "game/gfx/sprite_scaled.h"

#include "core/raster/flat.h"

#include <string.h>

enum { W = 8, H = 4, BLACK = 0, WHITE = 1, GREY = 2, LAND = 3, LIT_LAND = 4, DUST = 5, MARKER = 9, MIRROR = 8, DOOR = 7, DARK_WHITE = 10 };

static uint8_t pixels[W * H], palette[768], table[256][256];
static uint32_t sky[W * H];
static const uint8_t *rows[256];
static struct RasterRecorder recorder;

static void colour(int i, int r, int g, int b) { palette[3 * i] = (uint8_t)r, palette[3 * i + 1] = (uint8_t)g, palette[3 * i + 2] = (uint8_t)b; }

/* texel BLACK leaves all as it is; GREY adds 100 to each channel; DUST mixes half toward a brown */
static void tables(void)
{
    colour(WHITE, 255, 255, 255), colour(GREY, 100, 100, 100), colour(LAND, 10, 10, 10), colour(LIT_LAND, 110, 110, 110);
    colour(DUST, 60, 40, 20), colour(DARK_WHITE, 187, 167, 147);
    for (int t = 0; t < 256; t++) {
        for (int i = 0; i < 256; i++) table[t][i] = (uint8_t)i;
        rows[t] = table[t];
    }
    table[GREY][BLACK] = GREY, table[GREY][WHITE] = WHITE, table[GREY][LAND] = LIT_LAND, table[GREY][MARKER] = GREY;
    table[DUST][BLACK] = DUST, table[DUST][WHITE] = DARK_WHITE, table[DUST][MARKER] = DUST;
}

/* a 4x1 sprite of the four texels, drawn over row 1 from column 0 */
static void draw(uint8_t a, uint8_t b, uint8_t c, uint8_t d, int recorded)
{
    uint8_t shape[0x14] = { 0x7b, 0, 0, 0, 4, 0, 1, 0 };
    shape[0x10] = a, shape[0x11] = b, shape[0x12] = c, shape[0x13] = d;
    const QuadTarget target = { .pixels = pixels, .pitch = W, .clip_right = W, .clip_bottom = H };
    if (recorded) raster_record_begin(&recorder, pixels);
    CHECK_EQ_INT(sprite_scaled_blend(&target, rows, shape, 4, 1, 0, 1), 0);
    if (recorded) raster_record_end(&recorder);
}

static void fill(void)
{
    memset(pixels, MARKER, sizeof pixels);
    pixels[W + 3] = LAND;
    for (int i = 0; i < W * H; i++) sky[i] = 0x00608090u;
}

static const SkyBehind under = { .sky = sky, .width = W, .palette = palette, .marker = MARKER, .mirror_marker = MIRROR, .door_marker = DOOR, .black = BLACK, .white = WHITE };

static void test_blend_over_the_sky(int recorded)
{
    fill();
    sky_behind_set(&under);
    draw(BLACK, GREY, DUST, GREY, recorded);
    sky_behind_set(NULL);
    CHECK_EQ_INT(pixels[W + 0], MARKER); CHECK_EQ_INT((int)sky[W + 0], 0x00608090);   /* black adds nothing: no box */
    CHECK_EQ_INT(pixels[W + 1], MARKER); CHECK_EQ_INT((int)sky[W + 1], 0x009eb2bc);   /* grey lightens: 100 + c * 155 / 255 */
    CHECK_EQ_INT(pixels[W + 2], MARKER); CHECK_EQ_INT((int)sky[W + 2], 0x006c685c);   /* dust mixes: dust + c * 127 / 255 */
    CHECK_EQ_INT(pixels[W + 3], LIT_LAND);   /* over the land: the table, as before */
    CHECK_EQ_INT((int)sky[W + 3], 0x00608090);
    CHECK_EQ_INT((int)sky[0], 0x00608090);
}

/* the mirror's picture is another buffer, its marker another index: the sky painted behind it later must still find it */
static void test_blend_keeps_the_mirror_marker(void)
{
    fill();
    pixels[W + 1] = MIRROR, pixels[W + 2] = DOOR;
    sky_behind_set(&under);
    draw(BLACK, GREY, DUST, GREY, 0);
    sky_behind_set(NULL);
    CHECK_EQ_INT(pixels[W + 1], MIRROR); CHECK_EQ_INT(pixels[W + 2], DOOR);
}

static void test_blend_without_a_sky(void)
{
    fill();
    draw(BLACK, GREY, DUST, GREY, 0);
    CHECK_EQ_INT(pixels[W + 0], MARKER); CHECK_EQ_INT(pixels[W + 1], GREY); CHECK_EQ_INT(pixels[W + 2], DUST);
}

/* a car's shadow over a crest reaches the sky: the sky is not shaded */
static void test_shade_keeps_the_sky(void)
{
    uint8_t remap[256];
    memset(remap, GREY, sizeof remap);
    fill();
    pixels[W + 1] = MIRROR;
    const QuadTarget target = { .pixels = pixels, .pitch = W, .clip_right = W, .clip_bottom = H };
    const int32_t quad[8] = { 0, 1, 3, 1, 3, 2, 0, 2 };
    sky_behind_set(&under);
    flat_polygon_shade(&target, remap, 4, quad, 0);
    CHECK_EQ_INT(pixels[W + 0], MARKER); CHECK_EQ_INT(pixels[W + 1], MIRROR); CHECK_EQ_INT(pixels[W + 3], GREY);
    sky_behind_set(NULL);
    flat_polygon_shade(&target, remap, 4, quad, 0);
    CHECK_EQ_INT(pixels[W + 0], GREY); CHECK_EQ_INT(pixels[W + 1], GREY);
}

/* a sprite's empty texels and a halo's level that adds nothing leave the sky as it was: rounding it there would draw their box (BYTES-864) */
static void test_what_adds_nothing_leaves_the_sky(void)
{
    static uint8_t shown[768];
    memcpy(shown, palette, sizeof shown);
    SkyBehind with = under;
    with.shown = shown;
    fill();
    sky_behind_set(&with);
    draw(BLACK, BLACK, BLACK, BLACK, 0);
    uint32_t word = 0x00608090u;
    sky_behind_add(&word, BLACK);
    sky_behind_set(NULL);
    CHECK_EQ_INT((int)word, 0x00608090);
    CHECK_EQ_INT((int)sky[W + 0], 0x00608090); CHECK_EQ_INT((int)sky[W + 2], 0x00608090);
}

/* with the colours the frame shows, a halo over the sky ends in one of them: it adds no colour to the picture (BYTES-864) */
static void test_the_result_is_a_colour_of_the_frame(void)
{
    test_what_adds_nothing_leaves_the_sky();
    static uint8_t shown[768];
    memcpy(shown, palette, sizeof shown);
    const uint8_t sum[3] = { 196, 228, 244 };
    memcpy(shown + 3 * MARKER, sum, 3), memcpy(shown + 3 * MIRROR, sum, 3), memcpy(shown + 3 * DOOR, sum, 3);   /* no pixel shows these */
    SkyBehind with = under;
    with.shown = shown;
    uint32_t word = 0x7f608090u;
    sky_behind_set(&with);
    sky_behind_add(&word, GREY);
    CHECK_EQ_INT((int)word, 0x7fffffff);   /* 196 228 244: the white, not a marker's; the top byte stays */
    word = 0x00608090u;
    sky_behind_mix(&word, DUST, DARK_WHITE);
    CHECK_EQ_INT((int)word, 0x006c685c);   /* smoke and shadows mix as they are: the frame's colours are too far apart for them, and their box showed */
    sky_behind_set(&under);
    word = 0x00608090u;
    sky_behind_add(&word, GREY);
    CHECK_EQ_INT((int)word, 0x00c4e4f4);   /* without them: the sum itself */
    shown[3 * WHITE] = 190, shown[3 * WHITE + 1] = 230, shown[3 * WHITE + 2] = 240;   /* the next frame's light */
    sky_behind_set(&with);
    word = 0x00608090u;
    sky_behind_add(&word, GREY);
    CHECK_EQ_INT((int)word, 0x00bee6f0);
    sky_behind_set(NULL);
}

int main(void)
{
    tables();
    test_blend_over_the_sky(0);
    test_blend_over_the_sky(1);
    test_blend_keeps_the_mirror_marker();
    test_blend_without_a_sky();
    test_shade_keeps_the_sky();
    test_the_result_is_a_colour_of_the_frame();
    return TEST_REPORT();
}
