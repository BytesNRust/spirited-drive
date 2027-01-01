/* What Control Central offers under Tournament in Restomod (game/frontend/tournament_pick.h): the original's three classes, then the other
 * tournaments, and each entry's tracks and cars. */
#include "game/frontend/tournament_pick.h"
#include "game/sys/tournament_store.h"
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

static Edition edition_of(const char *tournaments, const char *cars)
{
    Edition e;
    char why[160] = "", text[1024];
    snprintf(text, sizeof text, "name=E\ncars=%s\ntracks=city,coastal,alpine,rusty,autumn,burnt,vertigo,transtropolis\n%s", cars, tournaments);
    CHECK(edition_parse((const uint8_t *)text, strlen(text), &e, why, sizeof why));
    return e;
}

/* BYTES-486: an edition that names its tournaments offers those and no other; the original's classes each by itself, in a stock edition */
static void test_an_editions_tournaments(void)
{
    static const char STOCK[] = "rx7,nsx,supra,911,zr1,viper,512tr,diablo";
    TournamentEntry e[TOURNAMENT_ENTRIES];

    Edition plain = edition_of("", STOCK);
    CHECK_EQ_INT(tournament_pick_entries(e, TOURNAMENT_ENTRIES, 1, &plain), 6);   /* no key: all, as before */
    CHECK(tournament_pick_closed_why(&plain) == NULL && tournament_pick_load_why(&plain) == NULL);

    Edition some = edition_of("tournaments=midnight-cup,original.c,original.a,gone\n", STOCK);
    int n = tournament_pick_entries(e, TOURNAMENT_ENTRIES, 1, &some);
    CHECK_EQ_INT(n, 3);
    CHECK(e[0].original && e[0].cls == 0 && e[1].original && e[1].cls == 2 && !e[2].original && strcmp(e[2].id, "midnight-cup") == 0);
    CHECK(tournament_pick_closed_why(&some) == NULL && tournament_pick_load_why(&some) == NULL);

    Edition none = edition_of("tournaments=\n", STOCK);
    CHECK_EQ_INT(tournament_pick_entries(e, TOURNAMENT_ENTRIES, 1, &none), 0);
    CHECK(tournament_pick_closed_why(&none) != NULL && tournament_pick_load_why(&none) != NULL);

    /* not stock: the named tournaments it can run, never the original's (its saved game cannot be loaded either) */
    Edition mine = edition_of("tournaments=original.a,midnight-cup\n", "rx7,nsx,supra,911,zr1,viper,512tr,diablo,my-car");
    n = tournament_pick_entries(e, TOURNAMENT_ENTRIES, 1, &mine);
    CHECK_EQ_INT(n, 1);
    CHECK(!e[0].original && strcmp(e[0].id, "midnight-cup") == 0);
    CHECK(tournament_pick_closed_why(&mine) == NULL);
    CHECK(tournament_pick_load_why(&mine) != NULL);
    Edition mine_plain = edition_of("", "rx7,my-car");
    CHECK(tournament_pick_closed_why(&mine_plain) != NULL);   /* no key: closed, as before */

    static TournamentCards c;
    c = (TournamentCards){ 0 };
    tournament_cards_open(&c, &some, 1);   /* coastal is class B, not offered: the first entry */
    CHECK_EQ_INT(c.n, 3);
    CHECK(strcmp(tournament_cards_name(&c), "Class A") == 0);
    c = (TournamentCards){ 0 };
    tournament_cards_open(&c, &some, 0);   /* city is class C */
    CHECK(strcmp(tournament_cards_name(&c), "Class C") == 0);
    c = (TournamentCards){ 0 };
    tournament_cards_open(&c, NULL, -1);
    CHECK(strcmp(tournament_cards_name(&c), "Class A") == 0);
}

