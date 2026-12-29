/* The street lamp's night flare (street_lamp.h) on a made-up board: the lens, the halo's dither, what stays, idempotence, the other tracks. */
#include "game/race/street_lamp.h"
#include "tests/test.h"

#include <string.h>

enum { W = 64, H = 128, HOUSING = 96, POLE = 100, A = 59, B = 55, C = 60 };

static void board(uint8_t px[W * H])
{
    memset(px, 255, W * H);
    for (int y = 0; y < 7; y++) memset(px + y * W + 40, HOUSING, 24);   /* the head's housing */
    for (int y = 0; y < H; y++) memset(px + y * W + 2, POLE, 5);        /* the post */
    for (int x = 48; x <= 62; x++) px[7 * W + x] = A, px[8 * W + x] = B, px[9 * W + x] = x % 2 ? B : C;   /* the lens */
}

static const StreetLamp CY1 = { 10, 64, 128, { 48, 7, 62, 9 }, 55, 10, 5, 10, 255, 0, NULL, 0 };
static const StreetLamp BARREL = { 29, 50, 120, { 0, 0, 0, -1 }, 25, 24, 6, 20, 255, 1, NULL, 0 };
static const StreetLamp BULB = { 34, 144, 82, { 69, 69, 75, 80 }, 72, 75, 5, 14, 255, 1, NULL, 1 };
static const StreetLamp TRUSS[3] = { { 28, 64, 127, { 50, 16, 57, 19 }, 54, 21, 5, 10, 255, 0, NULL, 0 }, { 22, 194, 24, { 44, 22, 54, 23 }, 49, 21, 3, 6, 255, 1, NULL, 1 },
                                     { 22, 194, 24, { 140, 22, 150, 23 }, 145, 21, 3, 6, 255, 1, NULL, 1 } };

/* a fire: no lens, the glow round it on the board's transparent texels */
static void test_a_glow_with_no_lens(void)
{
    uint8_t px[50 * 120];
    memset(px, 255, sizeof px);
    for (int y = 40; y < 120; y++) memset(px + y * 50, 30, 50);   /* the barrel */
    const uint8_t e[STREET_LAMP_ENTRIES] = { 200, 201, 202 };
    const StreetLampPaint p = street_lamp_paint(&BARREL, px, 50, 120, e);
    CHECK_EQ_INT((int)p.lens, 0);
    CHECK(p.halo > 20);
    for (int y = 40; y < 120; y++) CHECK(px[y * 50] == 30);   /* the barrel is left alone */
}

static void test_a_halo_all_round(void)
{
    enum { BW = 144, BH = 82 };
    uint8_t px[BW * BH];
    memset(px, 255, sizeof px);
    for (int y = 69; y <= 80; y++) memset(px + y * BW + 69, 40, 7);   /* the bulb */
    const uint8_t entry[STREET_LAMP_ENTRIES] = { 200, 201, 202 };
    const StreetLampPaint p = street_lamp_paint(&BULB, px, BW, BH, entry);
    CHECK_EQ_INT((int)p.lens, 7 * 12);
    int above = 0, beside = 0;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++)
            if (px[y * BW + x] >= 201) above += y < 69, beside += y >= 69 && (x < 69 || x > 75);
    CHECK(above > 0 && beside > 0);   /* the halo is round the bulb, not only under it */
}

static void test_the_lens_and_the_halo(void)
{
    const StreetLamp l = CY1;
    uint8_t px[W * H], before[W * H];
    board(px);
    memcpy(before, px, sizeof px);
    const uint8_t entry[STREET_LAMP_ENTRIES] = { 200, 201, 202 };
    const StreetLampPaint p = street_lamp_paint(&l, px, W, H, entry);
    CHECK_EQ_INT((int)p.lens, 45);   /* the lens's 3 x 15 texels */
    CHECK(p.halo > 10);
    int lens = 0, core = 0, rim = 0;
    for (int i = 0; i < W * H; i++) {
        if (px[i] == before[i]) continue;
        const int x = i % W, y = i / W;
        if (px[i] == 200) {
            lens++;
            CHECK(y >= 7 && y <= 9 && x >= 48 && x <= 62);   /* only the lens's texels */
        } else {
            CHECK(before[i] == 255);   /* the halo only takes transparent texels */
            CHECK(px[i] == 201 || px[i] == 202);
            core += px[i] == 201, rim += px[i] == 202;
            CHECK(y > 9 || x < 40);    /* under the lens: the housing above stays */
        }
    }
    CHECK_EQ_INT(lens, 45);
    CHECK(core > 0 && rim > 0);
    CHECK_EQ_INT((int)(p.halo), core + rim);
    CHECK_EQ_INT(px[4 * W + 45], HOUSING);   /* the housing and the post are as they were */
    CHECK_EQ_INT(px[60 * W + 4], POLE);
    CHECK_EQ_INT(px[100 * W + 50], 255);     /* far from the lens: still transparent */
}

static void test_painting_again_and_the_wrong_board(void)
{
    const StreetLamp l = CY1;
    uint8_t px[W * H], once[W * H];
    board(px);
    const uint8_t entry[STREET_LAMP_ENTRIES] = { 200, 201, 202 };
    street_lamp_paint(&l, px, W, H, entry);
    memcpy(once, px, sizeof px);
    const StreetLampPaint again = street_lamp_paint(&l, px, W, H, entry);
    CHECK_EQ_INT((int)again.lens, 0);
    CHECK_EQ_INT((int)again.halo, 0);
    CHECK(memcmp(px, once, sizeof px) == 0);
    uint8_t small[32 * 32] = { 0 };
    const StreetLampPaint none = street_lamp_paint(&l, small, 32, 32, entry);
    CHECK_EQ_INT((int)(none.lens + none.halo), 0);
    CHECK_EQ_INT((int)street_lamp_paint(&l, NULL, W, H, entry).lens, 0);
}

