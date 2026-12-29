/* The Manager's Editions page without its drawing (launcher/editions_model.h), on a scratch player folder (TNFS_PREF_DIR): New, Duplicate,
 * Rename and Delete; a car or a track switched and moved, saved at once; the rule of at least one car and one track; the standard edition
 * changes nothing. */
#include "game/sys/edition.h"
#include "game/sys/edition_file.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/sys/tournament_store.h"
#include "launcher/editions_model.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char base[256], pref[300];
static EditionsModel m;

static Edition saved(const char *id)
{
    Edition e;
    char why[128];
    memset(&e, 0, sizeof e);
    CHECK(edition_load(id, &e, why, sizeof why));
    return e;
}

static void test_the_standard_edition_is_first_and_locked(void)
{
    editions_model_load(&m);
    CHECK_EQ_INT(m.count, 1);
    CHECK_EQ_INT(m.selected, 0);
    CHECK(m.list[0].id[0] == '\0');
    CHECK(m.rows.locked);
    CHECK_EQ_INT(m.rows.count, 9);   /* the eight cars and the Warrior */
    CHECK_EQ_INT(editions_model_switch(&m, 0), 0);
    CHECK_EQ_INT(editions_model_rename(&m, "Mine"), 0);
    CHECK_EQ_INT(editions_model_delete(&m), 0);
    CHECK(m.why[0] != '\0');
}

static void test_new_duplicate_rename_delete(void)
{
    CHECK_EQ_INT(editions_model_new(&m), 1);
    CHECK_EQ_INT(m.count, 2);
    CHECK_EQ_INT(m.selected, 1);
    CHECK(strcmp(m.list[1].id, "edition") == 0);
    CHECK_EQ_INT(editions_model_new(&m), 1);   /* a name of its own */
    CHECK(strcmp(m.list[m.selected].name, "Edition 2") == 0);
    CHECK_EQ_INT(editions_model_rename(&m, "Europa"), 1);
    CHECK(strcmp(m.list[m.selected].name, "Europa") == 0);
    CHECK(strcmp(saved("edition-2").name, "Europa") == 0);
    CHECK_EQ_INT(editions_model_rename(&m, ""), 0);
    CHECK(m.why[0] != '\0');
    CHECK(strcmp(m.list[m.selected].name, "Europa") == 0);
    CHECK_EQ_INT(editions_model_duplicate(&m), 1);
    CHECK_EQ_INT(m.count, 4);
    const char *const copy = m.list[m.selected].id;
    CHECK(strcmp(copy, "edition-2") != 0 && saved(copy).cars == 8);
    CHECK_EQ_INT(editions_model_delete(&m), 1);
    CHECK_EQ_INT(m.count, 3);
    CHECK(m.why[0] == '\0');
}

static void test_the_edition_in_use_goes_back_to_standard_when_deleted(void)
{
    editions_model_select(&m, 1);
    CHECK_EQ_INT(edition_set(m.list[1].id), 1);
    CHECK_EQ_INT(editions_model_delete(&m), 1);
    CHECK(port_settings_of_profile(PROFILE_RESTOMOD).edition[0] == '\0');
}

static void test_cars_are_switched_and_moved_and_saved(void)
{
    CHECK_EQ_INT(editions_model_new(&m), 1);
    char id[EDITION_ID_MAX + 1];
    snprintf(id, sizeof id, "%s", m.list[m.selected].id);
    char first[MOD_INI_ID_MAX + 1], second[MOD_INI_ID_MAX + 1];
    snprintf(first, sizeof first, "%s", m.rows.row[0].id);
    snprintf(second, sizeof second, "%s", m.rows.row[1].id);
    CHECK_EQ_INT(editions_model_move(&m, 0, 1), 1);
    CHECK(strcmp(saved(id).car[0], second) == 0 && strcmp(saved(id).car[1], first) == 0);
    CHECK_EQ_INT(editions_model_switch(&m, 0), 1);
    CHECK_EQ_INT(saved(id).cars, 7);
    editions_model_tab(&m, CONTENT_TRACKS);
    CHECK_EQ_INT(editions_model_switch(&m, 0), 1);
    CHECK_EQ_INT(saved(id).tracks, 7);
}

static void test_one_car_and_one_track_stay(void)
{
    editions_model_tab(&m, CONTENT_CARS);
    CHECK_EQ_INT(editions_model_switch_all(&m), 1);   /* not all are on: all on */
    CHECK_EQ_INT(editions_model_switch_all(&m), 0);   /* all off: no car would be left */
    CHECK(strstr(m.why, "car") != NULL);
    CHECK_EQ_INT(saved(m.list[m.selected].id).cars, 9);
    editions_model_tab(&m, CONTENT_TRACKS);
    CHECK_EQ_INT(editions_model_switch_all(&m), 1);
    CHECK_EQ_INT(editions_model_switch_all(&m), 0);
    CHECK(strstr(m.why, "track") != NULL);
}

