/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The wide dashboard picture: the template from a car's bank, and a finished picture made the game's art. */
#include "formats/wide_dash.h"
#include "formats/png.h"
#include "cockpit_donor.h"

#include <stdlib.h>

static const uint8_t *at(const PngImage *image, int x, int y)
{
    return image->pixels + 4 * ((size_t)y * image->width + (size_t)x);
}

static void put(uint8_t *rgba, int x, int y, int r, int g, int b, int a)
{
    uint8_t *p = rgba + 4 * ((size_t)y * WIDE_DASH_W + (size_t)x);
    p[0] = (uint8_t)r, p[1] = (uint8_t)g, p[2] = (uint8_t)b, p[3] = (uint8_t)a;
}

/* a screen of colour 8 but one see-through pixel; the template holds it at (352, 96) */
static void test_template(void)
{
    static uint8_t pal[768], screen[SCREEN_W * SCREEN_H];
    for (int i = 0; i < 256; i++) pal[3 * i] = 10, pal[3 * i + 1] = 20, pal[3 * i + 2] = 30;
    memset(screen, 8, sizeof screen);
    screen[0] = 0xff;
    ShpiDescEntry e[2];
    memset(e, 0, sizeof e);
    memcpy(e[0].name, "!pal", 4), memcpy(e[1].name, "dash", 4);
    e[0].type = 0x22, e[0].width = 256, e[0].height = 3, e[0].data = pal;
    e[1].type = 0x7b, e[1].width = SCREEN_W, e[1].height = SCREEN_H, e[1].data = screen, e[1].dir_index = 1;
    e[0].block_size = e[1].block_size = SHPI_BLOCK_AUTO;
    uint8_t *bank = NULL, *png = NULL;
    size_t bank_len = 0, png_len = 0;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(shpi_build(e, 2, &bank, &bank_len, &err), 1);
    CHECK_EQ_INT(wide_dash_template(bank, bank_len, &png, &png_len, &err), 1);
    PngImage image = { 0 };
    CHECK_EQ_INT(png_read(png, png_len, &image), PNG_OK);
    CHECK_EQ_INT(image.width, WIDE_DASH_W);
    CHECK_EQ_INT(image.height, WIDE_DASH_H);
    if (image.pixels != NULL && !image.indexed) {
        CHECK_EQ_INT(at(&image, 0, 0)[3], 0);
        CHECK_EQ_INT(at(&image, WIDE_DASH_X, WIDE_DASH_Y)[3], 0);       /* see-through on the screen */
        CHECK_EQ_INT(at(&image, WIDE_DASH_X + 1, WIDE_DASH_Y)[3], 255);
        CHECK_EQ_INT(at(&image, WIDE_DASH_X + 1, WIDE_DASH_Y)[0], 40);  /* 6-bit palette, as the game expands it */
        CHECK_EQ_INT(at(&image, WIDE_DASH_X - 1, WIDE_DASH_Y)[3], 0);
        CHECK_EQ_INT(at(&image, WIDE_DASH_X + SCREEN_W - 1, WIDE_DASH_Y + SCREEN_H - 1)[3], 255);
    }
    png_free(image.pixels);
    free(bank), free(png);
    CHECK_EQ_INT(wide_dash_template((const uint8_t *)"nonsense", 8, &png, &png_len, &err), 0);
    CHECK(err.message[0] != '\0');
}

/* a generated picture: dull red, a flat green windscreen from row 100 down to 300 */
static void test_apply_generated(void)
{
    uint8_t *rgba = malloc((size_t)WIDE_DASH_W * WIDE_DASH_H * 4), *png = NULL, *out = NULL;
    size_t png_len = 0, out_len = 0;
    if (rgba == NULL) { CHECK(rgba != NULL); return; }
    for (int y = 0; y < WIDE_DASH_H; y++)
        for (int x = 0; x < WIDE_DASH_W; x++) put(rgba, x, y, 100, 30, 30, 255);
    for (int y = 100; y < 300; y++)
        for (int x = 100; x < 1200; x++) put(rgba, x, y, 10, 240, 20, 255);
    CHECK_EQ_INT(png_write_rgba(rgba, WIDE_DASH_W, WIDE_DASH_H, &png, &png_len), PNG_OK);
    char mirror[40] = "unset";
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(wide_dash_apply(png, png_len, &out, &out_len, mirror, &err), 1);
    CHECK(strcmp(mirror, "mirror=960 100 180\n") == 0);
    PngImage image = { 0 };
    CHECK_EQ_INT(png_read(out, out_len, &image), PNG_OK);
    if (image.pixels != NULL && !image.indexed && image.width == WIDE_DASH_W) {
        CHECK_EQ_INT(at(&image, 50, 50)[3], 255);
        CHECK_EQ_INT(at(&image, 50, 50)[0], 100);
        CHECK_EQ_INT(at(&image, 200, 200)[3], 0);       /* green is glass */
        CHECK_EQ_INT(at(&image, 200, 200)[1], 0);       /* with no colour left */
        CHECK_EQ_INT(at(&image, 672, 400)[3], 0);       /* the frame's place is blank */
        CHECK_EQ_INT(at(&image, 672, 400)[0], 0);
        CHECK_EQ_INT(at(&image, 672, 96)[3], 255);      /* the roof's rows stay */
        CHECK_EQ_INT(at(&image, 352, 400)[3], 255);     /* the join starts whole */
        CHECK(at(&image, 372, 400)[3] > 0 && at(&image, 372, 400)[3] < 255);
        CHECK_EQ_INT(at(&image, 400, 400)[3], 0);
        CHECK_EQ_INT(at(&image, 351, 400)[3], 255);
    }
    png_free(image.pixels);
    free(rgba), free(png), free(out);
}

