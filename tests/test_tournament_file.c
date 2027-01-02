/* The tournaments a player can race (game/sys/tournament_file.h) on a scratch player folder: the game's own come first and load and can
 * be raced with the standard game; the player's files follow in order; one whose pieces or conditions the game cannot give is refused. */
#include "formats/stock_content.h"
#include "game/sys/tournament_file.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { LIST = 32 };

static char base[256], pref[300];

static void write_file(const char *rel, const char *text)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/tournaments", pref);
    mkdir(path, 0777);
    snprintf(path, sizeof path, "%s/%s", pref, rel);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) {
        fputs(text, f);
        fclose(f);
    }
}

static TournamentIni of(const char *text)
{
    TournamentIni t;
    char why[160] = "";
    CHECK(tournament_ini_parse((const uint8_t *)text, strlen(text), &t, why, sizeof why));
    return t;
}

static int playable(const char *text, const Edition *edition)
{
    const TournamentIni t = of(text);
    char why[160] = "";
    const int ok = tournament_playable(&t, edition, why, sizeof why);
    CHECK(ok ? why[0] == '\0' : why[0] != '\0');
    return ok;
}

static void test_the_games_own(void)
{
    char ids[LIST][MOD_INI_ID_MAX + 1];
    const int n = tournament_list(ids, LIST);
    CHECK_EQ_INT(n, 3);
    CHECK(strcmp(ids[0], "circuit-masters") == 0 && strcmp(ids[1], "dust-devil-rally") == 0 && strcmp(ids[2], "midnight-cup") == 0);
    for (int i = 0; i < n; i++) {
        TournamentIni t;
        char why[160] = "";
        CHECK(tournament_load(ids[i], &t, why, sizeof why));
        CHECK(tournament_playable(&t, NULL, why, sizeof why));
        CHECK(t.races >= 3);
    }
}

/* the three, as the players read them in docs/playing.md */
static void test_the_games_own_races(void)
{
    static const struct {
        const char *id, *name;
        int fixed, races;
        const char *track[5];
    } WANT[] = {
        { "circuit-masters", "Circuit Masters", 1, 5, { "rusty", "autumn", "burnt", "vertigo", "transtropolis" } },
        { "dust-devil-rally", "Dust Devil Rally", 0, 5, { "rusty", "autumn", "burnt", "vertigo", "transtropolis" } },
        { "midnight-cup", "Midnight Cup", 0, 3, { "city", "coastal", "transtropolis" } },
    };
    TournamentIni t[3];
    char why[160] = "";
    for (int i = 0; i < 3; i++) {
        CHECK(tournament_load(WANT[i].id, &t[i], why, sizeof why));
        CHECK(strcmp(t[i].name, WANT[i].name) == 0);
        CHECK_EQ_INT(t[i].order_fixed, WANT[i].fixed);
        CHECK_EQ_INT(t[i].races, WANT[i].races);
        for (int k = 0; k < WANT[i].races; k++) CHECK(strcmp(t[i].race[k].track, WANT[i].track[k]) == 0);
    }
    CHECK_EQ_INT(t[0].race[0].time, TOURNAMENT_DUSK);
    CHECK(t[0].race[1].reverse && t[0].race[2].mirror);
    CHECK_EQ_INT(t[0].race[3].weather, TOURNAMENT_FOG);
    CHECK(t[0].race[4].time == TOURNAMENT_DAY && t[0].race[4].weather == TOURNAMENT_CLEAR && !t[0].race[4].mirror && !t[0].race[4].reverse);
    for (int k = 0; k < 5; k++) CHECK(t[1].race[k].rally);
    for (int k = 0; k < 3; k++) CHECK_EQ_INT(t[2].race[k].time, TOURNAMENT_NIGHT);
}

