/* formats/nfs3_sky.h: a Need for Speed III track's sky colours and far land as one horizon picture (made-up data). */
#include "formats/nfs3_sky.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static const char HRZ[] =
    "/*Fog Color*/\r\n1,2,3,\t5,\t70,\r\n"
    "/* r,g,b value at top of Gourad shaded SKY area */\r\n120,182,239,\r\n\r\n"
    "/* r,g,b values for base of Gourad shaded SKY area */\r\n"
    "200,100,50,\t\t\t/* 255, 176, 61, at position of sun */\r\n"
    "100,200,150,\t\t\t/* 168, 43, 23, at position opposite to sun */\r\n";

static const uint8_t *at(const uint8_t *sky, int x, int y) { return sky + 4 * ((size_t)y * NFS3_SKY_WIDTH + x); }

static void test_colours(void)
{
    uint8_t top[3], base[3];
    CHECK(nfs3_hrz_sky(HRZ, sizeof HRZ - 1, top, base));
    CHECK(top[0] == 120 && top[1] == 182 && top[2] == 239);
    CHECK(base[0] == 150 && base[1] == 150 && base[2] == 100);
    CHECK(!nfs3_hrz_sky("junk", 4, top, base));
    CHECK(!nfs3_hrz_sky(HRZ, 80, top, base));   /* cut before the sky's colours */
}

/* piece k: transparent above, the lower half of colour (k, 9, 9) */
static void test_picture(void)
{
    static uint8_t art[NFS3_SKY_PIECES][4 * NFS3_SKY_SIDE * NFS3_SKY_SIDE];
    const uint8_t *pieces[NFS3_SKY_PIECES];
    for (int k = 0; k < NFS3_SKY_PIECES; ++k) {
        for (int i = NFS3_SKY_SIDE * NFS3_SKY_SIDE / 2; i < NFS3_SKY_SIDE * NFS3_SKY_SIDE; ++i)
            memcpy(art[k] + 4 * i, (const uint8_t[4]){ (uint8_t)k, 9, 9, 255 }, 4);
        pieces[k] = art[k];
    }
    static const uint8_t top[3] = { 10, 20, 200 }, base[3] = { 250, 240, 100 };
    uint8_t *sky = nfs3_sky(pieces, NFS3_SKY_SIDE, top, base, NULL, NFS3_SKY_LAND_TOP, NFS3_SKY_LAND_END);
    CHECK(sky != NULL);
    if (sky == NULL) return;
    CHECK(at(sky, 0, 0)[0] == 10 && at(sky, 0, 0)[2] == 200 && at(sky, 0, 0)[3] == 255);
    CHECK(at(sky, 500, NFS3_SKY_LAND_TOP)[0] > 150);   /* above the land, near the eye's colour, where a piece is transparent */
    for (int k = 0; k < NFS3_SKY_PIECES; ++k) {
        CHECK_EQ_INT(at(sky, 128 * k + 64, NFS3_SKY_LAND_END - 1)[0], k);
        CHECK_EQ_INT(at(sky, 128 * k + 64, NFS3_SKY_HEIGHT - 1)[0], k);   /* below, the land's last row goes on */
    }
    free(sky);
}

/* High Stakes' far land stands taller: each of its pictures' rows is one of the sky's, so its mountains keep their height */
static void test_tall_land(void)
{
    static uint8_t art[4 * NFS3_SKY_SIDE * NFS3_SKY_SIDE];
    const uint8_t *pieces[NFS3_SKY_PIECES];
    for (int k = 0; k < NFS3_SKY_PIECES; ++k) pieces[k] = art;
    for (int i = 0; i < NFS3_SKY_SIDE * NFS3_SKY_SIDE; ++i) memcpy(art + 4 * i, (const uint8_t[4]){ (uint8_t)(i / NFS3_SKY_SIDE), 9, 9, 255 }, 4);   /* its row */
    static const uint8_t top[3] = { 200, 20, 200 }, base[3] = { 200, 240, 100 };
    uint8_t *sky = nfs3_sky(pieces, NFS3_SKY_SIDE, top, base, NULL, HS_SKY_LAND_TOP, HS_SKY_LAND_END);
    CHECK(sky != NULL);
    if (sky == NULL) return;
    CHECK_EQ_INT(HS_SKY_LAND_END - HS_SKY_LAND_TOP, NFS3_SKY_SIDE);
    const int land = HS_SKY_LAND_TOP;
    CHECK(at(sky, 0, land - 1)[0] == 200);
    CHECK_EQ_INT(at(sky, 0, land)[0], 0);
    CHECK_EQ_INT(at(sky, 0, land + 40)[0], 40);
    CHECK_EQ_INT(at(sky, 0, NFS3_SKY_HEIGHT - 1)[0], NFS3_SKY_SIDE - 1);
    free(sky);
}