/* a picture that already has clear pixels keeps its greens: a green car's paint is not glass */
static void test_apply_finished(void)
{
    uint8_t *rgba = calloc((size_t)WIDE_DASH_W * WIDE_DASH_H, 4), *png = NULL, *out = NULL;
    size_t png_len = 0, out_len = 0;
    if (rgba == NULL) { CHECK(rgba != NULL); return; }
    put(rgba, 50, 50, 10, 240, 20, 255);
    put(rgba, 60, 50, 90, 90, 90, 0);
    CHECK_EQ_INT(png_write_rgba(rgba, WIDE_DASH_W, WIDE_DASH_H, &png, &png_len), PNG_OK);
    char mirror[40] = "unset";
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(wide_dash_apply(png, png_len, &out, &out_len, mirror, &err), 1);
    CHECK(mirror[0] == '\0');
    PngImage image = { 0 };
    CHECK_EQ_INT(png_read(out, out_len, &image), PNG_OK);
    if (image.pixels != NULL && !image.indexed && image.width == WIDE_DASH_W) {
        CHECK_EQ_INT(at(&image, 50, 50)[1], 240);
        CHECK_EQ_INT(at(&image, 50, 50)[3], 255);
        CHECK_EQ_INT(at(&image, 60, 50)[0], 0);
    }
    png_free(image.pixels);
    free(rgba), free(png), free(out);
}

static void test_apply_refused(void)
{
    uint8_t small[4 * 4 * 3] = { 0 }, *png = NULL, *out = NULL;
    size_t png_len = 0, out_len = 0;
    char mirror[40];
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(png_write_rgba(small, 4, 3, &png, &png_len), PNG_OK);
    CHECK_EQ_INT(wide_dash_apply(png, png_len, &out, &out_len, mirror, &err), 0);
    CHECK(strcmp(err.message, "the picture is 4 x 3: a wide dashboard picture is 1344 x 576") == 0);
    CHECK_EQ_INT(wide_dash_apply((const uint8_t *)"nonsense", 8, &out, &out_len, mirror, &err), 0);
    CHECK(strcmp(err.message, "the picture is not a PNG") == 0);
    free(png);
}

static int save(const char *dir, const char *name, const uint8_t *data, size_t len)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    const int ok = f != NULL && fwrite(data, 1, len, f) == len;
    if (f != NULL) fclose(f);
    return ok;
}

/* what tests/studio_wide_dash.sh works on: a car's bank, a generated picture and one of the wrong size */
static int write_fixtures(const char *dir)
{
    size_t bank_len = 0, len = 0;
    uint8_t *bank = donor_bank(&bank_len), *png = NULL, small[4 * 4 * 3] = { 0 };
    uint8_t *rgba = malloc((size_t)WIDE_DASH_W * WIDE_DASH_H * 4);
    if (rgba == NULL) return 1;
    for (int y = 0; y < WIDE_DASH_H; y++)
        for (int x = 0; x < WIDE_DASH_W; x++) put(rgba, x, y, 100, 30, 30, 255);
    for (int y = 100; y < 300; y++)
        for (int x = 100; x < 1200; x++) put(rgba, x, y, 10, 240, 20, 255);
    int ok = save(dir, "bank.FSH", bank, bank_len) && png_write_rgba(rgba, WIDE_DASH_W, WIDE_DASH_H, &png, &len) == PNG_OK
             && save(dir, "picture.png", png, len);
    free(png), png = NULL;
    ok = ok && png_write_rgba(small, 4, 3, &png, &len) == PNG_OK && save(dir, "small.png", png, len);
    free(png), free(rgba), free(bank);
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "write") == 0) return write_fixtures(argv[2]);
    test_template();
    test_apply_generated();
    test_apply_finished();
    test_apply_refused();
    return TEST_REPORT();
}