/* BYTES-728: the '26 Series' class series, listed only with the Series shown (TNFS_SERIES): each class's tracks, hours, weather and cars, Lost Vegas in A */
static void test_the_class_series(void)
{
    static const struct {
        const char *id, *name;
        int cars, car[3], tracks;
        const char *track[4];
        int time[4], weather[4];
    } CLASS[] = {
        { "class-c-series", "Rising Sun Cup", 3, { 0, 1, 2 }, 2, { "city", "rusty" }, { TOURNAMENT_DUSK, TOURNAMENT_DAY }, { TOURNAMENT_CLEAR, TOURNAMENT_CLEAR } },
        { "class-b-series", "GT Cup", 3, { 3, 4, 5 }, 3, { "coastal", "autumn", "burnt" },
          { TOURNAMENT_DAY, TOURNAMENT_DAY, TOURNAMENT_DUSK }, { TOURNAMENT_CLEAR, TOURNAMENT_RAIN, TOURNAMENT_CLEAR } },
        { "class-a-series", "Exotics Cup", 2, { 6, 7 }, 4, { "alpine", "vertigo", "transtropolis", "vegas" },
          { TOURNAMENT_DAWN, TOURNAMENT_DAY, TOURNAMENT_DAY, TOURNAMENT_NIGHT }, { TOURNAMENT_CLEAR, TOURNAMENT_STORM, TOURNAMENT_CLEAR, TOURNAMENT_CLEAR } },
    };
    setenv("TNFS_SERIES", "1", 1);
    char ids[LIST][MOD_INI_ID_MAX + 1];
    CHECK_EQ_INT(tournament_list(ids, LIST), 6);
    for (int i = 0; i < 3; i++) {
        CHECK(strcmp(ids[3 + i], CLASS[i].id) == 0);
        CHECK(tournament_is_ours(CLASS[i].id));
        TournamentIni t;
        char why[160] = "";
        CHECK(tournament_load(CLASS[i].id, &t, why, sizeof why));
        CHECK(tournament_playable(&t, NULL, why, sizeof why));
        CHECK(strcmp(t.name, CLASS[i].name) == 0);
        CHECK_EQ_INT(t.races, CLASS[i].tracks);
        for (int r = 0; r < t.races; r++) {
            CHECK(strcmp(t.race[r].track, CLASS[i].track[r]) == 0);
            CHECK_EQ_INT(t.race[r].time, CLASS[i].time[r]);
            CHECK_EQ_INT(t.race[r].weather, CLASS[i].weather[r]);
        }
        for (int car = 0, at = 0; car < 8; car++) {
            const int in = at < CLASS[i].cars && CLASS[i].car[at] == car;
            CHECK_EQ_INT(tournament_car_eligible(&t, car), in);
            at += in;
        }
    }
    unsetenv("TNFS_SERIES");
}

static void test_the_players(void)
{
    write_file("tournaments/zeta.ini", "name=Zeta\nrace=city\n");
    write_file("tournaments/alfa.ini", "name=Alfa\nrace=coastal\n");
    write_file("tournaments/midnight-cup.ini", "name=Mine\nrace=city\n");   /* a name of the game's own */
    write_file("tournaments/broken.ini", "name=Broken\n");
    write_file("tournaments/Bad Name.ini", "name=Bad\nrace=city\n");
    char ids[LIST][MOD_INI_ID_MAX + 1];
    CHECK_EQ_INT(tournament_list(ids, LIST), 6);
    CHECK(strcmp(ids[3], "alfa") == 0 && strcmp(ids[4], "broken") == 0 && strcmp(ids[5], "zeta") == 0);
    CHECK_EQ_INT(tournament_list(ids, 2), 2);
    TournamentIni t;
    char why[160] = "";
    CHECK(tournament_load("alfa", &t, why, sizeof why) && strcmp(t.name, "Alfa") == 0);
    CHECK(tournament_load("midnight-cup", &t, why, sizeof why) && strcmp(t.name, "Mine") != 0);
    CHECK(!tournament_load("broken", &t, why, sizeof why) && why[0] != '\0');
    CHECK(!tournament_load("nothing", &t, why, sizeof why) && why[0] != '\0');
    CHECK(!tournament_load("../alfa", &t, why, sizeof why) && why[0] != '\0');
}

