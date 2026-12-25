/* A Restomod tournament's file, tournaments/<id>.ini (formats/tournament_ini.h): a name, the cars that may enter, the order and the
 * races, each a track and its conditions; a bad file is refused with the reason. */
#include "formats/tournament_ini.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

static int parse(const char *text, TournamentIni *t)
{
    char why[160] = "";
    const int ok = tournament_ini_parse((const uint8_t *)text, strlen(text), t, why, sizeof why);
    CHECK(ok ? why[0] == '\0' : why[0] != '\0');
    return ok;
}

static void test_reads_a_tournament(void)
{
    TournamentIni t;
    CHECK_EQ_INT(parse("# ours\r\nname=Night Cup\r\ncars=rx7, nsx ,supra\r\norder=fixed\r\ncar_change=locked\r\n"
                       "race=rusty laps=8 time=night weather=rain reverse\r\nrace=city mirror rally\r\n", &t), 1);
    CHECK(strcmp(t.name, "Night Cup") == 0);
    CHECK_EQ_INT(t.cars, 3);
    CHECK(strcmp(t.car[1], "nsx") == 0);
    CHECK_EQ_INT(t.order_fixed, 1);
    CHECK_EQ_INT(t.car_locked, 1);
    CHECK_EQ_INT(t.races, 2);
    CHECK(strcmp(t.race[0].track, "rusty") == 0);
    CHECK_EQ_INT(t.race[0].laps, 8);
    CHECK_EQ_INT(t.race[0].time, TOURNAMENT_NIGHT);
    CHECK_EQ_INT(t.race[0].weather, TOURNAMENT_RAIN);
    CHECK_EQ_INT(t.race[0].reverse, 1);
    CHECK_EQ_INT(t.race[0].mirror, 0);
    CHECK_EQ_INT(t.race[1].mirror, 1);
    CHECK_EQ_INT(t.race[1].rally, 1);
}

static void test_defaults(void)
{
    TournamentIni t;
    CHECK_EQ_INT(parse("name=A\nrace=city\n", &t), 1);
    CHECK_EQ_INT(t.cars, 0);   /* any car */
    CHECK_EQ_INT(t.order_fixed, 0);
    CHECK_EQ_INT(t.car_locked, 0);
    CHECK_EQ_INT(t.conditions_free, 0);
    CHECK_EQ_INT(parse("name=A\nconditions=free\nrace=city\n", &t), 1);
    CHECK_EQ_INT(t.conditions_free, 1);
    CHECK_EQ_INT(parse("name=A\nconditions=fixed\nrace=city\n", &t), 1);
    CHECK_EQ_INT(t.conditions_free, 0);
    CHECK_EQ_INT(t.race[0].laps, 0);   /* the track's own */
    CHECK_EQ_INT(t.race[0].time, TOURNAMENT_DAY);
    CHECK_EQ_INT(t.race[0].weather, TOURNAMENT_CLEAR);
    CHECK_EQ_INT(t.race[0].mirror + t.race[0].rally + t.race[0].reverse, 0);
    CHECK_EQ_INT(parse("name=A\nlater=kept\nrace=city\n", &t), 1);   /* a later version's key */
}

static void test_refuses(void)
{
    static const char *const bad[] = {
        "race=city\n",                                  /* no name */
        "name=A\n",                                     /* no race */
        "name=\nrace=city\n",
        "name=A name that is far too long for a card\nrace=city\n",
        "name=A\nname=B\nrace=city\n",
        "name=A\nrace=\n",
        "name=A\nrace=City\n",                          /* not an id */
        "name=A\nrace=original\n",
        "name=A\nrace=city\nrace=city night\n",          /* a track twice */
        "name=A\nrace=city time=noon\n",
        "name=A\nrace=city weather=snow\n",
        "name=A\nrace=city laps=0\n",
        "name=A\nrace=city laps=100\n",
        "name=A\nrace=city laps=4x\n",
        "name=A\nrace=city sideways\n",                  /* a condition it does not know would be dropped */
        "name=A\ncars=rx7,rx7\nrace=city\n",
        "name=A\ncars=RX7\nrace=city\n",
        "name=A\norder=random\nrace=city\n",
        "name=A\ncar_change=no\nrace=city\n",
        "name=A\nconditions=open\nrace=city\n",
        "name=A\nrace city\n",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        TournamentIni t;
        if (parse(bad[i], &t)) {
            printf("accepted: %s\n", bad[i]);
            CHECK(0);
        }
        CHECK_EQ_INT(t.races, 0);
    }
}

static void test_too_many_races(void)
{
    char text[1024] = "name=A\n";
    for (int i = 0; i <= TOURNAMENT_RACES_MAX; i++) {
        const size_t at = strlen(text);
        snprintf(text + at, sizeof text - at, "race=t%d\n", i);
    }
    TournamentIni t;
    CHECK_EQ_INT(parse(text, &t), 0);
}

static void test_writes_what_it_reads(void)
{
    static const char *const files[] = {
        "name=A\nrace=city\n",
        "name=Night Cup\ncars=rx7,nsx,supra\norder=fixed\ncar_change=locked\nconditions=free\n"
        "race=rusty time=night weather=rain laps=8 reverse\nrace=city mirror rally\n",
    };
    for (int i = 0; i < 2; i++) {
        TournamentIni t, back;
        CHECK_EQ_INT(parse(files[i], &t), 1);
        char text[TOURNAMENT_MAX_SIZE];
        const int size = tournament_ini_format(&t, text, sizeof text);
        CHECK_EQ_INT(size, (int)strlen(files[i]));
        CHECK(strcmp(text, files[i]) == 0);   /* the defaults are left out */
        CHECK_EQ_INT(parse(text, &back), 1);
        CHECK(memcmp(&back, &t, sizeof t) == 0);
        CHECK_EQ_INT(tournament_ini_format(&t, text, (size_t)size), 0);   /* no room for the NUL: nothing */
        CHECK_EQ_INT(text[0], '\0');
    }
}

int main(void)
{
    test_writes_what_it_reads();
    test_reads_a_tournament();
    test_defaults();
    test_refuses();
    test_too_many_races();
    return TEST_REPORT();
}