static void test_the_lamp_posts_nodes(void)
{
    const StreetLamp l = CY1;
    TriDescriptor d[3] = { { 0 } };
    d[0].type = 6, d[0].resource_id = 40;   /* the lamp */
    d[1].type = 1, d[1].resource_id = 40;   /* a model of the same resource number: not a board */
    d[2].type = 4, d[2].resource_id = 12;   /* another board */
    TriScenery sc[6] = { { 0 } };
    sc[0].node = 10, sc[0].descriptor = 0;
    sc[1].node = 20, sc[1].descriptor = 1;
    sc[2].node = 30, sc[2].descriptor = 2;
    sc[3].node = 40, sc[3].descriptor = 0;
    sc[4].node = -1, sc[4].descriptor = 0;   /* no node */
    sc[5].node = 50, sc[5].descriptor = 9;   /* a descriptor that is not there */
    uint32_t nodes[8];
    CHECK_EQ_INT((int)street_lamp_nodes(&l, d, 3, sc, 6, nodes, 8), 2);
    CHECK_EQ_INT((int)nodes[0], 10);
    CHECK_EQ_INT((int)nodes[1], 40);
    CHECK_EQ_INT((int)street_lamp_nodes(&l, d, 3, sc, 6, nodes, 1), 1);   /* up to the room */
    CHECK_EQ_INT((int)street_lamp_nodes(NULL, d, 3, sc, 6, nodes, 8), 0);
}

/* TR7's truss lists its board twice (two bulbs): its 6 placements count once, and distinct boards' nodes all stay */
static void test_a_board_named_twice_counts_once(void)
{
    const StreetLamp *const lamps = TRUSS;
    CHECK_EQ_INT(lamps[1].scenery, lamps[2].scenery);
    TriDescriptor d[3] = { { 0 } };
    d[0].type = 4, d[0].resource_id = (uint8_t)(lamps[0].scenery * 4);   /* the street lamp's board */
    d[1].type = 6, d[1].resource_id = (uint8_t)(lamps[1].scenery * 4);   /* the truss */
    d[2].type = 4, d[2].resource_id = 12;                               /* another board */
    TriScenery sc[5] = { { 0 } };
    sc[0].node = 10, sc[0].descriptor = 0;
    sc[1].node = 20, sc[1].descriptor = 1;
    sc[2].node = 20, sc[2].descriptor = 1;   /* a second post on the same node stays */
    sc[3].node = 30, sc[3].descriptor = 2;
    sc[4].node = 40, sc[4].descriptor = 0;
    uint32_t nodes[16];
    CHECK_EQ_INT((int)street_lamps_nodes(lamps, 3, d, 3, sc, 5, nodes, 16), 4);   /* 10, 20, 20, 40 and the truss's once, not twice */
    CHECK_EQ_INT((int)street_lamps_nodes(lamps, 3, d, 3, sc, 5, nodes, 2), 2);
}

/* by day: the lamps marked for it stay, in their order; the day's paint is the lens and the glow's core, no outer rim */
static void test_the_lamps_lit_by_day(void)
{
    StreetLamp l[3] = { TRUSS[0], TRUSS[1], TRUSS[2] };
    CHECK_EQ_INT(street_lamps_by_day(l, 3), 2);
    CHECK_EQ_INT(l[0].lens_rect[0], 44); CHECK_EQ_INT(l[1].lens_rect[0], 140);
    CHECK_EQ_INT(street_lamps_by_day(l, 0), 0);
    /* the truss bulb (board 34, 144 x 82): bulb at x 69..75, y 69..80, the transparent texels round it */
    const StreetLamp bulb = BULB;
    static uint8_t day[144 * 82], night[144 * 82];
    memset(day, 255, sizeof day);
    for (int y = 69; y <= 80; y++) memset(day + y * 144 + 69, 40, 7);   /* the bulb's opaque texels */
    memcpy(night, day, sizeof day);
    const uint8_t e[STREET_LAMP_ENTRIES] = { 200, 201, 202 };
    const StreetLampPaint pd = street_lamp_paint_day(&bulb, day, 144, 82, e);
    const StreetLampPaint pn = street_lamp_paint(&bulb, night, 144, 82, e);
    CHECK(pd.lens > 0 && pd.lens == pn.lens);                      /* the same lens */
    CHECK(pd.halo > 0 && pd.halo < pn.halo);                       /* a glow, a smaller one */
    int rim_day = 0, rim_night = 0;
    for (int i = 0; i < 144 * 82; i++) rim_day += day[i] == 202, rim_night += night[i] == 202;
    CHECK_EQ_INT(rim_day, 0);                                      /* no outer rim by day */
    CHECK(rim_night > 0);
    const StreetLampPaint again = street_lamp_paint_day(&bulb, day, 144, 82, e);
    CHECK_EQ_INT((int)again.lens, 0);                              /* painting again changes nothing */
    CHECK_EQ_INT((int)again.halo, 0);
}

int main(void)
{
    test_a_board_named_twice_counts_once();
    test_the_lamp_posts_nodes();
    test_a_glow_with_no_lens();
    test_a_halo_all_round();
    test_the_lens_and_the_halo();
    test_painting_again_and_the_wrong_board();
    test_the_lamps_lit_by_day();
    return TEST_REPORT();
}
