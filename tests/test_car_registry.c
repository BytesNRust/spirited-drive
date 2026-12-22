/* dep59 step 1: the registry of added cars (game/race/car_registry.h). The exe's twelve keep their numbers and names; an added car gets the
 * lowest free number from CAR_ADDED_FIRST and keeps it while it stays registered (a number in another's hand never comes to name another car);
 * a second id or stem, a stem car_piece_stem_ok refuses (an original's, or one with the reduced model's 'M'), a model outside the originals, the 65th car: refused. */
#include "formats/car_piece.h"
#include "game/race/car_load.h"
#include "game/race/car_registry.h"
#include "test.h"

#include <string.h>

static CarPiece piece(const char *id, const char *stem, int sound, int ai)
{
    CarPiece p;
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "%s", id);
    snprintf(p.name, sizeof p.name, "%s", id);
    snprintf(p.stem, sizeof p.stem, "%s", stem);
    snprintf(p.short_name, sizeof p.short_name, "%s", stem);
    p.sound_model = sound, p.ai = (CarAiTuning){ CAR_AI_PACE_MIN + ai, CAR_AI_COAST_DEFAULT }, p.dash_model = -1;   /* 3b: its own AI */
    return p;
}

static int add(const char *id, const char *stem, int sound, int ai, char *why)
{
    const CarPiece p = piece(id, stem, sound, ai);
    why[0] = '\0';
    return car_registry_add(&p, why, 160);
}

static void test_originals_unchanged(void)
{
    car_registry_clear();
    for (int car = 0; car < CAR_MODELS; car++) {
        CHECK(car_registry_stem(car) == car_model_names[car]);
        CHECK_EQ_INT(car_registry_sound_model(car), car);
        CHECK_EQ_INT(car_registry_is_added(car), 0);
        CHECK(car_registry_piece(car) == NULL);
    }
    for (int car = 0; car < CAR_ORIGINAL_MODELS; car++) CHECK_EQ_INT(car_registry_ai_model(car), car);
    CHECK_EQ_INT(car_registry_ai_model(8), -1);
    CHECK(car_registry_stem(12) == NULL && car_registry_stem(16) == NULL && car_registry_stem(-1) == NULL);
    CHECK_EQ_INT(car_registry_sound_model(16), -1);
    CHECK_EQ_INT(car_registry_ai_model(16), -1);
    CHECK_EQ_INT(car_registry_dash_model(16), -1);
    CHECK_EQ_INT(car_registry_lamp_model(16), -1);
    for (int car = 0; car < CAR_MODELS; car++) CHECK_EQ_INT(car_registry_dash_model(car), car);
    for (int car = 0; car < CAR_MODELS; car++) CHECK_EQ_INT(car_registry_lamp_model(car), car);
    CHECK_EQ_INT(car_registry_is_added(16), 0);
}