/* a tournament under way with its car kept, in an edition without that car, is not offered; its progress stays */
static void test_a_locked_car_the_edition_lacks(void)
{
    const TournamentIni t = of("name=Kept\ncar_change=locked\nrace=city\nrace=rusty\n");
    char why[160] = "";
    CHECK(tournament_store_save("kept", &t, why, sizeof why));
    TournamentProgress p = { .car = -1 };
    p.done = 1, p.car = 0;   /* rx7 */
    snprintf(p.track[0], sizeof p.track[0], "city");
    CHECK(tournament_progress_save("kept", &p));
    TournamentEntry e[TOURNAMENT_ENTRIES];
    Edition without = edition_of("tournaments=kept\n", "nsx,supra,911,zr1,viper,512tr,diablo");
    CHECK_EQ_INT(tournament_pick_entries(e, TOURNAMENT_ENTRIES, 1, &without), 0);
    CHECK_EQ_INT(tournament_progress_load("kept").done, 1);
    Edition with = edition_of("tournaments=kept\n", "rx7,nsx");
    CHECK_EQ_INT(tournament_pick_entries(e, TOURNAMENT_ENTRIES, 1, &with), 1);
    CHECK(tournament_store_delete("kept", why, sizeof why));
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
    static const int all[] = { 3, 0, 5 }, first[] = { 3 };
    CHECK(same(got, tournament_pick_tracks(&own, &free_order, &p, 0, got), all, 3));
    CHECK(same(got, tournament_pick_tracks(&own, &fixed, &p, 0, got), first, 1));
    p.done = 1;
    snprintf(p.track[0], sizeof p.track[0], "rusty");
    static const int run_next[] = { 3, 0 };
    CHECK(same(got, tournament_pick_tracks(&own, &fixed, &p, 0, got), run_next, 2));   /* the run one stays in the list, then the next */
    snprintf(p.track[0], sizeof p.track[0], "city");
    CHECK(same(got, tournament_pick_tracks(&own, &free_order, &p, 0, got), all, 3));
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
    CHECK_EQ_INT(tournament_cards_tracks(&c, 0, got), 2);
    CHECK_EQ_INT(got[0], 3);                     /* rusty, run and still listed */
    CHECK_EQ_INT(got[1], 4);                     /* autumn, the file's second */
    tournament_cards_step(&c, -1);
    CHECK(strcmp(tournament_cards_name(&c), "Class C") == 0);
}

/* the question's last title and labels, and the answer it gets: 0 the left, 1 the right, -1 left alone */
static struct { int asked, answer, start; char title[96], left[16], right[16]; } question;
static int ask(void *ctx, const char *title, const char *left, const char *right, int start)
{
    (void)ctx;
    question.asked++, question.start = start;
    snprintf(question.title, sizeof question.title, "%s", title);
    snprintf(question.left, sizeof question.left, "%s", left);
    snprintf(question.right, sizeof question.right, "%s", right);
    return question.answer;
}

static void saved(int done, int best)
{
    static const char *const TRACKS[] = { "rusty", "autumn" };
    TournamentProgress p = { .done = done, .car = done > 0 ? 2 : -1, .best = best };
    for (int i = 0; i < done && i < 2; i++) snprintf(p.track[i], sizeof p.track[i], "%s", TRACKS[i]);
    CHECK(tournament_progress_save("circuit-masters", &p));
}

/* a fresh game's cards on Circuit Masters */
static void fresh_cards(TournamentCards *c)
{
    memset(c, 0, sizeof *c);
    tournament_cards_open(c, NULL, 2);   /* a class A track */
    for (int i = 0; i < 3; i++) tournament_cards_step(c, 1);
    CHECK(strcmp(tournament_cards_id(c), "circuit-masters") == 0);
}

/* the card's foot: the best place ever, and the race a tournament in progress is at */
static void test_the_marks(void)
{
    static TournamentCards c;
    char best[TOURNAMENT_MARK_MAX], race[TOURNAMENT_MARK_MAX], want[TOURNAMENT_MARK_MAX];
    saved(0, 0);
    fresh_cards(&c);
    tournament_cards_marks(&c, best, race);
    CHECK(best[0] == '\0' && race[0] == '\0');   /* never entered: nothing */
    saved(2, 0);
    fresh_cards(&c);
    tournament_cards_marks(&c, best, race);
    snprintf(want, sizeof want, "Race 3 of %d", c.ini.races);
    CHECK(best[0] == '\0' && strcmp(race, want) == 0);
    static const char *const PLACES[] = { "Best: 1st", "Best: 2nd", "Best: 3rd", "Best: 4th", "Best: 8th" };
    static const int BEST[] = { 1, 2, 3, 4, 8 };
    for (int i = 0; i < 5; i++) {
        c.progress.best = BEST[i];
        tournament_cards_marks(&c, best, race);
        CHECK(strcmp(best, PLACES[i]) == 0);
    }
    c.progress.done = c.ini.races;
    tournament_cards_marks(&c, best, race);
    CHECK(strcmp(best, "Best: 8th") == 0 && race[0] == '\0');   /* over: its best alone */
    tournament_cards_step(&c, -1);
    tournament_cards_marks(&c, best, race);
    CHECK(best[0] == '\0' && race[0] == '\0');   /* a class of the original's */
}

