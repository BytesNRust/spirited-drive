/* The Manager's Tournaments page without its drawing (launcher/tournaments_model.h), on a scratch player folder (TNFS_PREF_DIR): the
 * game's own are listed and locked; New, Duplicate, Rename and Delete; cars, races and their conditions saved at once; what the game
 * could not race is refused and nothing changes. */
#include "formats/card_art.h"
#include "formats/png.h"
#include "formats/stock_content.h"
#include "game/sys/port_profile.h"
#include "game/sys/tournament_file.h"
#include "launcher/tournaments_model.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char base[256], pref[300];
static TournamentsModel m;

static TournamentIni saved(void)
{
    TournamentIni t;
    char why[160];
    CHECK(tournament_load(m.list[m.selected].id, &t, why, sizeof why));
    return t;
}

static int track(const char *id) { return stock_track_of_id(id); }

static void test_ours_are_listed_and_locked(void)
{
    tournaments_model_load(&m);
    CHECK_EQ_INT(m.count, 3);
    CHECK_EQ_INT(m.selected, 0);
    CHECK(strcmp(m.list[0].name, "Circuit Masters") == 0);
    CHECK(m.list[0].ours);
    CHECK_EQ_INT(m.tournament.races, 5);
    CHECK_EQ_INT(tournaments_model_race_of(&m, track("rusty")), 0);
    CHECK_EQ_INT(tournaments_model_race_of(&m, track("city")), -1);
    CHECK_EQ_INT(tournaments_model_car_on(&m, 0), 1);
    CHECK_EQ_INT(tournaments_model_car_on(&m, STOCK_CAR_WARRIOR), 0);
    CHECK_EQ_INT(tournaments_model_car(&m, 0), 0);
    CHECK_EQ_INT(tournaments_model_track(&m, track("city")), 0);
    CHECK_EQ_INT(tournaments_model_rule(&m, TOURNAMENTS_CONDITIONS), 0);
    CHECK_EQ_INT(tournaments_model_rename(&m, "Mine"), 0);
    CHECK_EQ_INT(tournaments_model_delete(&m), 0);
    CHECK(m.why[0] != '\0');
}

static void test_new_duplicate_rename_delete(void)
{
    CHECK_EQ_INT(tournaments_model_new(&m), 1);
    CHECK_EQ_INT(m.count, 4);
    CHECK(strcmp(m.list[m.selected].name, "Tournament") == 0);
    CHECK(!m.list[m.selected].ours);
    CHECK_EQ_INT(saved().races, 1);
    CHECK_EQ_INT(tournaments_model_new(&m), 1);
    CHECK(strcmp(m.list[m.selected].name, "Tournament 2") == 0);
    CHECK_EQ_INT(tournaments_model_rename(&m, "Europa"), 1);
    CHECK(strcmp(saved().name, "Europa") == 0);
    CHECK_EQ_INT(tournaments_model_rename(&m, ""), 0);
    CHECK(strcmp(saved().name, "Europa") == 0);
    CHECK_EQ_INT(tournaments_model_rename(&m, "A\ncars=rx7"), 0);   /* never a line of its own in the file */
    CHECK_EQ_INT(saved().cars, 0);
    CHECK_EQ_INT(tournaments_model_delete(&m), 1);
    CHECK_EQ_INT(m.count, 4);
    CHECK_EQ_INT(m.selected, 0);
    tournaments_model_select(&m, 0);
    CHECK_EQ_INT(tournaments_model_duplicate(&m), 1);   /* the player's copy of one of ours */
    CHECK(!m.list[m.selected].ours);
    CHECK(strcmp(m.list[m.selected].name, "Circuit Masters 2") == 0);
    CHECK_EQ_INT(saved().races, 5);
    CHECK_EQ_INT(saved().order_fixed, 1);
}