static void test_add_and_look_up(void)
{
    char why[160];
    car_registry_clear();
    CHECK_EQ_INT(add("f40", "F40", 4, 1, why), 16);
    CHECK_EQ_INT(car_registry_find("f40"), 16);
    CHECK(strcmp(car_registry_stem(16), "F40") == 0);
    CHECK_EQ_INT(car_registry_sound_model(16), 4);
    CHECK_EQ_INT(car_registry_ai_model(16), -1);   /* 3b: an added car has no original's AI... */
    CHECK(car_registry_ai(16) != NULL && car_registry_ai(16)->pace == CAR_AI_PACE_MIN + 1);   /* ...but its own */
    CHECK(car_registry_ai(3) == NULL);
    CHECK_EQ_INT(car_registry_dash_model(16), -1);   /* no dash_from: no cockpit (port_no_cockpit), not its sound_from's */
    CHECK_EQ_INT(car_registry_lamp_model(16), CAR_LAMP_STANDARD);   /* the standard red, not its sound_from's */
    CHECK_EQ_INT(car_registry_is_added(16), 1);
    CHECK(car_registry_piece(16) != NULL && strcmp(car_registry_piece(16)->id, "f40") == 0);
    CHECK_EQ_INT(add("cobra", "COBRA", 0, 0, why), 17);
    CarPiece dashed = piece("dashed", "DASHED", 2, 3);
    dashed.dash_model = 6;
    CHECK_EQ_INT(car_registry_add(&dashed, why, sizeof why), 18);
    CHECK_EQ_INT(car_registry_dash_model(18), 6);   /* its dash_from */
    /* whose cockpit the race shows: an original's own, an added car's own files, else its dash_from's, else none */
    CHECK_EQ_INT(car_registry_cockpit_car(3), 3);
    CHECK_EQ_INT(car_registry_cockpit_car(16), -1);
    CHECK_EQ_INT(car_registry_cockpit_car(18), 6);
    CHECK_EQ_INT(car_registry_cockpit_car(40), -1);
    CarPiece own = piece("own", "OWNDASH", 2, 3);
    own.own_cockpit = 1;
    CHECK_EQ_INT(car_registry_add(&own, why, sizeof why), 19);
    CHECK_EQ_INT(car_registry_cockpit_car(19), 19);
    CHECK_EQ_INT(car_registry_dash_model(19), -1);   /* the needle and digits still follow dash_from */
    own.dash_model = 3, own.own_cockpit = 1;
    CHECK_EQ_INT(car_registry_update(&own, why, sizeof why), 19);
    CHECK_EQ_INT(car_registry_cockpit_car(19), 19);
    CHECK_EQ_INT(car_registry_dash_model(19), 3);
    CHECK_EQ_INT(car_registry_remove("own"), 1);
    CHECK_EQ_INT(car_registry_remove("dashed"), 1);
    CHECK_EQ_INT(car_registry_count(), 2);
    CHECK_EQ_INT(car_registry_find("nope"), -1);
    CHECK_EQ_INT(car_registry_find(NULL), -1);
}

static void test_numbers_stay(void)
{
    char why[160];
    car_registry_clear();
    CHECK_EQ_INT(add("a", "A1", 0, 0, why), 16);
    CHECK_EQ_INT(add("b", "B1", 0, 0, why), 17);
    CHECK_EQ_INT(add("c", "C1", 0, 0, why), 18);
    CHECK_EQ_INT(car_registry_remove("a"), 1);
    CHECK_EQ_INT(car_registry_remove("a"), 0);   /* not there any more */
    CHECK_EQ_INT(car_registry_find("b"), 17);    /* the others keep theirs */
    CHECK_EQ_INT(car_registry_find("c"), 18);
    CHECK_EQ_INT(car_registry_is_added(16), 0);
    CHECK(car_registry_stem(16) == NULL);
    CHECK_EQ_INT(car_registry_count(), 2);
    CHECK_EQ_INT(add("d", "D1", 0, 0, why), 16);  /* a new one takes the free number */
    CHECK_EQ_INT(add("a", "A1", 0, 0, why), 19);
    CHECK_EQ_INT(add("e", "A1", 0, 0, why), -1);  /* a removed car's stem is free only while it is removed */
    CarPiece p = piece("b", "B2", 4, 3);           /* a piece that stays, its card changed: the same number */
    CHECK_EQ_INT(car_registry_update(&p, why, sizeof why), 17);
    CHECK(strcmp(car_registry_stem(17), "B2") == 0);
    CHECK_EQ_INT(car_registry_sound_model(17), 4);
    p = piece("b", "B2", 4, 3);                    /* its own stem again is no clash */
    CHECK_EQ_INT(car_registry_update(&p, why, sizeof why), 17);
    p = piece("b", "C1", 0, 0);                    /* another's stem: refused, left as it was */
    CHECK_EQ_INT(car_registry_update(&p, why, sizeof why), -1);
    CHECK(strcmp(car_registry_stem(17), "B2") == 0);
    p = piece("zz", "ZZ", 0, 0);                   /* not registered */
    CHECK_EQ_INT(car_registry_update(&p, why, sizeof why), -1);
    CHECK_EQ_INT(car_registry_count(), 4);
}

