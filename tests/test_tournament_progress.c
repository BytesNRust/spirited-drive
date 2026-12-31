/* A player's progress in a tournament (game/sys/tournament_progress.h) on a scratch player folder: the races run and each racer's points
 * add up, survive the file, and the last race leaves the best place; a fixed order gives the next race. */
#include "game/sys/series_game.h"
#include "game/sys/tournament_progress.h"
#include "test.h"
#include "game/platform/platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char base[256], pref[300];

static TournamentIni of(const char *text)
{
    TournamentIni t;
    char why[160] = "";
    CHECK(tournament_ini_parse((const uint8_t *)text, strlen(text), &t, why, sizeof why));
    return t;
}

static const int16_t SECOND[TOURNAMENT_RACERS] = { 15, 20, 12, 10, 8, 7, 6, 5 };
static const int16_t WON[TOURNAMENT_RACERS] = { 20, 15, 12, 10, 8, 7, 6, 5 };

static void test_a_tournament_run_and_kept(void)
{
    const TournamentIni t = of("name=A\nrace=city\nrace=rusty\n");
    TournamentProgress p = tournament_progress_load("a-cup");
    CHECK_EQ_INT(p.done, 0);
    CHECK_EQ_INT(p.car, -1);
    CHECK_EQ_INT(p.best, 0);
    CHECK_EQ_INT(tournament_progress_next(&p, &t), -1);   /* free order */
    CHECK_EQ_INT(tournament_progress_race(&p, &t, "rusty", 2, SECOND), 0);
    CHECK_EQ_INT(p.done, 1);
    CHECK_EQ_INT(p.car, 2);
    CHECK_EQ_INT(tournament_progress_place(&p), 2);
    CHECK_EQ_INT(tournament_progress_race(&p, &t, "rusty", 3, WON), 0);    /* run already */
    CHECK_EQ_INT(tournament_progress_race(&p, &t, "alpine", 3, WON), 0);   /* not of it */
    CHECK_EQ_INT(p.points[0], 15);
    CHECK(tournament_progress_save("a-cup", &p));
    TournamentProgress back = tournament_progress_load("a-cup");
    CHECK(memcmp(&p, &back, sizeof p) == 0);
    CHECK(tournament_progress_ran(&back, "rusty") && !tournament_progress_ran(&back, "city"));
    CHECK_EQ_INT(tournament_progress_race(&back, &t, "city", 5, WON), 1);
    CHECK_EQ_INT(back.car, 2);   /* the first race's */
    CHECK_EQ_INT(back.points[0], 35);
    CHECK_EQ_INT(back.points[1], 35);
    CHECK_EQ_INT(back.best, 1);   /* level on points is first, as the original's champion */
    tournament_progress_restart(&back);
    CHECK_EQ_INT(back.done, 0);
    CHECK_EQ_INT(back.points[0], 0);
    CHECK_EQ_INT(back.car, -1);
    CHECK_EQ_INT(back.best, 1);
    CHECK_EQ_INT(tournament_progress_race(&back, &t, "city", 0, SECOND), 0);
    CHECK_EQ_INT(tournament_progress_race(&back, &t, "rusty", 0, SECOND), 1);
    CHECK_EQ_INT(back.best, 1);   /* a worse finish does not lose it */
}

static void test_the_fixed_order(void)
{
    const TournamentIni t = of("name=A\norder=fixed\nrace=city\nrace=rusty\n");
    TournamentProgress p = tournament_progress_load("fixed-cup");
    CHECK_EQ_INT(tournament_progress_next(&p, &t), 0);
    CHECK_EQ_INT(tournament_progress_race(&p, &t, "rusty", 0, WON), 0);   /* not its turn */
    CHECK_EQ_INT(p.done, 0);
    CHECK_EQ_INT(tournament_progress_race(&p, &t, "city", 0, WON), 0);
    CHECK_EQ_INT(tournament_progress_next(&p, &t), 1);
}

