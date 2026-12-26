/* text_draw_smooth_no_rim (game/sys/text.h): the item letters in red with no light rim, as Control Central's RACE and the CD's DONE stand
 * in a screen's foot; text_draw_smooth's red keeps the titles' rim. With the CD's font: HOST RACE drawn both ways on a plain dark canvas,
 * the rim's colour counted. Skipped without original/. */
#include "game/sys/resource.h"
#include "game/sys/text.h"
#include "game/sys/text_soft.h"
#include "game/sys/video.h"
#include "test.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { W = 200, H = 40, BACK = 1 };

static uint8_t canvas[W * H];
static uint8_t pal[768];

uint8_t *video_target(int *w, int *h)
{
    *w = W, *h = H;
    return canvas;
}
void video_get_palette(uint8_t out[768]) { memcpy(out, pal, sizeof pal); }

/* a 6 x 6 x 6 cube and a grey ramp: every colour the letters ask for has a near entry */
static void make_palette(void)
{
    int i = 0;
    for (int r = 0; r < 6; r++)
        for (int g = 0; g < 6; g++)
            for (int b = 0; b < 6; b++, i++) pal[3 * i] = (uint8_t)(r * 51), pal[3 * i + 1] = (uint8_t)(g * 51), pal[3 * i + 2] = (uint8_t)(b * 51);
    for (int k = 0; i < 256; i++, k++) pal[3 * i] = pal[3 * i + 1] = pal[3 * i + 2] = (uint8_t)(k * 6);
    pal[3 * BACK] = 0x40, pal[3 * BACK + 1] = 0x38, pal[3 * BACK + 2] = 0x30;   /* the dark foot under the words */
}

static int nearest_to(int r, int g, int b)
{
    int best = 0, dist = 1 << 30;
    for (int i = 0; i < 256; i++) {
        const int dr = pal[3 * i] - r, dg = pal[3 * i + 1] - g, db = pal[3 * i + 2] - b, d = dr * dr + dg * dg + db * db;
        if (d < dist) dist = d, best = i;
    }
    return best;
}

static int count(int index)
{
    int n = 0;
    for (size_t i = 0; i < sizeof canvas; i++) n += canvas[i] == index;
    return n;
}

int main(void)
{
    char cd[512], probe[600];
    snprintf(cd, sizeof cd, "%s/original", TNFS_SOURCE_DIR);
    snprintf(probe, sizeof probe, "%s/FRONTEND/ART/FONTS/GRAVER18.FFN", cd);
    if (access(probe, R_OK) != 0) {
        printf("skip (no original/)\n");
        return TEST_REPORT();
    }
    resource_init(cd, 0);
    CHECK(text_init());
    make_palette();
    text_build_styles_from(pal);
    const int rim = nearest_to(TEXT_SOFT_RIM_R, TEXT_SOFT_RIM_G, TEXT_SOFT_RIM_B);
    CHECK(rim != BACK);

    memset(canvas, BACK, sizeof canvas);
    text_select(TEXT_RED);
    text_draw_smooth("HOST RACE", 10, 10, 11, 12);
    const int with_rim = count(rim);
    CHECK(with_rim > 20);   /* the titles' rim round the red letters */

    memset(canvas, BACK, sizeof canvas);
    text_select(TEXT_RED);
    text_draw_smooth_no_rim("HOST RACE", 10, 10, 11, 12);
    CHECK_EQ_INT(count(rim), 0);
    CHECK(count(BACK) < W * H - 200);   /* the letters drawn */
    printf("rim pixels: %d with text_draw_smooth, %d with text_draw_smooth_no_rim\n", with_rim, count(rim));

    /* a title of the font's letters casts the CD titles' shadow: lighter at 2 px than the letters' hard one */
    enum { LIGHT = 172 };
    static uint8_t hard[W * H];
    memset(canvas, LIGHT, sizeof canvas);
    text_select(TEXT_RED);
    text_draw_smooth("LUNAR", 10, 10, 11, 12);
    memcpy(hard, canvas, sizeof canvas);
    memset(canvas, LIGHT, sizeof canvas);
    text_select(TEXT_RED);
    text_draw_title("LUNAR", 10, 10, 11, 12);
    int lighter = 0;
    for (size_t i = 0; i < sizeof canvas; i++) lighter += pal[3 * canvas[i] + 1] > pal[3 * hard[i] + 1] && hard[i] != LIGHT;
    CHECK(lighter > 10);
    return TEST_REPORT();
}
