/* The Multiplayer screen's tiles as pixels, and the CD's shapes moved to the screen's palette. */
#include "game/frontend/net_tile_art.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { GROUND = 1, DIMMED = 2, PICTURE = 3, YELLOW = 4, BLACK = 5, BAND = 6, OWN = 7 };

static uint8_t palette[768], own[768], ground[NET_ART_W * NET_ART_H], out[NET_ART_W * NET_ART_H], pic[284 * 117];

static void colour(uint8_t *pal, int i, int r, int g, int b) { pal[3 * i] = (uint8_t)r, pal[3 * i + 1] = (uint8_t)g, pal[3 * i + 2] = (uint8_t)b; }
static int at(int x, int y) { return out[y * NET_ART_W + x]; }

static void setup(void)
{
    for (int i = 0; i < 256; i++) colour(palette, i, 255, 0, 255);
    colour(palette, GROUND, 100, 100, 100), colour(palette, DIMMED, 45, 45, 45), colour(palette, PICTURE, 0, 200, 0);
    colour(palette, YELLOW, 252, 204, 0), colour(palette, BLACK, 0, 0, 0), colour(palette, BAND, 18, 14, 10);
    colour(own, OWN, 0, 200, 0);
    memset(ground, GROUND, sizeof ground);
    memset(pic, OWN, sizeof pic);
}

static void test_all_three(void)
{
    const NetTilePicture p[NET_TILES] = { { pic, 284, 117, own }, { pic, 284, 117, own }, { pic, 284, 117, own } };
    net_tile_art(ground, palette, p, NET_TILE_JOIN, NET_TILE_COUNT, out);
    CHECK_EQ_INT(at(0, 0), GROUND);
    CHECK_EQ_INT(at(28, 112), BLACK);          /* Host's frame, not lit */
    CHECK_EQ_INT(at(323, 112), YELLOW);        /* Join's, lit */
    CHECK_EQ_INT(at(324, 113), YELLOW);        /* two pixels wide */
    CHECK_EQ_INT(at(30, 114), PICTURE);
    CHECK_EQ_INT(at(30 + 283, 114 + 89), PICTURE);
    CHECK_EQ_INT(at(30, 114 + 90), BAND);
    CHECK_EQ_INT(at(30, 239), BAND);
    CHECK_EQ_INT(at(28 + 288 + 3, 130), DIMMED);   /* the shadow, down and right */
    CHECK_EQ_INT(at(40, 112 + 130 + 3), DIMMED);
    CHECK_EQ_INT(at(28 + 288 + 5, 130), DIMMED);   /* the shadow is 6 wide: the last of the 7 free pixels to Join's frame is the page */
    CHECK_EQ_INT(at(28 + 288 + 6, 130), GROUND);
    CHECK_EQ_INT(at(176, 254), BLACK);         /* Watch */
    CHECK_EQ_INT(at(178, 256), PICTURE);
}

static void test_one_chosen_goes_to_the_first_slot(void)
{
    const NetTilePicture p[NET_TILES] = { { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL }, { pic, 284, 117, own } };
    net_tile_art(ground, palette, p, NET_TILE_WATCH, NET_TILE_WATCH, out);
    CHECK_EQ_INT(at(28, 112), YELLOW);
    CHECK_EQ_INT(at(30, 114), PICTURE);        /* Watch's picture, where Host was */
    CHECK_EQ_INT(at(323, 112), GROUND);
    CHECK_EQ_INT(at(178, 300), GROUND);
}

static void test_remap(void)
{
    uint8_t shape[16 + 4] = { 0x7b, 0, 0, 0, 2, 0, 2, 0 };
    shape[16] = OWN, shape[17] = 255, shape[18] = OWN, shape[19] = 255;
    net_art_remap(shape, own, palette);
    CHECK_EQ_INT(shape[16], PICTURE);
    CHECK_EQ_INT(shape[17], 255);
    CHECK_EQ_INT(shape[18], PICTURE);
    uint8_t other[16 + 4] = { 0x22, 0, 0, 0, 2, 0, 2, 0 };
    other[16] = OWN;
    net_art_remap(other, own, palette);
    CHECK_EQ_INT(other[16], OWN);
}

int main(void)
{
    setup();
    test_all_three();
    test_one_chosen_goes_to_the_first_slot();
    test_remap();
    return TEST_REPORT();
}
