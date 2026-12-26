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
    CHECK_EQ_INT(wide_dash_apply(png, png_len, NULL, &out, &out_len, mirror, &err), 1);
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
    CHECK_EQ_INT(wide_dash_apply(png, png_len, NULL, &out, &out_len, mirror, &err), 1);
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

/* a dull red picture with nothing clear and no green */
static uint8_t *red_picture(size_t *len)
{
    uint8_t *rgba = malloc((size_t)WIDE_DASH_W * WIDE_DASH_H * 4), *png = NULL;
    if (rgba == NULL) return NULL;
    for (int y = 0; y < WIDE_DASH_H; y++)
        for (int x = 0; x < WIDE_DASH_W; x++) put(rgba, x, y, 100, 30, 30, 255);
    CHECK_EQ_INT(png_write_rgba(rgba, WIDE_DASH_W, WIDE_DASH_H, &png, len), PNG_OK);
    free(rgba);
    return png;
}

/* the bank's mirror box, with the housing drawn round it */
static void test_mirror_box(void)
{
    size_t len = 0;
    uint8_t *bank = donor_bank(&len);
    int box[4] = { 0 };
    CHECK_EQ_INT(wide_dash_mirror_box(bank, len, box), 1);       /* its points 0 and 1: (10, 20) and (11, 20) */
    CHECK_EQ_INT(box[0], 4);
    CHECK_EQ_INT(box[1], 14);
    CHECK_EQ_INT(box[2], 17);
    CHECK_EQ_INT(box[3], 26);
    CHECK_EQ_INT(wide_dash_mirror_box((const uint8_t *)"nonsense", 8, box), 0);
    free(bank);
}

/* the picture is kept behind the mirror when asked, and nowhere else does anything change */
static void test_apply_behind_mirror(void)
{
    size_t len = 0, plain_len = 0, kept_len = 0;
    uint8_t *png = red_picture(&len), *plain = NULL, *kept = NULL;
    const int behind[4] = { 535, 48, 640, 103 };
    char mirror[40];
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(wide_dash_apply(png, len, NULL, &plain, &plain_len, mirror, &err), 1);
    CHECK_EQ_INT(wide_dash_apply(png, len, behind, &kept, &kept_len, mirror, &err), 1);
    PngImage a = { 0 }, b = { 0 };
    CHECK_EQ_INT(png_read(plain, plain_len, &a), PNG_OK);
    CHECK_EQ_INT(png_read(kept, kept_len, &b), PNG_OK);
    if (a.pixels != NULL && b.pixels != NULL && !a.indexed && !b.indexed) {
        CHECK_EQ_INT(at(&a, WIDE_DASH_X + 560, WIDE_DASH_Y + 80)[3], 0);
        CHECK_EQ_INT(at(&b, WIDE_DASH_X + 560, WIDE_DASH_Y + 80)[3], 255);
        CHECK_EQ_INT(at(&b, WIDE_DASH_X + 560, WIDE_DASH_Y + 80)[0], 100);
        int outside = 0;
        for (int y = 0; y < WIDE_DASH_H; y++)
            for (int x = 0; x < WIDE_DASH_W; x++) {
                const int fx = x - WIDE_DASH_X, fy = y - WIDE_DASH_Y;
                if (fx >= behind[0] && fx < behind[2] && fy >= behind[1] && fy < behind[3]) continue;
                outside += memcmp(at(&a, x, y), at(&b, x, y), 4) != 0;
            }
        CHECK_EQ_INT(outside, 0);
    }
    png_free(a.pixels), png_free(b.pixels);
    free(png), free(plain), free(kept);
}

static void test_apply_refused(void)
{
    uint8_t small[4 * 4 * 3] = { 0 }, *png = NULL, *out = NULL;
    size_t png_len = 0, out_len = 0;
    char mirror[40];
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(png_write_rgba(small, 4, 3, &png, &png_len), PNG_OK);
    CHECK_EQ_INT(wide_dash_apply(png, png_len, NULL, &out, &out_len, mirror, &err), 0);
    CHECK(strcmp(err.message, "the picture is 4 x 3: a wide dashboard picture is 1344 x 576") == 0);
    CHECK_EQ_INT(wide_dash_apply((const uint8_t *)"nonsense", 8, NULL, &out, &out_len, mirror, &err), 0);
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
    free(png), png = NULL;
    /* the same bank with its mirror where a car has it, and a picture with no green */
    size_t at_points = 0;
    for (size_t i = 0; ok && i + 24 < bank_len && at_points == 0; i++)
        if (bank[i] == 0x7c && bank[i + 4] == 10 && bank[i + 8] == 10 && bank[i + 12] == 20) at_points = i;
    if ((ok = ok && at_points != 0) != 0) {
        const int box[4] = { 541, 54, 640, 97 };
        for (int i = 0; i < 4; i++)
            for (int b = 0; b < 4; b++) bank[at_points + 8 + 4 * (size_t)i + (size_t)b] = (uint8_t)(box[i] >> 8 * b);
        png = red_picture(&len);
        ok = png != NULL && save(dir, "mirrorbank.FSH", bank, bank_len) && save(dir, "red.png", png, len);
    }
    free(png), free(rgba), free(bank);
    return ok ? 0 : 1;
}

/* the alpha of a picture at (x, y), on stdout */
static int alpha_of(const char *path, int x, int y)
{
    static uint8_t data[1 << 23];
    FILE *file = fopen(path, "rb");
    if (file == NULL) return 1;
    const size_t len = fread(data, 1, sizeof data, file);
    fclose(file);
    PngImage image = { 0 };
    if (png_read(data, len, &image) != PNG_OK || image.indexed) return 1;
    printf("%d\n", at(&image, x, y)[3]);
    png_free(image.pixels);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 5 && strcmp(argv[1], "alpha") == 0) return alpha_of(argv[2], atoi(argv[3]), atoi(argv[4]));
    if (argc == 3 && strcmp(argv[1], "write") == 0) return write_fixtures(argv[2]);
    test_template();
    test_apply_generated();
    test_apply_finished();
    test_apply_refused();
    test_mirror_box();
    test_apply_behind_mirror();
    return TEST_REPORT();
}