static void test_a_bad_file_is_a_start(void)
{
    char path[700];
    static const char *const bad[] = { "points=1,2\n", "done=City\n", "car=warp\n", "best=9\n", "junk\n",
                                       "points=1,2,3,4,5,6,7,8,9\n", "points=1,2,3,4,5,6,7,99999999\n" };
    CHECK(tournament_progress_save("bad-cup", &(TournamentProgress){ .car = -1 }));
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        snprintf(path, sizeof path, "%s/tournaments/progress/bad-cup.ini", pref);
        FILE *f = fopen(path, "wb");
        CHECK(f != NULL);
        if (f != NULL) {
            fputs(bad[i], f);
            fclose(f);
        }
        const TournamentProgress p = tournament_progress_load("bad-cup");
        CHECK(p.done == 0 && p.car == -1 && p.best == 0 && p.points[0] == 0);
    }
    CHECK(!tournament_progress_save("../out", &(TournamentProgress){ .car = -1 }));
}

/* BYTES-728: a saved '26 Series game holds every series' progress; loading it puts them all as they were, the rest at a start */
static void test_a_saved_series_game(void)
{
    static const char *const IDS[] = { "one-cup", "two-cup", "three-cup" };
    const TournamentIni t = of("name=A\nrace=city\nrace=rusty\n");
    for (int i = 0; i < 3; i++) { TournamentProgress p = tournament_progress_load(IDS[i]); tournament_progress_restart(&p); p.best = 0; CHECK(tournament_progress_save(IDS[i], &p)); }
    CHECK_EQ_INT(series_game_save("NONE.SER", IDS, 3), 0);   /* nothing in play: nothing saved */
    CHECK(!series_game_in_play(IDS, 3));
    TournamentProgress one = tournament_progress_load("one-cup"), two = one;
    CHECK_EQ_INT(tournament_progress_race(&one, &t, "rusty", 2, SECOND), 0);
    CHECK_EQ_INT(tournament_progress_race(&two, &t, "rusty", 3, WON), 0);
    CHECK_EQ_INT(tournament_progress_race(&two, &t, "city", 3, WON), 1);
    CHECK(tournament_progress_save("one-cup", &one) && tournament_progress_save("two-cup", &two));
    CHECK(series_game_in_play(IDS, 3));
    CHECK_EQ_INT(series_game_save("MINE.SER", IDS, 3), 1);
    int series = -1, finished = -1;
    CHECK(series_game_summary("MINE.SER", &series, &finished));
    CHECK_EQ_INT(series, 2);
    CHECK_EQ_INT(finished, 1);
    TournamentProgress three = tournament_progress_load("three-cup"), gone = three;
    CHECK_EQ_INT(tournament_progress_race(&three, &t, "city", 1, WON), 0);
    tournament_progress_restart(&gone);
    CHECK(tournament_progress_save("three-cup", &three) && tournament_progress_save("one-cup", &gone));
    CHECK_EQ_INT(series_game_load("MINE.SER", IDS, 3), 1);
    TournamentProgress back = tournament_progress_load("one-cup");
    CHECK(memcmp(&back, &one, sizeof back) == 0);
    back = tournament_progress_load("two-cup");
    CHECK(memcmp(&back, &two, sizeof back) == 0);
    back = tournament_progress_load("three-cup");   /* not in the save: at a start */
    CHECK_EQ_INT(back.done, 0);
    CHECK_EQ_INT(back.car, -1);
    /* a file that is not one changes nothing */
    CHECK(platform_write_user_file("BAD.SER", (const uint8_t *)"[one-cup]\ndone=\npoints=x\n", 25));
    CHECK_EQ_INT(series_game_load("BAD.SER", IDS, 3), 0);
    CHECK_EQ_INT(series_game_load("ABSENT.SER", IDS, 3), 0);
    back = tournament_progress_load("one-cup");
    CHECK(memcmp(&back, &one, sizeof back) == 0);
}

int main(void)
{
    snprintf(base, sizeof base, "%s/tnfs_tournament_progress_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    snprintf(pref, sizeof pref, "%s/pref", base);
    mkdir(base, 0777);
    mkdir(pref, 0777);
    setenv("TNFS_PREF_DIR", pref, 1);
    test_a_tournament_run_and_kept();
    test_a_saved_series_game();
    test_the_fixed_order();
    test_a_bad_file_is_a_start();
    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}