/* on the copy of Circuit Masters */
static void test_cars_races_and_rules(void)
{
    CHECK_EQ_INT(tournaments_model_car(&m, 0), 1);
    CHECK_EQ_INT(saved().cars, 7);
    CHECK_EQ_INT(tournaments_model_car_on(&m, 0), 0);
    CHECK_EQ_INT(tournaments_model_car(&m, 0), 1);
    CHECK_EQ_INT(saved().cars, 0);   /* the eight again: any car */
    for (int car = 0; car < 7; car++) CHECK_EQ_INT(tournaments_model_car(&m, car), 1);
    CHECK_EQ_INT(tournaments_model_car(&m, 7), 0);   /* the last one stays */
    CHECK_EQ_INT(saved().cars, 1);

    CHECK_EQ_INT(tournaments_model_track(&m, track("city")), 1);
    CHECK_EQ_INT(saved().races, 6);
    CHECK_EQ_INT(tournaments_model_race_of(&m, track("city")), 5);
    CHECK_EQ_INT(tournaments_model_move(&m, 5, -1), 1);
    CHECK_EQ_INT(tournaments_model_race_of(&m, track("city")), 4);
    CHECK_EQ_INT(tournaments_model_move(&m, 0, -1), 0);
    CHECK_EQ_INT(tournaments_model_time(&m, 4, -1), 1);
    CHECK_EQ_INT(saved().race[4].time, TOURNAMENT_NIGHT);
    CHECK_EQ_INT(tournaments_model_weather(&m, 4, 1), 1);
    CHECK_EQ_INT(saved().race[4].weather, TOURNAMENT_FOG);
    CHECK_EQ_INT(tournaments_model_laps(&m, 4, 1), 0);       /* point to point: no laps */
    CHECK_EQ_INT(tournaments_model_variant(&m, 4, TOURNAMENTS_REVERSE), 0);
    CHECK(m.why[0] != '\0');
    CHECK_EQ_INT(saved().race[4].laps + saved().race[4].reverse, 0);
    CHECK_EQ_INT(tournaments_model_laps(&m, 0, -1), 1);
    CHECK_EQ_INT(saved().race[0].laps, 7);
    CHECK_EQ_INT(tournaments_model_variant(&m, 0, TOURNAMENTS_MIRROR), 1);
    CHECK_EQ_INT(saved().race[0].mirror, 1);
    CHECK_EQ_INT(tournaments_model_rule(&m, TOURNAMENTS_CONDITIONS), 1);
    CHECK_EQ_INT(tournaments_model_rule(&m, TOURNAMENTS_CAR_CHANGE), 1);
    CHECK_EQ_INT(tournaments_model_rule(&m, TOURNAMENTS_ORDER), 1);
    CHECK_EQ_INT(saved().conditions_free, 1);
    CHECK_EQ_INT(saved().car_locked, 1);
    CHECK_EQ_INT(saved().order_fixed, 0);
    while (m.tournament.races > 1) CHECK_EQ_INT(tournaments_model_track(&m, track(m.tournament.race[0].track)), 1);
    CHECK_EQ_INT(tournaments_model_track(&m, track(m.tournament.race[0].track)), 0);   /* the last race stays */
    CHECK_EQ_INT(saved().races, 1);
}

/* the shown tournament's picture: its size, and *colour its first texel's red; 0 when it has none */
static size_t picture_of(int *colour)
{
    size_t size = 0;
    uint8_t *const png = tournaments_model_picture(&m, &size);
    PngImage img;
    if (png == NULL) return 0;
    CHECK(png_read(png, size, &img) == PNG_OK && img.width == CARD_ART_W && img.height == CARD_ART_H && !img.indexed);
    if (colour != NULL) *colour = img.pixels[0];
    png_free(img.pixels);
    free(png);
    return size;
}

static void test_picture(void)
{
    static uint8_t rgba[CARD_ART_W * CARD_ART_H * 4];
    int colour = 0;
    memset(rgba, 200, sizeof rgba);
    tournaments_model_select(&m, 0);   /* one of ours: its shipped picture, never changed */
    CHECK(picture_of(NULL) > 0);
    CHECK_EQ_INT(tournaments_model_has_picture(&m), 0);
    CHECK_EQ_INT(tournaments_model_set_picture(&m, rgba), 0);
    CHECK_EQ_INT(tournaments_model_default_picture(&m), 0);
    CHECK(m.why[0] != '\0');
    CHECK_EQ_INT(tournaments_model_duplicate(&m), 1);   /* the copy starts with that picture */
    CHECK_EQ_INT(tournaments_model_has_picture(&m), 1);
    CHECK(picture_of(NULL) > 0);
    const int before = m.revision;
    CHECK_EQ_INT(tournaments_model_set_picture(&m, rgba), 1);
    CHECK(m.revision > before);
    CHECK(picture_of(&colour) > 0);
    CHECK_EQ_INT(colour, 200);
    CHECK_EQ_INT(tournaments_model_duplicate(&m), 1);   /* and a copy of the player's */
    colour = 0;
    CHECK(picture_of(&colour) > 0);
    CHECK_EQ_INT(colour, 200);
    CHECK_EQ_INT(tournaments_model_default_picture(&m), 1);
    CHECK_EQ_INT(tournaments_model_has_picture(&m), 0);
    CHECK(picture_of(NULL) == 0);
    CHECK_EQ_INT(tournaments_model_delete(&m), 1);
}

/* port (BYTES-685): the player's tournament made into a mod; the game's own are not */
static void test_a_tournament_is_made_into_a_mod(void)
{
    tournaments_model_load(&m);
    tournaments_model_select(&m, 0);
    CHECK_EQ_INT(tournaments_model_export(&m, "mine", "1.0", ""), 0);
    CHECK(m.why[0] != '\0' && m.made[0] == '\0');
    CHECK_EQ_INT(tournaments_model_new(&m), 1);
    CHECK_EQ_INT(tournaments_model_export(&m, "mine", "1.0", ""), 1);
    CHECK(strcmp(m.made, "exports/mine-1.0.zip") == 0);
}

int main(void)
{
    snprintf(base, sizeof base, "%s/tnfs_tournaments_model_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    snprintf(pref, sizeof pref, "%s/pref", base);
    mkdir(base, 0777), mkdir(pref, 0777);
    setenv("TNFS_PREF_DIR", pref, 1);
    CHECK(port_profile_select(PROFILE_RESTOMOD));
    test_ours_are_listed_and_locked();
    test_new_duplicate_rename_delete();
    test_cars_races_and_rules();
    test_picture();
    test_a_tournament_is_made_into_a_mod();
    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}
