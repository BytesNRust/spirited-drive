/* port (body shine): the per-car state the drawing sets around a car's body (body_shine.h): the envmap made for the palette in use, the world's
 * up in the camera's space, and nothing at all while the flag is off. */
#include "viewer/body_shine.h"
#include "game/sys/palette.h"
#include "raster/shine_pass.h"
#include "game/sys/port_extras.h"
#include "test.h"

#include <math.h>
#include <string.h>

static uint8_t palette_a[768], palette_b[768];
static const int32_t IDENTITY[9] = { 0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x10000 };

static void test_off_sets_nothing(void)
{
    body_shine_enable(0);
    CHECK(!body_shine_enabled());
    body_shine_begin(palette_a, IDENTITY);
    CHECK(body_shine_env() == NULL);
    body_shine_end();
}

/* a palette met again keeps its envmap; another palette in the frame gets its own, the first still valid */
static void test_on_makes_the_envmap_for_the_palette_and_keeps_it(void)
{
    memset(palette_a, 0, sizeof palette_a), memset(palette_b, 0, sizeof palette_b);
    palette_a[3 * 10] = 170, palette_a[3 * 10 + 1] = 20, palette_a[3 * 10 + 2] = 20;
    palette_a[3 * 11] = 225, palette_a[3 * 11 + 1] = 70, palette_a[3 * 11 + 2] = 60;
    palette_b[3 * 10] = 20, palette_b[3 * 10 + 1] = 20, palette_b[3 * 10 + 2] = 170;
    body_shine_enable(4);
    CHECK(body_shine_enabled());
    body_shine_begin(palette_a, IDENTITY);
    const EnvShine *first = body_shine_env();
    CHECK(first != NULL);
    CHECK_EQ_INT(first->paint[CAR_SHINE_NEUTRAL][10], 10);
    CHECK_EQ_INT(first->paint[CAR_SHINE_LEVELS - 1][10], 11);   /* the lighter red of palette_a */
    body_shine_end();
    CHECK(body_shine_env() == NULL);
    body_shine_begin(palette_a, IDENTITY);
    CHECK(body_shine_env() == first);                           /* the same palette: the same tables, not made again */
    body_shine_begin(palette_b, IDENTITY);
    const EnvShine *second = body_shine_env();
    CHECK(second != first);
    CHECK_EQ_INT(first->paint[CAR_SHINE_LEVELS - 1][10], 11);
    body_shine_end();
}

/* the camera matrix takes the world's up to the camera's space (as the weather's sky does): the shine's horizon is the world's */
static void test_the_worlds_up_in_the_cameras_space(void)
{
    body_shine_enable(4);
    body_shine_begin(palette_a, IDENTITY);
    CHECK(fabsf(body_shine_up()[0]) < 0.001f && fabsf(body_shine_up()[1] - 1.0f) < 0.001f && fabsf(body_shine_up()[2]) < 0.001f);
    int32_t pitched[9];   /* a camera tipped 30 degrees: the world's up leans in its space */
    memcpy(pitched, IDENTITY, sizeof pitched);
    pitched[4] = 0xDDB4, pitched[5] = 0x8000, pitched[7] = -0x8000, pitched[8] = 0xDDB4;
    body_shine_begin(palette_a, pitched);
    const float *up = body_shine_up();
    CHECK(fabsf(up[0]) < 0.001f);
    CHECK(fabsf(up[1]) < 0.95f && fabsf(up[2]) > 0.3f);
    CHECK(fabsf(up[0] * up[0] + up[1] * up[1] + up[2] * up[2] - 1.0f) < 0.01f);
    body_shine_end();
}