static void test_a_mod_is_added_to_an_edition(void)
{
    char path[400];
    snprintf(path, sizeof path, "%s/mods", pref), mkdir(path, 0777);
    snprintf(path, sizeof path, "%s/mods/twk", pref), mkdir(path, 0777);
    snprintf(path, sizeof path, "%s/mods/twk/mod.ini", pref);
    FILE *const f = fopen(path, "w");
    CHECK(f != NULL);
    if (f == NULL) return;
    fputs("id=twk\nname=Night Lights\nversion=1\nformat=1\n", f);
    fclose(f);
    editions_model_load(&m);
    const int before = m.count;
    CHECK_EQ_INT(editions_model_add(&m, "", "twk"), 1);   /* "": a new edition */
    CHECK_EQ_INT(m.count, before + 1);
    CHECK_EQ_INT(m.tab, CONTENT_TWEAKS);
    char id[EDITION_ID_MAX + 1];
    snprintf(id, sizeof id, "%s", m.list[m.selected].id);
    CHECK_EQ_INT(saved(id).tweaks, 1);
    editions_model_select(&m, 0);
    CHECK_EQ_INT(editions_model_add(&m, id, "twk"), 1);   /* already on: left as it is */
    CHECK(strcmp(m.list[m.selected].id, id) == 0);
    CHECK_EQ_INT(saved(id).tweaks, 1);
    CHECK_EQ_INT(editions_model_add(&m, id, "nosuch"), 0);
    CHECK(m.why[0] != '\0');
    CHECK_EQ_INT(editions_model_add(&m, "gone", "twk"), 0);
    CHECK(m.why[0] != '\0');
}

/* the row `id` of the shown tab */
static const ContentRow *row_of(const char *id)
{
    for (int i = 0; i < m.rows.count; i++)
        if (strcmp(m.rows.row[i].id, id) == 0) return &m.rows.row[i];
    return NULL;
}

static void test_the_tournaments_are_chosen_and_saved(void)
{
    const TournamentIni t = { .name = "My Cup", .races = 1, .race = { { .track = "rusty" } } };
    char why[160];
    CHECK(tournament_store_save("my-cup", &t, why, sizeof why));
    editions_model_load(&m);
    CHECK_EQ_INT(editions_model_new(&m), 1);
    char id[EDITION_ID_MAX + 1];
    snprintf(id, sizeof id, "%s", m.list[m.selected].id);
    editions_model_tab(&m, CONTENT_TOURNAMENTS);
    CHECK_EQ_INT(m.rows.count, 7);   /* the three classes, our three and the player's */
    CHECK(strcmp(m.rows.row[0].id, "original.a") == 0 && strcmp(m.rows.row[0].name, "The Need for Speed: Class A") == 0);
    CHECK(row_of("midnight-cup") != NULL && strcmp(row_of("midnight-cup")->name, "Midnight Cup") == 0);
    CHECK(row_of("my-cup") != NULL && row_of("my-cup")->kind == CONTENT_ROW_OWN);
    CHECK_EQ_INT(content_rows_all(&m.rows), CONTENT_ALL_ON);   /* a new edition has the stock content: all offered */
    CHECK(!saved(id).has_tournaments);
    CHECK_EQ_INT(editions_model_switch(&m, 0), 1);
    CHECK(saved(id).has_tournaments);
    CHECK_EQ_INT(saved(id).tournaments, 6);

    editions_model_tab(&m, CONTENT_TRACKS);   /* without City: no longer the stock content */
    for (int i = 0; i < m.rows.count; i++)
        if (strcmp(m.rows.row[i].id, "city") == 0) {
            CHECK_EQ_INT(editions_model_switch(&m, i), 1);
            break;
        }
    editions_model_tab(&m, CONTENT_TOURNAMENTS);
    CHECK(row_of("original.b")->shaded && row_of("original.b")->on);   /* keeps its tick */
    CHECK(row_of("midnight-cup")->shaded);                            /* it races City */
    CHECK(!row_of("my-cup")->shaded);
    CHECK_EQ_INT(editions_model_move(&m, 0, 1), 0);
    CHECK_EQ_INT(tournament_store_delete("my-cup", why, sizeof why), 1);
    editions_model_load(&m);
    CHECK(row_of("my-cup") != NULL && row_of("my-cup")->kind == CONTENT_ROW_MISSING);
}

/* port (BYTES-685): the edition shown made into a mod; the standard one is not */
static void test_an_edition_is_made_into_a_mod(void)
{
    editions_model_load(&m);
    editions_model_select(&m, 0);
    CHECK_EQ_INT(editions_model_export(&m, "mine", "1.0", ""), 0);
    CHECK(m.why[0] != '\0' && m.made[0] == '\0');
    CHECK_EQ_INT(editions_model_new(&m), 1);
    CHECK_EQ_INT(editions_model_export(&m, "mine", "1.0", "Ann"), 1);
    CHECK(strcmp(m.made, "exports/mine-1.0.zip") == 0 && m.why[0] == '\0');
    CHECK_EQ_INT(editions_model_export(&m, "Not An Id", "1.0", ""), 0);
    CHECK(m.why[0] != '\0' && m.made[0] == '\0');
    CHECK_EQ_INT(editions_model_export(&m, "mine", "1.0", ""), 1);
    editions_model_select(&m, 0);
    CHECK(m.made[0] == '\0');
}

int main(void)
{
    snprintf(base, sizeof base, "%s/tnfs_editions_model_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    snprintf(pref, sizeof pref, "%s/pref", base);
    mkdir(base, 0777), mkdir(pref, 0777);
    setenv("TNFS_PREF_DIR", pref, 1);
    test_the_standard_edition_is_first_and_locked();
    test_new_duplicate_rename_delete();
    test_the_edition_in_use_goes_back_to_standard_when_deleted();
    test_cars_are_switched_and_moved_and_saved();
    test_one_car_and_one_track_stay();
    test_a_mod_is_added_to_an_edition();
    test_the_tournaments_are_chosen_and_saved();
    test_an_edition_is_made_into_a_mod();
    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}
