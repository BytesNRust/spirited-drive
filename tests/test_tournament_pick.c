/* What Control Central offers under Tournament in Restomod (game/frontend/tournament_pick.h): the original's three classes, then the other
 * tournaments, and each entry's tracks and cars. */
#include "game/frontend/tournament_pick.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static TournamentIni of(const char *text)
{
    TournamentIni t;
    char why[160] = "";
    CHECK(tournament_ini_parse((const uint8_t *)text, strlen(text), &t, why, sizeof why));
    return t;
}

static int same(const int *a, int n, const int *want, int m)
{
    return n == m && memcmp(a, want, (size_t)m * sizeof *a) == 0;
}

static void test_the_classes(void)
{
    static const int of_track[] = { 2, 1, 0, 2, 1, 1, 0, 0, 0 };
    for (int track = 0; track < 9; track++) CHECK_EQ_INT(tournament_pick_class(track), of_track[track]);
    CHECK_EQ_INT(tournament_pick_class(9), -1);
    CHECK_EQ_INT(tournament_pick_class(-1), -1);
}

static void test_the_entries(void)
{
    TournamentEntry e[TOURNAMENT_ENTRIES];
    int n = tournament_pick_entries(e, TOURNAMENT_ENTRIES, 1, NULL);
    CHECK_EQ_INT(n, 6);
    CHECK(e[0].original && e[0].cls == 0 && e[1].original && e[1].cls == 1 && e[2].original && e[2].cls == 2);
    CHECK(!e[3].original && strcmp(e[3].id, "circuit-masters") == 0 && strcmp(e[5].id, "midnight-cup") == 0);
    n = tournament_pick_entries(e, TOURNAMENT_ENTRIES, 0, NULL);
    CHECK_EQ_INT(n, 3);
    CHECK(!e[0].original);
    CHECK_EQ_INT(tournament_pick_entries(e, 4, 1, NULL), 4);
    CHECK_EQ_INT(tournament_pick_step(6, 5, 1), 0);
    CHECK_EQ_INT(tournament_pick_step(6, 0, -1), 5);
}

static void test_the_tracks(void)
{
    const TournamentEntry a = { .original = 1, .cls = 0 }, c = { .original = 1, .cls = 2 }, own = { .id = "x" };
    int got[TOURNAMENT_ENTRY_TRACKS];
    static const int a_tracks[] = { 2, 6, 7 }, a_vegas[] = { 2, 6, 7, 8 }, c_tracks[] = { 0, 3 };
    CHECK(same(got, tournament_pick_tracks(&a, NULL, NULL, 0, got), a_tracks, 3));
    CHECK(same(got, tournament_pick_tracks(&a, NULL, NULL, 1, got), a_vegas, 4));
    CHECK(same(got, tournament_pick_tracks(&c, NULL, NULL, 1, got), c_tracks, 2));

    const TournamentIni free_order = of("name=A\nrace=rusty\nrace=city\nrace=burnt\n");
    const TournamentIni fixed = of("name=A\norder=fixed\nrace=rusty\nrace=city\nrace=burnt\n");
    TournamentProgress p = { .car = -1 };
    static const int all[] = { 3, 0, 5 }, left[] = { 3, 5 }, first[] = { 3 }, second[] = { 0 };
    CHECK(same(got, tournament_pick_tracks(&own, &free_order, &p, 0, got), all, 3));
    CHECK(same(got, tournament_pick_tracks(&own, &fixed, &p, 0, got), first, 1));
    p.done = 1;
    snprintf(p.track[0], sizeof p.track[0], "rusty");
    CHECK(same(got, tournament_pick_tracks(&own, &fixed, &p, 0, got), second, 1));
    snprintf(p.track[0], sizeof p.track[0], "city");
    CHECK(same(got, tournament_pick_tracks(&own, &free_order, &p, 0, got), left, 2));
    p.done = 3;
    CHECK(same(got, tournament_pick_tracks(&own, &free_order, &p, 0, got), all, 3));   /* over: all shown again */

    CHECK_EQ_INT(tournament_pick_fit_track(a_tracks, 3, 6), 6);
    CHECK_EQ_INT(tournament_pick_fit_track(a_tracks, 3, 3), 2);
    CHECK_EQ_INT(tournament_pick_track_step(a_tracks, 3, 7, 1), 2);
    CHECK_EQ_INT(tournament_pick_track_step(a_tracks, 3, 2, -1), 7);
    CHECK_EQ_INT(tournament_pick_track_step(a_tracks, 3, 0, 1), 2);
}