/* the disc's cloud noise, over the sky only: nothing where it is dark, towards white where it is bright, gone by the eye's level */
static void test_clouds(void)
{
    static uint8_t art[4 * NFS3_SKY_SIDE * NFS3_SKY_SIDE], dark[4 * NFS3_SKY_SIDE * NFS3_SKY_SIDE], bright[4 * NFS3_SKY_SIDE * NFS3_SKY_SIDE];
    const uint8_t *pieces[NFS3_SKY_PIECES];
    for (int k = 0; k < NFS3_SKY_PIECES; ++k) pieces[k] = art;   /* see-through: no land */
    memset(bright, 255, sizeof bright);
    static const uint8_t top[3] = { 10, 20, 200 }, base[3] = { 100, 120, 140 };
    uint8_t *clear = nfs3_sky(pieces, NFS3_SKY_SIDE, top, base, NULL, NFS3_SKY_LAND_TOP, NFS3_SKY_LAND_END), *none = nfs3_sky(pieces, NFS3_SKY_SIDE, top, base, dark, NFS3_SKY_LAND_TOP, NFS3_SKY_LAND_END), *full = nfs3_sky(pieces, NFS3_SKY_SIDE, top, base, bright, NFS3_SKY_LAND_TOP, NFS3_SKY_LAND_END);
    CHECK(clear != NULL && none != NULL && full != NULL);
    if (clear != NULL && none != NULL && full != NULL) {
        CHECK(memcmp(clear, none, (size_t)4 * NFS3_SKY_WIDTH * NFS3_SKY_HEIGHT) == 0);
        CHECK(at(full, 300, 20)[0] > 200 && at(full, 300, 20)[2] > 200);
        CHECK_EQ_INT(at(full, 300, NFS3_SKY_EYE)[0], at(clear, 300, NFS3_SKY_EYE)[0]);
    }
    free(clear), free(none), free(full);
}

/* what the race shows past High Stakes' land: above, the game fills the sky with the first pixel, so the top rows end in the top's colour; below, the land's last
 * row does not stretch down in stripes but runs into its mean colour */
static void test_hs_edges(void)
{
    static uint8_t sky[4 * NFS3_SKY_WIDTH * NFS3_SKY_HEIGHT];
    for (size_t i = 0; i < sizeof sky / 4; ++i) memcpy(sky + 4 * i, (const uint8_t[4]){ i % 2 ? 200 : 100, 60, i % 2 ? 0 : 40, 255 }, 4);   /* columns of two colours */
    static const uint8_t top[3] = { 10, 20, 30 };
    nfs3_sky_edges(sky, top, HS_SKY_LAND_END);
    CHECK(at(sky, 0, 0)[0] == 10 && at(sky, 0, 0)[2] == 30);
    CHECK(at(sky, 1, 0)[0] == 10 && at(sky, 1, 16)[0] > 90 && at(sky, 1, 16)[0] < 120);   /* half way down the fade */
    CHECK_EQ_INT(at(sky, 0, 64)[0], 100);
    CHECK_EQ_INT(at(sky, 1, HS_SKY_LAND_END - 1)[0], 200);
    CHECK_EQ_INT(at(sky, 0, NFS3_SKY_HEIGHT - 1)[0], 150);
    CHECK_EQ_INT(at(sky, 1, NFS3_SKY_HEIGHT - 1)[0], 150);
    CHECK_EQ_INT(at(sky, 1, NFS3_SKY_HEIGHT - 1)[2], 20);
}