static void test_refusals(void)
{
    char why[160];
    car_registry_clear();
    CHECK_EQ_INT(add("f40", "F40", 4, 1, why), 16);
    CHECK_EQ_INT(add("f40", "OTHER", 4, 1, why), -1);   /* the same id */
    CHECK(strstr(why, "id") != NULL);
    CHECK_EQ_INT(add("f40b", "F40", 4, 1, why), -1);   /* the same stem */
    CHECK(strstr(why, "stem") != NULL);
    CHECK_EQ_INT(add("f40c", "f40", 4, 1, why), -1);   /* not A-Z 0-9 */
    static const char *const TAKEN[] = { "DVIPER", "MRX7", "MTSUPRA", "TRAFFC", "COPMUST", "P911T", "MP911T", "WAGON", "MJEEP" };
    for (size_t i = 0; i < sizeof TAKEN / sizeof TAKEN[0]; i++) CHECK_EQ_INT(add("x", TAKEN[i], 0, 0, why), -1);
    CHECK_EQ_INT(add("x", "", 0, 0, why), -1);
    CHECK_EQ_INT(add("", "X1", 0, 0, why), -1);
    CHECK_EQ_INT(add("x", "X1", 12, 0, why), -1);   /* the sound of a car past the twelve */
    CHECK_EQ_INT(add("x", "X1", -1, 0, why), -1);
    /* 3b: no ai_from rule: an added car's AI is its own tuning, not an original's number */
    CHECK_EQ_INT(car_registry_count(), 1);
    car_registry_clear();
    for (int i = 0; i < CAR_ADDED_MAX; i++) {
        char id[16], stem[9];
        snprintf(id, sizeof id, "car%d", i);
        snprintf(stem, sizeof stem, "CAR%d", i);
        CHECK_EQ_INT(add(id, stem, 0, 0, why), CAR_ADDED_FIRST + i);
    }
    CHECK_EQ_INT(add("one-more", "ONEMORE", 0, 0, why), -1);
    CHECK(strstr(why, "64") != NULL);
    CHECK_EQ_INT(car_registry_count(), CAR_ADDED_MAX);
    CHECK_EQ_INT(car_registry_is_added(CAR_ADDED_FIRST + CAR_ADDED_MAX), 0);
}

/* every root the race loads an original by is one no added car may take (car_piece.c keeps its own list, from slots.h) */
static void test_the_race_stems_are_kept(void)
{
    for (int car = 0; car < CAR_MODELS; car++) {
        char upper[16];
        size_t i = 0;
        for (; car_model_names[car][i] != '\0' && i + 1 < sizeof upper; i++)
            upper[i] = (char)(car_model_names[car][i] >= 'a' && car_model_names[car][i] <= 'z' ? car_model_names[car][i] - 32 : car_model_names[car][i]);
        upper[i] = '\0';
        CHECK_EQ_INT(car_piece_stem_ok(upper), 0);
        char reduced[18];
        snprintf(reduced, sizeof reduced, "M%s", upper);
        CHECK_EQ_INT(car_piece_stem_ok(reduced), 0);
    }
}

static void test_clear(void)
{
    char why[160];
    car_registry_clear();
    CHECK_EQ_INT(add("f40", "F40", 4, 1, why), 16);
    car_registry_clear();
    CHECK_EQ_INT(car_registry_count(), 0);
    CHECK_EQ_INT(car_registry_find("f40"), -1);
    CHECK_EQ_INT(car_registry_is_added(16), 0);
}

int main(void)
{
    test_originals_unchanged();
    test_add_and_look_up();
    test_numbers_stay();
    test_refusals();
    test_the_race_stems_are_kept();
    test_clear();
    return TEST_REPORT();
}