/* RACE on a tournament: one in progress asks once whether it goes on or starts again; one over asks before it starts again */
static void test_entering(void)
{
    static TournamentCards c;
    memset(&question, 0, sizeof question);
    saved(0, 0);
    fresh_cards(&c);
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 1);
    CHECK_EQ_INT(question.asked, 0);   /* its first race asks nothing */
    c.progress.done = 1;
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 1);
    CHECK_EQ_INT(question.asked, 0);   /* nor its next, in the same visit */

    saved(2, 3);
    fresh_cards(&c);
    question.answer = -1;
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 0);   /* left alone: no race, nothing lost */
    CHECK_EQ_INT(question.asked, 1);
    CHECK(strcmp(question.title, "Tournament in progress:\nrace 3 of 5") == 0 && strcmp(question.left, "Continue") == 0 && strcmp(question.right, "Start again") == 0);
    CHECK_EQ_INT(question.start, 0);
    CHECK_EQ_INT(c.progress.done, 2);
    question.answer = 0;
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 1);
    CHECK_EQ_INT(question.asked, 2);   /* a question left alone is asked again */
    CHECK_EQ_INT(c.progress.done, 2);
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 1);
    CHECK_EQ_INT(question.asked, 2);   /* an answer lasts the visit */
    tournament_cards_step(&c, 1);
    tournament_cards_step(&c, -1);
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 1);
    CHECK_EQ_INT(question.asked, 2);   /* other cards looked at: the answer stands */
    fresh_cards(&c);                   /* the game started again */
    question.answer = 1;
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 0);   /* started again: back on the card, its first race and the cars to choose from */
    CHECK_EQ_INT(question.asked, 3);   /* the card come back to asks again */
    CHECK_EQ_INT(c.progress.done, 0);
    CHECK_EQ_INT(c.progress.best, 3);
    CHECK_EQ_INT(tournament_progress_load("circuit-masters").done, 0);   /* saved at once */
    CHECK_EQ_INT(tournament_progress_load("circuit-masters").best, 3);

    fresh_cards(&c);
    c.progress.done = c.ini.races;
    question.answer = 1;   /* No */
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 0);
    CHECK_EQ_INT(question.asked, 4);
    CHECK(strcmp(question.left, "Yes") == 0 && strcmp(question.right, "No") == 0);
    CHECK_EQ_INT(question.start, 1);
    CHECK_EQ_INT(c.progress.done, c.ini.races);
    question.answer = -1;
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 0);
    CHECK_EQ_INT(c.progress.done, c.ini.races);
    question.answer = 0;
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 0);
    CHECK_EQ_INT(question.asked, 6);
    CHECK_EQ_INT(c.progress.done, 0);
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 1);   /* its first race asks nothing */
    CHECK_EQ_INT(question.asked, 6);

    while (tournament_cards_cup(&c)) tournament_cards_step(&c, -1);
    CHECK_EQ_INT(tournament_cards_enter(&c, ask, NULL), 1);   /* a class of the original's asks nothing here */
    CHECK_EQ_INT(question.asked, 6);
    saved(0, 0);
}

/* the time and weather of a race: the file's; the player's choice, for that race alone, when the file leaves them free */
static void test_the_conditions(void)
{
    static TournamentCards c;
    int time = -1, weather = -1;
    tournament_cards_open(&c, NULL, 2);
    for (int i = 0; i < 3; i++) tournament_cards_step(&c, 1);   /* class A, then the first tournament of ours: Rusty at dusk */
    CHECK(strcmp(tournament_cards_name(&c), "Circuit Masters") == 0);
    CHECK_EQ_INT(tournament_cards_conditions(&c, 0, &time, &weather), 0);
    CHECK_EQ_INT(tournament_cards_conditions(&c, 3, &time, &weather), 1);
    CHECK(time == TOURNAMENT_DUSK && weather == TOURNAMENT_CLEAR);
    tournament_cards_choose(&c, 3, TOURNAMENT_NIGHT, TOURNAMENT_STORM);   /* fixed: nothing */
    CHECK_EQ_INT(tournament_cards_conditions(&c, 3, &time, &weather), 1);
    CHECK(time == TOURNAMENT_DUSK && weather == TOURNAMENT_CLEAR);
    c.ini.conditions_free = 1;
    tournament_cards_choose(&c, 3, TOURNAMENT_NIGHT, TOURNAMENT_STORM);
    CHECK_EQ_INT(tournament_cards_conditions(&c, 3, &time, &weather), 1);
    CHECK(time == TOURNAMENT_NIGHT && weather == TOURNAMENT_STORM);
    CHECK_EQ_INT(tournament_cards_conditions(&c, 4, &time, &weather), 1);   /* Autumn keeps its own */
    CHECK(time == TOURNAMENT_DAY && weather == TOURNAMENT_CLEAR);
}