/* High Stakes' TR.INI says the colours by name: the top's, and the horizon's on the sun's side and across from it */
static void test_hs_colours(void)
{
    static const char INI[] = "[strip]\r\nhrzSunColor=[200,100,10]\r\nhrzOppositeSunColor=[100,140,30]\r\nhrzEarthTopColor=[1,2,3]\r\nhrzSkyTopColor=[80,120,150]\r\n";
    uint8_t top[3], base[3];
    int clouds = 0;
    CHECK(hs_ini_sky(INI, sizeof INI - 1, top, base, &clouds));
    CHECK_EQ_INT(clouds, 1);
    CHECK(top[0] == 80 && top[1] == 120 && top[2] == 150);
    CHECK(base[0] == 150 && base[1] == 120 && base[2] == 20);
    CHECK(!hs_ini_sky(INI, sizeof INI - 12, top, base, &clouds));   /* cut inside the last colour */
    CHECK(!hs_ini_sky("[strip]\nhrzSunColor=[1,2,3]\n", 27, top, base, &clouds));
    static const char CLEAR[] = "hrzSunColor=[1,2,3]\nhrzOppositeSunColor=[1,2,3]\nhrzSkyTopColor=[1,2,3]\n[clouds]\ncloudType=0\n";
    CHECK(hs_ini_sky(CLEAR, sizeof CLEAR - 1, top, base, &clouds));
    CHECK_EQ_INT(clouds, 0);   /* a clear sky */
}

/* the .HRZ's horizon says where the far land stands (its pixmap's top and bottom on a circle of its radius), whether there is one and whether the sky has clouds */
static void test_land(void)
{
#define SAY(radius, base, top, bottom, pixmap, cloud) \
    "/*Cloud Type 0, 1 additive, 2 blend*/\r\n" cloud ",\r\n/* The radius of the horizon */\r\n" radius ",\r\n/* Has a pixmap */\r\n" pixmap ",\r\n" \
    "/* How high in the air the base of the Gourad shaded area is (world offset). */\r\n" base ",\r\n/* Top of horizon pixmap (offset from base) */\r\n" top ",\r\n" \
    "/* Bottom of horizon pixmap (offset from base) */\r\n" bottom ",\r\n"
    static const char MOUNTAINS[] = SAY("1500", "-1200", "1350", "1150", "1", "1");
    static const char TALL[] = SAY("1700", "-1200", "1850", "1025", "1", "0");
    static const char BARE[] = SAY("1500", "-2000", "700", "775", "0", "1");
    int land_top = 0, land_end = 0, clouds = 0;
    nfs3_hrz_land(MOUNTAINS, sizeof MOUNTAINS - 1, &land_top, &land_end, &clouds);
    CHECK_EQ_INT(land_top, NFS3_SKY_LAND_TOP);
    CHECK_EQ_INT(land_end, NFS3_SKY_LAND_END);
    CHECK_EQ_INT(clouds, 1);
    nfs3_hrz_land(TALL, sizeof TALL - 1, &land_top, &land_end, &clouds);
    CHECK_EQ_INT(land_top, 27);
    CHECK_EQ_INT(land_end, 181);
    CHECK_EQ_INT(clouds, 0);
    nfs3_hrz_land(BARE, sizeof BARE - 1, &land_top, &land_end, &clouds);
    CHECK_EQ_INT(land_top, NFS3_SKY_HEIGHT);
    CHECK_EQ_INT(land_end, NFS3_SKY_HEIGHT);
    nfs3_hrz_land("junk", 4, &land_top, &land_end, &clouds);   /* nothing said: the usual rows, with clouds */
    CHECK_EQ_INT(land_top, NFS3_SKY_LAND_TOP);
    CHECK_EQ_INT(land_end, NFS3_SKY_LAND_END);
    CHECK_EQ_INT(clouds, 1);
#undef SAY
}

/* most of the disc's tracks have far land of 128 x 128; one without a pixmap has only the sky's colours */
static void test_big_and_bare(void)
{
    enum { SIDE = 128 };
    static uint8_t art[4 * SIDE * SIDE];
    const uint8_t *pieces[NFS3_SKY_PIECES];
    for (int k = 0; k < NFS3_SKY_PIECES; ++k) pieces[k] = art;
    for (int i = 0; i < SIDE * SIDE; ++i) memcpy(art + 4 * i, (const uint8_t[4]){ (uint8_t)(i % SIDE), (uint8_t)(i / SIDE), 9, 255 }, 4);   /* its column and row */
    static const uint8_t top[3] = { 10, 20, 200 }, base[3] = { 250, 240, 100 };
    uint8_t *sky = nfs3_sky(pieces, SIDE, top, base, NULL, 28, 28 + SIDE);
    CHECK(sky != NULL);
    if (sky != NULL) {
        CHECK_EQ_INT(at(sky, 100, 28)[0], 100);
        CHECK_EQ_INT(at(sky, 228, 28)[0], 100);   /* a texel a column */
        CHECK_EQ_INT(at(sky, 0, 28 + 90)[1], 90);
        CHECK_EQ_INT(at(sky, 0, NFS3_SKY_HEIGHT - 1)[1], SIDE - 1);
    }
    free(sky);
    sky = nfs3_sky(NULL, 0, top, base, NULL, NFS3_SKY_HEIGHT, NFS3_SKY_HEIGHT);
    CHECK(sky != NULL);
    if (sky != NULL) {
        CHECK(at(sky, 5, 0)[2] == 200 && at(sky, 5, NFS3_SKY_EYE)[0] == 250);
        CHECK_EQ_INT(at(sky, 5, NFS3_SKY_HEIGHT - 1)[0], 250);
    }
    free(sky);
}