static void test_what_can_be_raced(void)
{
    CHECK(playable("name=A\nrace=city\nrace=rusty laps=4 mirror reverse rally\nrace=vegas laps=2\n", NULL));
    CHECK(!playable("name=A\nrace=nowhere\n", NULL));
    CHECK(!playable("name=A\nrace=hidden\n", NULL));
    CHECK(!playable("name=A\nrace=lunar\n", NULL));
    CHECK(!playable("name=A\nrace=city reverse\n", NULL));   /* a way round is a circuit's */
    CHECK(!playable("name=A\nrace=city laps=4\n", NULL));    /* and so are laps */
    CHECK(!playable("name=A\nrace=vegas mirror\n", NULL));   /* Lost Vegas takes neither */
    CHECK(!playable("name=A\nrace=vegas rally\n", NULL));
    CHECK(!playable("name=A\ncars=my-car,warrior-2\nrace=city\n", NULL));
    CHECK(playable("name=A\ncars=my-car,rx7\nrace=city\n", NULL));
}

static void test_in_an_edition(void)
{
    Edition e;
    char why[160] = "";
    const char *text = "name=E\ncars=rx7,supra\ntracks=city,rusty\n";
    CHECK(edition_parse((const uint8_t *)text, strlen(text), &e, why, sizeof why));
    CHECK(playable("name=A\nrace=city\nrace=rusty\n", &e));
    CHECK(!playable("name=A\nrace=city\nrace=alpine\n", &e));
    CHECK(playable("name=A\ncars=supra,nsx\nrace=city\n", &e));
    CHECK(!playable("name=A\ncars=nsx\nrace=city\n", &e));
}

static void test_the_cars_that_may_enter(void)
{
    const TournamentIni any = of("name=A\nrace=city\n"), two = of("name=A\ncars=rx7,warrior\nrace=city\n");
    for (int car = 0; car < 8; car++) CHECK(tournament_car_eligible(&any, car));
    CHECK(!tournament_car_eligible(&any, STOCK_CAR_WARRIOR));   /* only when named */
    CHECK(!tournament_car_eligible(&any, 9));
    CHECK(tournament_car_eligible(&two, 0) && tournament_car_eligible(&two, STOCK_CAR_WARRIOR));
    CHECK(!tournament_car_eligible(&two, 1));
}

/* a circuit's laps are the tournament's: its file's, else the original tournament's (6 on the short circuits, 8 on the rest), never the player's */
static void test_a_race_has_its_laps(void)
{
    static const struct {
        const char *text;
        int laps;
    } CASES[] = { { "name=A\nrace=rusty laps=3\n", 3 }, { "name=A\nrace=rusty\n", 8 }, { "name=A\nrace=autumn\n", 6 }, { "name=A\nrace=transtropolis\n", 6 },
                  { "name=A\nrace=vegas\n", 8 }, { "name=A\nrace=city\n", 0 } };
    for (int i = 0; i < 6; i++) {
        const TournamentIni t = of(CASES[i].text);
        CHECK_EQ_INT(tournament_race_laps(&t.race[0]), CASES[i].laps);
    }
}

/* the game's own tournaments say their laps on every circuit */
static void test_our_tournaments_write_their_laps(void)
{
    static const char *const OURS[] = { "circuit-masters", "dust-devil-rally", "midnight-cup" };
    for (int i = 0; i < 3; i++) {
        TournamentIni t;
        char why[96];
        CHECK(tournament_load(OURS[i], &t, why, sizeof why));
        for (int r = 0; r < t.races; r++)
            CHECK((t.race[r].laps != 0) == (stock_track_of_id(t.race[r].track) >= 3));
    }
}

int main(void)
{
    test_a_race_has_its_laps();
    test_our_tournaments_write_their_laps();
    snprintf(base, sizeof base, "%s/tnfs_tournament_file_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    snprintf(pref, sizeof pref, "%s/pref", base);
    mkdir(base, 0777);
    mkdir(pref, 0777);
    setenv("TNFS_PREF_DIR", pref, 1);
    test_the_games_own();
    test_the_games_own_races();
    test_the_class_series();
    test_the_players();
    test_what_can_be_raced();
    test_in_an_edition();
    test_the_cars_that_may_enter();
    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}