static void test_the_cars(void)
{
    const TournamentEntry a = { .original = 1, .cls = 0 }, b = { .original = 1, .cls = 1 }, own = { .id = "x" };
    CHECK_EQ_INT(tournament_pick_car(&a, NULL, NULL, NULL, 7, 1), 6);
    CHECK_EQ_INT(tournament_pick_car(&a, NULL, NULL, NULL, 0, 0), 6);
    CHECK_EQ_INT(tournament_pick_car(&b, NULL, NULL, NULL, 3, -1), 5);
    CHECK_EQ_INT(tournament_pick_car(&b, NULL, NULL, NULL, 4, 0), 4);

    const TournamentIni t = of("name=A\ncars=nsx,viper,warrior\nrace=city\n");
    TournamentProgress p = { .car = -1 };
    CHECK_EQ_INT(tournament_pick_car(&own, &t, &p, NULL, 0, 0), 1);
    CHECK_EQ_INT(tournament_pick_car(&own, &t, &p, NULL, 1, 1), 5);
    CHECK_EQ_INT(tournament_pick_car(&own, &t, &p, NULL, 5, 1), 11);
    CHECK_EQ_INT(tournament_pick_car(&own, &t, &p, NULL, 11, 1), 1);
    CHECK_EQ_INT(tournament_pick_car(&own, &t, &p, NULL, 1, -1), 11);

    Edition e;
    char why[160] = "";
    const char *text = "name=E\ncars=viper,rx7\ntracks=city\n";
    CHECK(edition_parse((const uint8_t *)text, strlen(text), &e, why, sizeof why));
    CHECK_EQ_INT(tournament_pick_car(&own, &t, &p, &e, 1, 0), 5);

    const TournamentIni locked = of("name=A\ncar_change=locked\nrace=city\nrace=rusty\n");
    p.done = 1, p.car = 4;
    CHECK_EQ_INT(tournament_pick_car(&own, &locked, &p, NULL, 0, 0), 4);
    CHECK_EQ_INT(tournament_pick_car(&own, &locked, &p, NULL, 4, 1), 4);
    p.done = 2;   /* over: free again */
    CHECK_EQ_INT(tournament_pick_car(&own, &locked, &p, NULL, 4, 1), 5);
}

static void test_the_cards(void)
{
    static TournamentCards c;
    int got[TOURNAMENT_ENTRY_TRACKS];
    tournament_cards_open(&c, NULL, 1);   /* coastal: class B */
    CHECK_EQ_INT(c.n, 6);
    CHECK(!tournament_cards_cup(&c));
    CHECK(strcmp(tournament_cards_name(&c), "Class B") == 0);
    CHECK_EQ_INT(tournament_cards_tracks(&c, 0, got), 3);
    CHECK_EQ_INT(tournament_cards_car(&c, NULL, 7, 0), 3);
    CHECK_EQ_INT(tournament_cards_ran(&c, 1), 0);
    CHECK(tournament_cards_race(&c, 1) == NULL);

    tournament_cards_step(&c, 1);
    tournament_cards_step(&c, 1);   /* the first tournament of ours */
    CHECK(tournament_cards_cup(&c));
    CHECK(strcmp(tournament_cards_name(&c), "Circuit Masters") == 0);
    CHECK_EQ_INT(tournament_cards_tracks(&c, 0, got), 1);   /* its order is fixed: the next race only */
    CHECK(tournament_cards_race(&c, 3) != NULL && strcmp(tournament_cards_race(&c, 3)->track, "rusty") == 0);
    CHECK(tournament_cards_race(&c, 0) == NULL);
    tournament_cards_open(&c, NULL, 1);   /* the same entry stays */
    CHECK(strcmp(tournament_cards_name(&c), "Circuit Masters") == 0);

    int16_t points[TOURNAMENT_RACERS] = { 20 };
    TournamentProgress p = c.progress;
    CHECK_EQ_INT(tournament_progress_race(&p, &c.ini, "rusty", 2, points), 0);
    CHECK(tournament_progress_save("circuit-masters", &p));
    tournament_cards_open(&c, NULL, 0);
    CHECK_EQ_INT(c.progress.done, 1);
    CHECK_EQ_INT(tournament_cards_ran(&c, 3), 1);
    CHECK_EQ_INT(tournament_cards_tracks(&c, 0, got), 1);
    CHECK_EQ_INT(got[0], 4);                     /* autumn, the file's second */
    tournament_cards_step(&c, -1);
    CHECK(strcmp(tournament_cards_name(&c), "Class C") == 0);
}

int main(void)
{
    char base[256], cmd[400];
    snprintf(base, sizeof base, "%s/tnfs_tournament_pick_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    mkdir(base, 0777);
    setenv("TNFS_PREF_DIR", base, 1);
    test_the_classes();
    test_the_entries();
    test_the_tracks();
    test_the_cars();
    test_the_cards();
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}