/* NFS II's .HRZ: the flat colours of the sky and of the ground under it, and the panorama from its pixmap base, a percentage of the horizon's height, to the top */
static void test_nfs2_hrz(void)
{
#define SAY(base, height, percent) \
    "/* The radius of the horizon */\r\n1500,\r\n/* How high in the air the base of the flat shaded area is (world offset). */\r\n" base ",\r\n" \
    "/* Height of the horizon (offset from base) */\r\n" height ",\r\n/* Location of pixmap base in horizon (as an integer percentage of the height [0, 100]) */\r\n" percent ",\r\n" \
    "/* r,g,b value for flat shaded sky area */\r\n21,18,45,\r\n/* r,g,b value for flat shaded horizon base area */\r\n151,154,190,\r\n"
    static const char NIGHT[] = SAY("-700", "1043", "60");
    uint8_t sky[3] = { 0 }, ground[3] = { 0 };
    int land_top = 0, land_end = 0;
    CHECK(nfs2_hrz_sky(NIGHT, sizeof NIGHT - 1, sky, ground, &land_top, &land_end));
    CHECK(sky[0] == 21 && sky[2] == 45 && ground[0] == 151 && ground[2] == 190);
    CHECK_EQ_INT(land_top, 73);
    CHECK_EQ_INT(land_end, 164);
    CHECK(!nfs2_hrz_sky("junk", 4, sky, ground, &land_top, &land_end));
#undef SAY
}

/* its panorama's pictures differ in size from track to track: they fill the rows the .HRZ gives, the flat colours around them */
static void test_nfs2_sky(void)
{
    enum { W = 85, H = 150 };
    static uint8_t art[4 * W * H];
    const uint8_t *pieces[NFS3_SKY_PIECES];
    for (int k = 0; k < NFS3_SKY_PIECES; ++k) pieces[k] = art;
    for (int i = 0; i < W * H; ++i) memcpy(art + 4 * i, (const uint8_t[4]){ (uint8_t)(i % W), (uint8_t)(i / W), 9, 255 }, 4);
    static const uint8_t above[3] = { 10, 20, 200 }, below[3] = { 40, 90, 30 };
    uint8_t *sky = nfs2_sky(pieces, W, H, above, below, 73, 164);
    CHECK(sky != NULL);
    if (sky != NULL) {
        CHECK(at(sky, 5, 40)[2] == 200 && at(sky, 5, 72)[2] == 200);
        CHECK_EQ_INT(at(sky, 0, 73)[1], 0);
        CHECK_EQ_INT(at(sky, 127, 163)[0], W - 1);
        CHECK_EQ_INT(at(sky, 128, 163)[1], 90 * H / 91);
        CHECK(at(sky, 5, 164)[1] == 90 && at(sky, 1023, NFS3_SKY_HEIGHT - 1)[1] == 90);
    }
    free(sky);
    sky = nfs2_sky(NULL, 0, 0, above, below, 42, 208);   /* a track without pictures: only its colours */
    CHECK(sky != NULL);
    if (sky != NULL) CHECK(at(sky, 5, 100)[2] == 200 && at(sky, 5, 208)[1] == 90);
    free(sky);
}

int main(void)
{
    test_nfs2_hrz();
    test_nfs2_sky();
    test_land();
    test_big_and_bare();
    test_clouds();
    test_tall_land();
    test_hs_edges();
    test_hs_colours();
    test_colours();
    test_picture();
    return TEST_REPORT();
}
