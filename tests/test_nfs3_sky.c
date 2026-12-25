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
    uint8_t *sky = nfs3_sky(pieces, top, base);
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

int main(void)
{
    test_colours();
    test_picture();
    return TEST_REPORT();
}
