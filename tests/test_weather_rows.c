/* port (weather): the weather's fog tables when only an entry the searches cannot pick moved (the brake lamp's flip) are made again in that row only (weather_tables_for), and are what a
 * whole rebuild makes. A colour the tables are made toward moving with the palette, or the colours to pick from changing, is a whole rebuild. */
#include "tests/test.h"

#include "game/sys/palette.h"
#include "game/viewer/drive_light.h"
#include "game/sys/port_settings.h"
#include "game/viewer/modern_road.h"
#include "game/viewer/weather_sky.h"

#include <stdlib.h>
#include <string.h>

enum { LAMP = 71 };

/* the light and settings the tables read, fixed (a neutral tint, no fog sampling) */
void drive_light_tint(float out[3]) { out[0] = out[1] = out[2] = 1.0f; }
int drive_light_night(void) { return 0; }
int port_fog_sample(void) { return 0; }
int port_fog_lift(void) { return 0; }

static TrackArt art;
static ModernLook look;

static void make_palette(uint8_t pal[768], int lamp_flipped)
{
    for (int i = 0; i < 256; i++) pal[3 * i] = (uint8_t)i, pal[3 * i + 1] = (uint8_t)(255 - i), pal[3 * i + 2] = (uint8_t)(i * 3);
    if (lamp_flipped) pal[3 * LAMP] = 251, pal[3 * LAMP + 1] = 20, pal[3 * LAMP + 2] = 20;
    else pal[3 * LAMP] = 60, pal[3 * LAMP + 1] = 12, pal[3 * LAMP + 2] = 12;
}

static int tables_equal(const WeatherTables *a, const WeatherTables *b)
{
    return memcmp(a->sky, b->sky, sizeof a->sky) == 0 && memcmp(a->levels, b->levels, sizeof a->levels) == 0 && memcmp(a->flash, b->flash, sizeof a->flash) == 0 &&
           memcmp(a->rain4, b->rain4, sizeof a->rain4) == 0 && memcmp(a->rain_ramp, b->rain_ramp, sizeof a->rain_ramp) == 0 && memcmp(a->mood, b->mood, sizeof a->mood) == 0 && memcmp(a->tail, b->tail, sizeof a->tail) == 0 &&
           memcmp(a->head, b->head, sizeof a->head) == 0 && memcmp(a->lens, b->lens, sizeof a->lens) == 0;
}

/* the tables for the flipped palette, made as a patch of the other palette's, and made whole (another weather in between) */
static void check_patch_equals_whole(int weather)
{
    static WeatherTables patched, whole;
    uint8_t usable[256];
    memset(usable, 1, sizeof usable);
    usable[0xfe] = usable[0xff] = 0, usable[LAMP] = 0;
    palette_usable_set(usable);
    make_palette(art.palette, 0);
    WeatherTables *const live = (WeatherTables *)(uintptr_t)weather_tables_for(&art, weather, 0, 0, &look);
    const uint8_t was = live->sky[5];
    live->sky[5] ^= 0xff;   /* a mark in a row that did not move: a patch leaves it, a whole rebuild writes it over */
    make_palette(art.palette, 1);
    memcpy(&patched, weather_tables_for(&art, weather, 0, 0, &look), sizeof patched);
    CHECK(patched.sky[5] == (uint8_t)(was ^ 0xff));   /* the patch was taken: only the lamp's row was made again */
    patched.sky[5] = was;
    (void)weather_tables_for(&art, weather == WEATHER_RAIN ? WEATHER_FOG : WEATHER_RAIN, 0, 0, &look);   /* another weather: the next is made whole */
    memcpy(&whole, weather_tables_for(&art, weather, 0, 0, &look), sizeof whole);
    CHECK(tables_equal(&patched, &whole));
    make_palette(art.palette, 0);   /* and back, as the flip does */
    memcpy(&patched, weather_tables_for(&art, weather, 0, 0, &look), sizeof patched);
    (void)weather_tables_for(&art, weather == WEATHER_RAIN ? WEATHER_FOG : WEATHER_RAIN, 0, 0, &look);
    memcpy(&whole, weather_tables_for(&art, weather, 0, 0, &look), sizeof whole);
    CHECK(tables_equal(&patched, &whole));
}

/* the entry set aside in the same step its colour moves: the colours to pick from changed, so the tables are whole (every row picks from the new set) */
static void check_set_change_is_whole(void)
{
    static WeatherTables after, whole;
    uint8_t usable[256];
    memset(usable, 1, sizeof usable);
    usable[0xfe] = usable[0xff] = 0;
    palette_usable_set(usable);
    make_palette(art.palette, 0);
    WeatherTables *const live = (WeatherTables *)(uintptr_t)weather_tables_for(&art, WEATHER_RAIN, 0, 0, &look);
    const uint8_t was = live->sky[5];
    live->sky[5] ^= 0xff;
    usable[LAMP] = 0;
    palette_usable_set(usable);
    make_palette(art.palette, 1);
    memcpy(&after, weather_tables_for(&art, WEATHER_RAIN, 0, 0, &look), sizeof after);
    CHECK(after.sky[5] == was);   /* made whole: the mark is written over */
    (void)weather_tables_for(&art, WEATHER_FOG, 0, 0, &look);
    memcpy(&whole, weather_tables_for(&art, WEATHER_RAIN, 0, 0, &look), sizeof whole);
    CHECK(tables_equal(&after, &whole));
}

/* the road's own fog tables (modern_look_style): the same */
static void check_look_patch(void)
{
    static ModernLook l;
    static uint8_t whole[MODERN_FOG_LEVELS][256];
    uint8_t usable[256];
    memset(usable, 1, sizeof usable);
    usable[0xfe] = usable[0xff] = 0, usable[LAMP] = 0;
    palette_usable_set(usable);
    memset(&l, 0, sizeof l);
    make_palette(art.palette, 0);
    (void)modern_look_style(&l, &art, 1, 1, 100);
    const uint8_t was = l.tables[3][5];
    l.tables[3][5] ^= 0xff;
    make_palette(art.palette, 1);
    (void)modern_look_style(&l, &art, 1, 1, 100);
    CHECK(l.tables[3][5] == (uint8_t)(was ^ 0xff));   /* the patch was taken */
    l.tables[3][5] = was;
    modern_fog_tables(art.palette, l.rgb, whole);
    CHECK(memcmp(l.tables, whole, sizeof whole) == 0);
    usable[LAMP] = 1;   /* the colours to pick from changed with the palette: whole */
    palette_usable_set(usable);
    make_palette(art.palette, 0);
    l.tables[3][5] ^= 0xff;
    (void)modern_look_style(&l, &art, 1, 1, 100);
    CHECK(l.tables[3][5] == was);
}

int main(void)
{
    check_patch_equals_whole(WEATHER_RAIN);
    check_patch_equals_whole(WEATHER_STORM);
    check_set_change_is_whole();
    check_look_patch();
    return TEST_REPORT();
}
