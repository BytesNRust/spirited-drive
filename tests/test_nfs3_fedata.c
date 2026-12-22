/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A car's names and showroom photos (formats/nfs3_fedata.h), on made-up bytes. */
#include "formats/nfs3_fedata.h"
#include "formats/qfs.h"
#include "nfs3_fedata_build.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static void test_names(void)
{
    static const char *const COLOURS[] = { "Scarlet", "Sea Blue", "Ni\xf1o: a, b " };
    uint8_t eng[1024];
    const size_t n = build_fedata(eng, "Lamborghini El Ni\xf1o", COLOURS, 3);
    static Nfs3Car car;
    memset(&car, 0, sizeof car);
    char name[49];
    CHECK(nfs3_fedata_read(eng, n, name, sizeof name, &car));
    CHECK(strcmp(name, "Lamborghini El Nino") == 0);   /* the game's letters are ASCII */
    CHECK(strcmp(car.colour_name[0], "Scarlet") == 0);
    CHECK(strcmp(car.colour_name[1], "Sea Blue") == 0);
    CHECK(strcmp(car.colour_name[2], "Nino- a- b") == 0);   /* mod.ini's paints= splits at ':' and ',' */
    CHECK(car.colour_name[3][0] == '\0');
    CHECK(!nfs3_fedata_read(eng, 40, name, sizeof name, &car));
    CHECK(name[0] == '\0' && car.colour_name[0][0] == '\0');
}

static void test_names_high_stakes(void)
{
    static const char *const COLOURS[] = { "Bright Red", "Silver" };
    uint8_t eng[2048];
    const size_t n = build_fedata_hs(eng, "BMW Z3", COLOURS, 2);
    static Nfs3Car car;
    memset(&car, 0, sizeof car);
    char name[49];
    CHECK(nfs3_fedata_read(eng, n, name, sizeof name, &car));
    CHECK(strcmp(name, "BMW Z3") == 0);
    CHECK(strcmp(car.colour_name[0], "Bright Red") == 0);
    CHECK(strcmp(car.colour_name[1], "Silver") == 0);
    CHECK(car.colour_name[2][0] == '\0');
    CHECK(!nfs3_fedata_read(eng, 1000, name, sizeof name, &car));   /* cut inside the table */
    CHECK(name[0] == '\0' && car.colour_name[0][0] == '\0');
    build_le(eng + 960 + 4 * 2, 0xFFFFFFF0u, 4);                    /* a string outside the file */
    CHECK(nfs3_fedata_read(eng, n, name, sizeof name, &car));
    CHECK(name[0] == '\0');
}

static void test_slide(void)
{
    static uint8_t shpi[SLIDE_MAX], packed[SLIDE_MAX * 2];
    const size_t n = build_slide(shpi);
    size_t packed_len = 0;
    CHECK(qfs_compress(shpi, n, packed, sizeof packed, &packed_len) == QFS_OK);
    const struct { const uint8_t *data; size_t len; } files[] = { { shpi, n }, { packed, packed_len } };
    for (int i = 0; i < 2; i++) {
        int w = 0, h = 0;
        uint8_t *rgb = nfs3_slide_rgb(files[i].data, files[i].len, &w, &h);
        CHECK(rgb != NULL);
        if (rgb == NULL) continue;
        CHECK(w == SLIDE_W && h == SLIDE_H - 2 * SLIDE_BAR);   /* the black bars are cut */
        CHECK(rgb[0] == 255 && rgb[1] == 0 && rgb[2] == 0);
        CHECK(rgb[3 * (w - 1) + 2] == 255 && rgb[3 * (w - 1)] == 0);
        free(rgb);
    }
    int w = 0, h = 0;
    CHECK(nfs3_slide_rgb((const uint8_t *)"junk", 4, &w, &h) == NULL);
    CHECK(nfs3_slide_rgb(shpi, 64, &w, &h) == NULL);
}

static void test_cover(void)
{
    /* 4 x 2, left half white, right half black, into 1 x 1 and 2 x 2 (its sides cut) */
    uint8_t src[4 * 2 * 3], one[3], two[2 * 2 * 3];
    for (int y = 0; y < 2; y++)
        for (int x = 0; x < 4; x++) memset(src + 3 * (4 * y + x), x < 2 ? 255 : 0, 3);
    nfs3_picture_cover(src, 4, 2, one, 1, 1);
    CHECK(one[0] >= 126 && one[0] <= 129);
    nfs3_picture_cover(src, 4, 2, two, 2, 2);
    CHECK(two[0] == 255 && two[3] == 0);
}

int main(void)
{
    test_names();
    test_names_high_stakes();
    test_slide();
    test_cover();
    return TEST_REPORT();
}