/* any level is the envmap: a file's 1..3 are read as 4 (port_settings.c), and so is an env var's */
static void test_any_level_is_the_envmap(void)
{
    body_shine_enable(1);
    body_shine_begin(palette_a, IDENTITY);
    CHECK(body_shine_env() != NULL && body_shine_env()->image != NULL);
    CHECK(body_shine_env()->paint != NULL && body_shine_env()->glass != NULL);
    body_shine_end();
    CHECK(body_shine_env() == NULL);
    body_shine_enable(0);
    body_shine_begin(palette_a, IDENTITY);
    CHECK(body_shine_env() == NULL);
    body_shine_end();
}

/* port (stutter, the brake lamp's flip): a palette that differs from the last made one only in unusable entries gets the tables of a full make (made by the rows of the moved entries) */
static void test_a_flip_of_unusable_entries_makes_the_same_tables(void)
{
    uint8_t c[768] = { 0 }, d[768], usable[256] = { 0 };
    c[3 * 10] = 170, c[3 * 10 + 1] = 20, c[3 * 10 + 2] = 20;
    c[3 * 11] = 225, c[3 * 11 + 1] = 70, c[3 * 11 + 2] = 60;
    c[3 * 14] = 30, c[3 * 14 + 1] = 50, c[3 * 14 + 2] = 170;
    c[3 * 15] = 90, c[3 * 15 + 1] = 120, c[3 * 15 + 2] = 230;
    c[3 * 200] = 170, c[3 * 200 + 1] = 20, c[3 * 200 + 2] = 20;
    memcpy(d, c, sizeof d);
    d[3 * 200] = 30, d[3 * 200 + 1] = 50, d[3 * 200 + 2] = 170;   /* the lamp's entry */
    usable[10] = usable[11] = usable[14] = usable[15] = 1;
    palette_usable_set(usable);
    body_shine_enable(4);
    body_shine_begin(c, IDENTITY);
    body_shine_end();
    body_shine_begin(d, IDENTITY);
    const EnvShine *got = body_shine_env();
    ShineTables want;
    shine_tables_make(d, palette_usable(), palette_emissive(), &want);
    CHECK(got != NULL);
    CHECK(memcmp(got->paint, want.paint, sizeof want.paint) == 0);
    CHECK(memcmp(got->glass, want.glass, sizeof want.glass) == 0);
    CHECK(memcmp(got->paint_hard, want.paint_hard, sizeof want.paint_hard) == 0);
    CHECK(memcmp(got->glass_hard, want.glass_hard, sizeof want.glass_hard) == 0);
    CHECK(got->paint[CAR_SHINE_LEVELS - 1][200] != 200);   /* the moved entry's row is made for the new colour */
    body_shine_end();
    memset(usable, 1, sizeof usable);
    palette_usable_set(usable);   /* (back to every entry) */
}

/* the paint's position (Customize's Body shine) reaches the pass with the tables, a palette met again included */
static void test_the_paints_position_reaches_the_envmap(void)
{
    uint8_t c[768] = { 0 };
    c[3 * 11] = 200, c[3 * 11 + 1] = 60, c[3 * 11 + 2] = 60;
    body_shine_enable(4);
    static const struct { int pos; float cut; } CASES[] = { { PAINT_SHINE_FULL, 0.0f }, { PAINT_SHINE_OFF, 1.0f }, { PAINT_SHINE_SOFT, 0.5f }, { PAINT_SHINE_FULL, 0.0f } };
    for (int i = 0; i < 4; i++) {
        body_shine_paint(CASES[i].pos);
        body_shine_begin(c, IDENTITY);
        CHECK(body_shine_env() != NULL && body_shine_env()->paint_cut == CASES[i].cut);
        body_shine_end();
    }
}

int main(void)
{
    test_the_paints_position_reaches_the_envmap();
    test_a_flip_of_unusable_entries_makes_the_same_tables();
    test_off_sets_nothing();
    test_on_makes_the_envmap_for_the_palette_and_keeps_it();
    test_the_worlds_up_in_the_cameras_space();
    test_any_level_is_the_envmap();
    return TEST_REPORT();
}
