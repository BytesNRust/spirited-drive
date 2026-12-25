/* port: a car's lit table is drawn when the frame is flushed (light_cache.h): the tables of the cars after it, or a palette entry written by
 * one of their draws, must leave its bytes alone, or that car is drawn black. */
#include "game/race/light_cache.h"
#include "test.h"

#include <string.h>

static LightCache cache;

static uint8_t *table_of(const uint8_t palette[768], int ratio, int *make)
{
    const int key[LIGHT_CACHE_KEY] = { ratio };
    return light_cache_table(&cache, palette, key, make);
}

int main(void)
{
    uint8_t palette[768] = { 0 };
    int make;
    uint8_t *const first = table_of(palette, 1, &make);
    CHECK_EQ_INT(make, 1);
    memset(first, 7, 256);   /* the caller fills it; the car's polygons hold the pointer */
    CHECK(table_of(palette, 1, &make) == first);
    CHECK_EQ_INT(make, 0);

    palette[3 * 62] = 1;   /* the next car's draw writes its own entry */
    uint8_t *const second = table_of(palette, 1, &make);
    CHECK_EQ_INT(make, 1);   /* made again, from the palette as it is now */
    CHECK(second != first);
    CHECK_EQ_INT(first[62], 7);

    for (int car = 2; car < 32; car++) {   /* a tunnel: every car at its own ratio */
        uint8_t *const table = table_of(palette, car, &make);
        CHECK(table != first);
        memset(table, car, 256);
    }
    CHECK_EQ_INT(first[62], 7);
    return TEST_REPORT();
}
