/* The added car a police car looks like (police_look.h), by the mode's police_car. */
#include "game/race/car_registry.h"
#include "game/race/police_look.h"
#include "test.h"

#include <string.h>

static int add(const char *id, const char *stem, int police)
{
    CarPiece p;
    memset(&p, 0, sizeof p);
    snprintf(p.id, sizeof p.id, "%s", id);
    snprintf(p.stem, sizeof p.stem, "%s", stem);
    p.police = police;
    char why[160];
    return car_registry_add(&p, why, sizeof why);
}

static void test_no_police_cars(void)
{
    car_registry_clear();
    add("plain", "PLAIN", 0);
    CHECK_EQ_INT(police_look_car("", "", 1, 2), -1);
    CHECK_EQ_INT(police_look_car("random", "", 1, 2), -1);
    CHECK_EQ_INT(police_look_car("plain", "", 1, 2), -1);    /* not a police car */
    CHECK_EQ_INT(police_look_car("gone", "", 1, 2), -1);     /* not installed */
}

static void test_one_and_random(void)
{
    car_registry_clear();
    add("plain", "PLAIN", 0);
    const int a = add("cop-a", "COPA", 1), b = add("cop-b", "COPB", 1);
    CHECK_EQ_INT(police_look_car("", "", 7, 2), -1);         /* Default: a track that names none */
    CHECK_EQ_INT(police_look_car("cop-b", "", 7, 2), b);
    int seen_a = 0, seen_b = 0;
    for (uint32_t seed = 0; seed < 64; seed++) {
        const int c = police_look_car("random", "", seed, 2);
        CHECK(c == a || c == b);
        CHECK_EQ_INT(police_look_car("random", "", seed, 2), c);   /* by the seed: the same again */
        seen_a |= c == a, seen_b |= c == b;
    }
    CHECK(seen_a && seen_b);
    int mixed = 0;
    for (int slot = 3; slot < 8; slot++) mixed |= police_look_car("random", "", 1, slot) != police_look_car("random", "", 1, 2);
    CHECK(mixed);                                         /* a pursuit's cars are not all one */
}

/* Default: the cars the track names (mod.ini police_car), among those installed and police */
static void test_the_tracks_cars(void)
{
    car_registry_clear();
    add("plain", "PLAIN", 0);
    const int a = add("cop-a", "COPA", 1), b = add("cop-b", "COPB", 1), c = add("cop-c", "COPC", 1);
    CHECK_EQ_INT(police_look_car("", "cop-b", 7, 2), b);
    CHECK_EQ_INT(police_look_car("", "gone,plain,cop-b", 7, 2), b);   /* one missing and one not a police car */
    CHECK_EQ_INT(police_look_car("", "gone,plain", 7, 2), -1);
    CHECK_EQ_INT(police_look_car("cop-c", "cop-a", 7, 2), c);         /* the player's pick is over the track's */
    int seen_a = 0, seen_b = 0;
    for (uint32_t seed = 0; seed < 64; seed++) {
        const int got = police_look_car("", "cop-a,cop-b", seed, 2);
        CHECK(got == a || got == b);
        CHECK_EQ_INT(police_look_car("", "cop-a,cop-b", seed, 2), got);
        seen_a |= got == a, seen_b |= got == b;
    }
    CHECK(seen_a && seen_b);
}

int main(void)
{
    test_no_police_cars();
    test_one_and_random();
    test_the_tracks_cars();
    return TEST_REPORT();
}
