/* The Warrior's page (frontend/warrior_page.h): the car cut out of the CD's loading pictures, and its description. No game data. */
#include "formats/mod_ini.h"
#include "game/frontend/warrior_page.h"
#include "game/sys/port_extras.h"
#include "test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { W = 640, H = 480 };

static void test_the_car_is_cut_out(void)
{
    static uint8_t pixels[W * H], rgb[768];
    for (int i = 0; i < 256; i++) rgb[3 * i] = (uint8_t)i, rgb[3 * i + 1] = (uint8_t)(255 - i), rgb[3 * i + 2] = 7;
    /* 1 inside the car's box, 2 outside it: the heading above, the LOADING line under, the frame round */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            pixels[y * W + x] = x >= WARRIOR_CROP_X && x < WARRIOR_CROP_X + WARRIOR_CROP_W && y >= WARRIOR_CROP_Y && y < WARRIOR_CROP_Y + WARRIOR_CROP_H ? 1 : 2;
    int w = 0, h = 0;
    uint8_t *out = warrior_page_crop(pixels, W, H, rgb, &w, &h);
    CHECK(out != NULL);
    if (out == NULL) return;
    CHECK_EQ_INT(w, WARRIOR_CROP_W);
    CHECK_EQ_INT(h, WARRIOR_CROP_H);
    int other = 0;
    for (int i = 0; i < w * h; i++) other += memcmp(out + 3 * i, rgb + 3, 3) != 0;
    CHECK_EQ_INT(other, 0);
    free(out);
    CHECK(WARRIOR_CROP_Y > 110 && WARRIOR_CROP_Y + WARRIOR_CROP_H <= 444);   /* clear of the heading and of "LOADING" */
    CHECK(WARRIOR_CROP_X >= 30 && WARRIOR_CROP_X + WARRIOR_CROP_W <= 610);   /* inside the frame */
}

static void test_a_smaller_picture_is_not_read(void)
{
    static uint8_t pixels[320 * 200], rgb[768];
    int w = 0, h = 0;
    CHECK(warrior_page_crop(pixels, 320, 200, rgb, &w, &h) == NULL);
}

static void test_three_different_pictures(void)
{
    CHECK_EQ_INT(WARRIOR_PHOTOS, 3);
    /* the CD's numbering: the English TRAFFCS1 is the three-quarter and S0 the drawing, the German ones the other way round; S2 the side */
    static const int WANT[2][WARRIOR_PHOTOS] = { { 1, 2, 0 }, { 0, 2, 1 } };
    for (int german = 0; german < 2; german++)
        for (int a = 0; a < WARRIOR_PHOTOS; a++) CHECK_EQ_INT(warrior_page_slide(a, german), WANT[german][a]);
}

/* the page's faces drop every non-ASCII character, and a description holds MOD_INI_DESCRIPTION_MAX bytes */
static void test_the_descriptions(void)
{
    for (int german = 0; german < 2; german++) {
        const char *text = warrior_page_description(german);
        CHECK(strlen(text) > 100 && strlen(text) <= MOD_INI_DESCRIPTION_MAX);
        for (const char *c = text; *c != '\0'; c++) CHECK((unsigned char)*c >= 0x20 && (unsigned char)*c < 0x7f);
    }
    CHECK(strstr(warrior_page_description(0), "secret car") != NULL);
    CHECK(strstr(warrior_page_description(1), "geheime Auto") != NULL);
}

/* the page's Color row: without colours in the table the car's one look, fixed; with them they are offered and the pick is the player's setting */
static void colours(void)
{
    static const CarPaint TWO[2] = { { "Toxic Green", { 9, 200, 9 } }, { "Night", { 8, 8, 20 } } };
    CarPieceCard c;
    GalleryState s;
    memset(&c, 0, sizeof c), memset(&s, 0, sizeof s);
    c.skins = 1;
    warrior_page_colours(&c, &s, TWO, 0, PAINT_CATALOGUE);
    CHECK_EQ_INT(c.info.paint_count, 1);
    CHECK(strcmp(c.info.paints[0].name, "Phantom Purple") == 0 && s.fixed == 1 && s.paint == 1);
    memset(&c, 0, sizeof c), memset(&s, 0, sizeof s);
    c.skins = 1;
    warrior_page_colours(&c, &s, TWO, 2, PAINT_CATALOGUE + 1);
    CHECK_EQ_INT(c.info.paint_count, 2);
    CHECK(strcmp(c.info.paints[1].name, "Night") == 0 && c.info.paints[1].rgb[2] == 20);
    CHECK(s.fixed == 0 && s.paint == 2 && c.skin_masked[0] == 1);
    warrior_page_colours(&c, &s, TWO, 2, PAINT_OWN);
    CHECK_EQ_INT(s.paint, 0);
    warrior_page_colours(&c, &s, TWO, 2, PAINT_CATALOGUE + 5);   /* a choice the table no longer has */
    CHECK_EQ_INT(s.paint, 0);
    CHECK_EQ_INT(warrior_page_choice(0), PAINT_OWN);
    CHECK_EQ_INT(warrior_page_choice(2), PAINT_CATALOGUE + 1);
}

int main(void)
{
    colours();
    test_the_car_is_cut_out();
    test_a_smaller_picture_is_not_read();
    test_three_different_pictures();
    test_the_descriptions();
    return TEST_REPORT();
}
