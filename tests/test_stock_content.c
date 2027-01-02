/* dep59 step 4: the stock cars' and tracks' ids an edition names them by (formats/stock_content.h): the eight race cars and Warrior by
 * their numbers in the menus, the ten tracks by theirs; each id back to its number, and no id for anything else. */
#include "formats/stock_content.h"
#include "formats/track_piece.h"
#include "formats/edition_ini.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

static void test_cars(void)
{
    static const char *const CARS[] = { "rx7", "nsx", "supra", "911", "zr1", "viper", "512tr", "diablo" };
    for (int car = 0; car < 8; car++) {
        CHECK(stock_car_id(car) != NULL && strcmp(stock_car_id(car), CARS[car]) == 0);
        CHECK_EQ_INT(stock_car_of_id(CARS[car]), car);
    }
    CHECK(stock_car_id(11) != NULL && strcmp(stock_car_id(11), "warrior") == 0);
    CHECK_EQ_INT(stock_car_of_id("warrior"), 11);
    for (int car = 8; car <= 10; car++) CHECK(stock_car_id(car) == NULL);   /* PACK, CLOCK and CLASS are no car of an edition */
    CHECK(stock_car_id(-1) == NULL && stock_car_id(12) == NULL && stock_car_id(16) == NULL);
    CHECK_EQ_INT(stock_car_of_id("vette"), -1);
    CHECK_EQ_INT(stock_car_of_id("Viper"), -1);
    CHECK_EQ_INT(stock_car_of_id(""), -1);
    CHECK_EQ_INT(stock_car_of_id(NULL), -1);
}

static void test_tracks(void)
{
    static const char *const TRACKS[] = { "city", "coastal", "alpine", "rusty", "autumn", "burnt", "vertigo", "transtropolis", "vegas",
                                          "hidden", "lunar" };
    for (int track = 0; track < 11; track++) {
        CHECK(stock_track_id(track) != NULL && strcmp(stock_track_id(track), TRACKS[track]) == 0);
        CHECK_EQ_INT(stock_track_of_id(TRACKS[track]), track);
    }
    CHECK_EQ_INT(stock_track_of_id("hidden"), 9);
    CHECK_EQ_INT(stock_track_of_id("lunar"), STOCK_TRACK_LUNAR);   /* dep59 Lunar: Rusty's rally on the moon, an entry of its own */
    CHECK_EQ_INT(STOCK_TRACK_LUNAR, 10);
    CHECK_EQ_INT(STOCK_TRACK_COUNT, 11);
    CHECK(stock_track_id(-1) == NULL && stock_track_id(11) == NULL);
    CHECK_EQ_INT(stock_track_of_id("coast"), -1);
    CHECK_EQ_INT(stock_track_of_id(NULL), -1);
}

/* every stock id can stand in an edition's file, and no car's id is a track's */
static void test_ids_fit_an_edition(void)
{
    for (int car = 0; car < 12; car++)
        if (stock_car_id(car) != NULL) {
            CHECK_EQ_INT(edition_id_ok(stock_car_id(car)), 1);
            CHECK_EQ_INT(stock_track_of_id(stock_car_id(car)), -1);
        }
    for (int track = 0; track < STOCK_TRACK_COUNT; track++) CHECK_EQ_INT(edition_id_ok(stock_track_id(track)), 1);
}

/* dep59 step 4b: the English names the CONTENT screen shows them by; none for a number that is no stock piece, nor for the hidden track */
static void test_names(void)
{
    static const char *const CARS[] = { "Mazda RX-7", "Acura NSX", "Toyota Supra Turbo", "Porsche 911 Carrera", "Chevrolet Corvette ZR-1",
                                        "Dodge Viper RT/10", "Ferrari 512TR", "Lamborghini Diablo VT" };
    for (int car = 0; car < 8; car++) CHECK(stock_car_name(car) != NULL && strcmp(stock_car_name(car), CARS[car]) == 0);
    CHECK(stock_car_name(11) != NULL && strcmp(stock_car_name(11), "Warrior PTO E/2") == 0);
    for (int car = 8; car <= 10; car++) CHECK(stock_car_name(car) == NULL);
    CHECK(stock_car_name(-1) == NULL && stock_car_name(12) == NULL);
    static const char *const TRACKS[] = { "City", "Coastal", "Alpine", "Rusty Springs", "Autumn Valley", "Burnt Sienna", "Vertigo Ridge",
                                          "Transtropolis", "Lost Vegas" };
    for (int track = 0; track < 9; track++) CHECK(stock_track_name(track) != NULL && strcmp(stock_track_name(track), TRACKS[track]) == 0);
    CHECK(stock_track_name(9) == NULL);   /* the hidden track: never listed */
    CHECK(stock_track_name(10) != NULL && strcmp(stock_track_name(10), "Lunar Springs") == 0);
    CHECK(stock_track_name(-1) == NULL && stock_track_name(11) == NULL);
}

/* BYTES-486: what each race car is, for the tournaments' conditions, is data (data/car_facts.txt): every line of that file is what the
 * function answers, so that a value changes there and nowhere else */
static void test_car_facts(void)
{
    FILE *file = fopen(TNFS_SOURCE_DIR "/data/car_facts.txt", "r");
    CHECK(file != NULL);
    if (file == NULL) return;
    char line[128], id[16], country[16], category[16];
    int year, seen = 0;
    while (fgets(line, sizeof line, file) != NULL) {
        if (line[0] == '#' || line[0] == '\n') continue;
        CHECK_EQ_INT(sscanf(line, "%15s %d %15s %15s", id, &year, country, category), 4);
        const StockCarFacts *f = stock_car_facts(stock_car_of_id(id));
        CHECK(f != NULL);
        if (f == NULL) continue;
        CHECK_EQ_INT(f->year, year);
        CHECK(strcmp(f->country, country) == 0 && strcmp(f->category, category) == 0);
        CHECK(year >= 1900 && year <= 2100);
        CHECK(strcmp(category, "street") == 0 || strcmp(category, "sport") == 0 || strcmp(category, "race") == 0 || strcmp(category, "rally") == 0);
        ++seen;
    }
    fclose(file);
    CHECK_EQ_INT(seen, 8);
    for (int car = 0; car < 8; car++) CHECK(stock_car_facts(car) != NULL);
    CHECK(stock_car_facts(STOCK_CAR_WARRIOR) == NULL);   /* an invented car: no facts */
    CHECK(stock_car_facts(-1) == NULL && stock_car_facts(8) == NULL && stock_car_facts(12) == NULL);
}

/* the hours and weathers each CD track takes: Lost Vegas the night alone */
static void test_track_conditions(void)
{
    for (int t = 0; t < STOCK_TRACK_COUNT; t++) {
        CHECK_EQ_INT(stock_track_times(t), t == 8 ? TRACK_TIME_NIGHT : TRACK_TIME_ALL);
        CHECK_EQ_INT(stock_track_weathers(t), TRACK_WEATHER_ALL);
    }
    CHECK_EQ_INT(stock_track_times(-1), TRACK_TIME_ALL);
}

int main(void)
{
    test_track_conditions();
    test_car_facts();
    test_cars();
    test_tracks();
    test_ids_fit_an_edition();
    test_names();
    return TEST_REPORT();
}
