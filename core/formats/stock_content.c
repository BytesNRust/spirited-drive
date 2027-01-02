/* port (dep59 step 4): see stock_content.h. */
#include "formats/track_piece.h"
#include "formats/stock_content.h"

#include <stdio.h>
#include <string.h>

static const char *const CARS[STOCK_CAR_WARRIOR + 1] = {
    "rx7", "nsx", "supra", "911", "zr1", "viper", "512tr", "diablo", NULL, NULL, NULL, "warrior",
};

static const char *const TRACKS[STOCK_TRACK_COUNT] = {
    "city", "coastal", "alpine", "rusty", "autumn", "burnt", "vertigo", "transtropolis", "vegas", "hidden", "lunar",
};

static const char *const CAR_NAMES[STOCK_CAR_WARRIOR + 1] = {
    "Mazda RX-7", "Acura NSX", "Toyota Supra Turbo", "Porsche 911 Carrera", "Chevrolet Corvette ZR-1", "Dodge Viper RT/10", "Ferrari 512TR",
    "Lamborghini Diablo VT", NULL, NULL, NULL, "Warrior PTO E/2",
};

static const char *const TRACK_NAMES[STOCK_TRACK_COUNT] = {
    "City", "Coastal", "Alpine", "Rusty Springs", "Autumn Valley", "Burnt Sienna", "Vertigo Ridge", "Transtropolis", "Lost Vegas", NULL,
    "Lunar Springs",
};

/* the place of `id` in `table` (`n` long, NULL holes), or -1 */
static int find(const char *const *table, int n, const char *id)
{
    if (id == NULL) return -1;
    for (int i = 0; i < n; i++)
        if (table[i] != NULL && strcmp(table[i], id) == 0) return i;
    return -1;
}

const char *stock_car_id(int car)
{
    return car >= 0 && car <= STOCK_CAR_WARRIOR ? CARS[car] : NULL;
}

int stock_car_of_id(const char *id)
{
    return find(CARS, STOCK_CAR_WARRIOR + 1, id);
}

const char *stock_track_id(int track)
{
    return track >= 0 && track < STOCK_TRACK_COUNT ? TRACKS[track] : NULL;
}

int stock_track_of_id(const char *id)
{
    return find(TRACKS, STOCK_TRACK_COUNT, id);
}

const char *stock_car_name(int car)
{
    return car >= 0 && car <= STOCK_CAR_WARRIOR ? CAR_NAMES[car] : NULL;
}

const char *stock_track_name(int track)
{
    return track >= 0 && track < STOCK_TRACK_COUNT ? TRACK_NAMES[track] : NULL;
}

/* by stock_track_name's order; 0 is all */
static const struct { uint8_t times, weathers; } TRACK_CONDITIONS[STOCK_TRACK_COUNT] = { [8] = { TRACK_TIME_NIGHT, 0 } };

int stock_track_times(int track)
{
    return track >= 0 && track < STOCK_TRACK_COUNT && TRACK_CONDITIONS[track].times != 0 ? TRACK_CONDITIONS[track].times : TRACK_TIME_ALL;
}

int stock_track_weathers(int track)
{
    return track >= 0 && track < STOCK_TRACK_COUNT && TRACK_CONDITIONS[track].weathers != 0 ? TRACK_CONDITIONS[track].weathers : TRACK_WEATHER_ALL;
}

/* data/car_facts.txt as bytes, made by CMake */
static const unsigned char CAR_FACTS_TEXT[] = {
#include "car_facts.inc"
};

const StockCarFacts *stock_car_facts(int car)
{
    static struct {
        StockCarFacts facts;
        char country[16], category[16];
    } table[STOCK_CAR_WARRIOR + 1];
    static int read;
    if (!read) {
        read = 1;
        for (const char *at = (const char *)CAR_FACTS_TEXT; at != NULL; at = strchr(at, '\n'), at = at == NULL ? NULL : at + 1) {
            char id[16], country[16], category[16];
            int year;
            if (sscanf(at, "%15s %d %15s %15s", id, &year, country, category) != 4) continue;   /* a comment, an empty line */
            const int n = stock_car_of_id(id);
            if (n < 0) continue;
            snprintf(table[n].country, sizeof table[n].country, "%s", country);
            snprintf(table[n].category, sizeof table[n].category, "%s", category);
            table[n].facts = (StockCarFacts){ year, table[n].country, table[n].category };
        }
    }
    return car >= 0 && car <= STOCK_CAR_WARRIOR && table[car].facts.year != 0 ? &table[car].facts : NULL;
}
