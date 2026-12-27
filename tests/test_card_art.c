/* The crop and resample behind a tournament's picture (core/formats/card_art.h). */
#include "formats/card_art.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

/* w x h: red on the left half, green on the right, the alpha given */
static PngImage halves(int w, int h, uint8_t alpha)
{
    PngImage img;
    memset(&img, 0, sizeof img);
    img.width = (uint32_t)w, img.height = (uint32_t)h;
    img.pixels = malloc((size_t)w * h * 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = img.pixels + 4 * ((size_t)y * w + x);
            p[0] = x < w / 2 ? 200 : 0, p[1] = x < w / 2 ? 0 : 200, p[2] = 0, p[3] = alpha;
        }
    return img;
}

static uint8_t out[28 * 12 * 4];
static int red(int x, int y) { return out[4 * (y * 28 + x)]; }
static int green(int x, int y) { return out[4 * (y * 28 + x) + 1]; }

int main(void)
{
    PngImage img = halves(28, 12, 255);
    card_art_fit(&img, 28, 12, 1.0, 0.5, 0.5, out);
    CHECK(memcmp(out, img.pixels, sizeof out) == 0);   /* its own size: untouched */
    free(img.pixels);

    img = halves(120, 12, 255);   /* wider than the card: the middle, half and half */
    card_art_fit(&img, 28, 12, 1.0, 0.5, 0.5, out);
    CHECK_EQ_INT(red(13, 5), 200);
    CHECK_EQ_INT(green(14, 5), 200);
    card_art_fit(&img, 28, 12, 1.0, 0.0, 0.5, out);   /* dragged to the left edge and past it: stays inside */
    CHECK_EQ_INT(red(27, 11), 200);
    CHECK_EQ_INT(green(27, 11), 0);
    card_art_fit(&img, 28, 12, 1.0, 9.0, 0.5, out);
    CHECK_EQ_INT(green(0, 0), 200);
    free(img.pixels);

    img = halves(28, 12, 255);   /* zoom 2: the middle quarter, the same halves stretched */
    card_art_fit(&img, 28, 12, 2.0, 0.5, 0.5, out);
    CHECK_EQ_INT(red(13, 0), 200);
    CHECK_EQ_INT(green(14, 11), 200);
    card_art_fit(&img, 28, 12, 2.0, 0.0, 0.0, out);
    CHECK_EQ_INT(red(27, 11), 200);
    free(img.pixels);

    img = halves(14, 6, 255);   /* smaller: scaled up */
    card_art_fit(&img, 28, 12, 1.0, 0.5, 0.5, out);
    CHECK_EQ_INT(red(0, 0), 200);
    CHECK_EQ_INT(green(27, 11), 200);
    free(img.pixels);

    img = halves(56, 24, 255);   /* twice the size: each pixel the mean of its four */
    for (int y = 0; y < 24; y++)
        for (int x = 0; x < 56; x++) img.pixels[4 * (y * 56 + x)] = x % 2 ? 100 : 200;
    card_art_fit(&img, 28, 12, 1.0, 0.5, 0.5, out);
    CHECK_EQ_INT(red(3, 3), 150);
    free(img.pixels);

    img = halves(28, 12, 0);   /* see-through: black, and opaque */
    card_art_fit(&img, 28, 12, 1.0, 0.5, 0.5, out);
    CHECK_EQ_INT(red(0, 0), 0);
    CHECK_EQ_INT(out[3], 255);
    free(img.pixels);

    PngImage indexed;
    memset(&indexed, 0, sizeof indexed);
    indexed.width = 28, indexed.height = 12, indexed.indexed = 1;
    indexed.pixels = calloc(28 * 12, 1);
    indexed.palette[1] = 77;   /* entry 0 is (0, 77, 0) */
    card_art_fit(&indexed, 28, 12, 1.0, 0.5, 0.5, out);
    CHECK_EQ_INT(green(5, 5), 77);
    free(indexed.pixels);

    double cx = 0.0, cy = 1.0, step = 0.0;   /* the part taken, for dragging it: kept inside */
    card_art_clamp(56, 12, 28, 12, 1.0, &cx, &cy, &step);
    CHECK(step == 1.0 && cx == 0.25 && cy == 0.5);
    cx = 0.9, cy = 0.0;
    card_art_clamp(56, 24, 28, 12, 2.0, &cx, &cy, &step);
    CHECK(step == 1.0 && cx == 0.75 && cy == 0.25);
    return TEST_REPORT();
}