/* a tournament with a race that is not clear by day runs under the light effects, whatever the player's setting */
static void test_which_need_the_light(void)
{
    static TournamentCards c;
    tournament_cards_open(&c, NULL, 2);
    CHECK_EQ_INT(tournament_cards_needs_light(&c), 0);   /* a class of the original's */
    for (int i = 0; i < 3; i++) tournament_cards_step(&c, 1);   /* Circuit Masters: Rusty at dusk */
    CHECK_EQ_INT(tournament_cards_needs_light(&c), 1);
    for (int i = 0; i < c.ini.races; i++) c.ini.race[i].time = TOURNAMENT_DAY, c.ini.race[i].weather = TOURNAMENT_CLEAR;
    CHECK_EQ_INT(tournament_cards_needs_light(&c), 0);
    c.ini.race[c.ini.races - 1].weather = TOURNAMENT_FOG;   /* any of them */
    CHECK_EQ_INT(tournament_cards_needs_light(&c), 1);
    c.ini.race[c.ini.races - 1].weather = TOURNAMENT_CLEAR, c.ini.race[0].time = TOURNAMENT_NIGHT;
    CHECK_EQ_INT(tournament_cards_needs_light(&c), 1);
}

/* BYTES-728: '96 Tournament offers the original's classes alone and '26 Series the port's tournaments alone */
static void test_the_two_stops(void)
{
    static TournamentCards c;
    c = (TournamentCards){ .kind = TOURNAMENT_CARDS_CLASSES };
    tournament_cards_open(&c, NULL, 1);
    CHECK_EQ_INT(c.n, 3);
    CHECK(!tournament_cards_cup(&c));
    CHECK(strcmp(tournament_cards_name(&c), "Class B") == 0);
    c.kind = TOURNAMENT_CARDS_CUPS;
    tournament_cards_open(&c, NULL, 1);
    CHECK_EQ_INT(c.n, 3);
    CHECK(tournament_cards_cup(&c));
    CHECK(strcmp(tournament_cards_name(&c), "Circuit Masters") == 0);
}

static void to_card(TournamentCards *c, const char *id)
{
    for (int i = 0; i < c->n && strcmp(c->entry[c->at].id, id) != 0; i++) tournament_cards_step(c, 1);
    CHECK(strcmp(c->entry[c->at].id, id) == 0);
}

/* BYTES-728: a series that does not take the player's car shows its first; the player's comes back on a card that takes it */
static void test_the_players_own_car(void)
{
    static TournamentCards c;
    setenv("TNFS_SERIES", "1", 1);
    c = (TournamentCards){ .kind = TOURNAMENT_CARDS_CUPS };
    tournament_cards_open(&c, NULL, 1);
    to_card(&c, "class-b-series");                          /* 911, zr1, viper */
    int car = tournament_cards_car(&c, NULL, 0, 0);          /* in an RX-7 */
    CHECK(car != 0);
    car = tournament_cards_car(&c, NULL, car, 1);            /* another of the series' cars picked */
    CHECK_EQ_INT(tournament_cards_car(&c, NULL, car, 0), car);   /* kept, as after a race */
    to_card(&c, "circuit-masters");                          /* any car */
    CHECK_EQ_INT(tournament_cards_car(&c, NULL, car, 0), 0);
    CHECK_EQ_INT(tournament_cards_own_car(&c), -1);

    to_card(&c, "class-b-series");
    car = tournament_cards_car(&c, NULL, 0, 0);
    CHECK_EQ_INT(tournament_cards_own_car(&c), 0);           /* what leaving the series gives back */
    CHECK_EQ_INT(tournament_cards_own_car(&c), -1);          /* once */
    unsetenv("TNFS_SERIES");
}

/* right from 0: 1, 2, '96, '26, 0; left from 0 the same backwards */
static void test_the_series_stop(void)
{
    int series = 0, type = 3;
    CHECK_EQ_INT(tournament_series_step(&series, type, 1), 1);   /* right from '96: '26, the type stays */
    CHECK_EQ_INT(series, 1);
    CHECK_EQ_INT(tournament_series_step(&series, type, 1), 0);   /* right from '26: the exe's step on, and no series left */
    CHECK_EQ_INT(series, 0);
    tournament_series_landed(&series, 0, 3, 0);                  /* left from 0 comes to 3: '26 first */
    CHECK_EQ_INT(series, 1);
    CHECK_EQ_INT(tournament_series_step(&series, type, 0), 1);   /* left again: '96 */
    CHECK_EQ_INT(series, 0);
    CHECK_EQ_INT(tournament_series_step(&series, type, 0), 0);   /* left from '96: the exe's step */
    tournament_series_landed(&series, 2, 3, 1);                  /* right from single race comes to '96 */
    CHECK_EQ_INT(series, 0);
    tournament_series_landed(&series, 0, 1, 0);
    CHECK_EQ_INT(series, 0);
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
    test_the_conditions();
    test_which_need_the_light();
    test_the_two_stops();
    test_the_series_stop();
    test_the_players_own_car();
    test_the_marks();
    test_entering();
    test_the_cars();
    test_the_cards();
    test_an_editions_tournaments();
    test_a_locked_car_the_edition_lacks();
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}
