/* viewer/gen_sky.h: the generated sky's colours, clouds and sun. */
#include "viewer/gen_sky.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { N = GEN_SKY_CLOUD_SIDE * GEN_SKY_CLOUD_SIDE };

static int apart(const uint8_t *a, const uint8_t *b)
{
    int n = 0;
    for (int i = 0; i < N; i++) n += abs(a[i] - b[i]) > 64;
    return n;
}

static void test_dusk_is_purple_over_orange(void)
{
    uint8_t low[3], top[3];
    gen_sky_colour(GEN_SKY_DUSK, 0.0f, low), gen_sky_colour(GEN_SKY_DUSK, 1.0f, top);
    CHECK(low[0] > 220 && low[1] > 90 && low[1] < 150 && low[2] < 70);
    CHECK(top[2] > top[0] && top[0] > top[1]);
}

static void test_every_hour_has_its_own_clouds(void)
{
    static uint8_t cover[GEN_SKY_HOURS][N];
    for (int h = 0; h < GEN_SKY_HOURS; h++) {
        gen_sky_clouds((GenSkyHour)h, cover[h]);
        long cloud = 0;
        for (int i = 0; i < N; i++) cloud += cover[h][i] > 128;
        CHECK(cloud > N / 100 && cloud < N / 2);   /* light clouds: some, never a covered sky */
    }
    for (int a = 0; a < GEN_SKY_HOURS; a++)
        for (int b = a + 1; b < GEN_SKY_HOURS; b++) CHECK(apart(cover[a], cover[b]) > N / 20);
}

static void test_clouds_tile(void)
{
    static uint8_t cover[N];
    gen_sky_clouds(GEN_SKY_DAY, cover);
    int worst = 0;
    for (int i = 0; i < GEN_SKY_CLOUD_SIDE; i++) {
        const int across = abs(cover[i * GEN_SKY_CLOUD_SIDE] - cover[i * GEN_SKY_CLOUD_SIDE + GEN_SKY_CLOUD_SIDE - 1]);
        const int down = abs(cover[i] - cover[N - GEN_SKY_CLOUD_SIDE + i]);
        worst = across > worst ? across : worst, worst = down > worst ? down : worst;
    }
    CHECK(worst < 48);   /* no seam where the picture repeats */
}

static void test_the_sun_has_a_soft_edge(void)
{
    CHECK(gen_sky_disc(0, 0, 12) == 255);
    CHECK(gen_sky_disc(13, 0, 12) == 0);
    CHECK(gen_sky_disc(12, 0, 12) > 0 && gen_sky_disc(12, 0, 12) < 255);
    int partial = 0;
    for (int y = -13; y <= 13; y++)
        for (int x = -13; x <= 13; x++) partial += gen_sky_disc(x, y, 12) > 0 && gen_sky_disc(x, y, 12) < 255;
    CHECK(partial > 30);   /* all round, not at four points */
}

int main(void)
{
    test_dusk_is_purple_over_orange();
    test_every_hour_has_its_own_clouds();
    test_clouds_tile();
    test_the_sun_has_a_soft_edge();
    return TEST_REPORT();
}
