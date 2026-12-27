/* The tournaments the Manager keeps (game/sys/tournament_store.h), on a scratch player folder (TNFS_PREF_DIR): an id from the name, a save
 * of the whole file at once, Delete with its progress; the game's own are never written; a change of the tracks raced starts it again. */
#include "formats/card_art.h"
#include "formats/png.h"
#include "game/sys/port_profile.h"
#include "game/sys/tournament_file.h"
#include "game/sys/tournament_progress.h"
#include "game/sys/tournament_store.h"
#include "platform/platform.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char base[256], pref[300];

static int exists(const char *rel)
{
    char path[700];
    snprintf(path, sizeof path, "%s/%s", pref, rel);
    return access(path, F_OK) == 0;
}

static TournamentIni two_races(const char *name)
{
    TournamentIni t;
    memset(&t, 0, sizeof t);
    snprintf(t.name, sizeof t.name, "%s", name);
    t.races = 2;
    snprintf(t.race[0].track, sizeof t.race[0].track, "rusty");
    snprintf(t.race[1].track, sizeof t.race[1].track, "city");
    return t;
}

static void test_ids_from_names(void)
{
    char id[MOD_INI_ID_MAX + 1];
    tournament_store_new_id("Europa 80", id);
    CHECK(strcmp(id, "europa-80") == 0);
    tournament_store_new_id("Midnight Cup", id);   /* the game's own id: kept for it */
    CHECK(strcmp(id, "midnight-cup-2") == 0);
    tournament_store_new_id("Original", id);
    CHECK(strcmp(id, "tournament") == 0);
    tournament_store_new_id("!!!", id);
    CHECK(strcmp(id, "tournament") == 0);
}

static void test_save_and_delete(void)
{
    char why[160] = "";
    TournamentIni t = two_races("Night Run"), in;
    CHECK(tournament_store_save("night-run", &t, why, sizeof why));
    CHECK(!exists("tournaments/night-run.ini.new"));
    CHECK(tournament_load("night-run", &in, why, sizeof why));
    CHECK(strcmp(in.name, "Night Run") == 0 && in.races == 2);
    char id[MOD_INI_ID_MAX + 1];
    tournament_store_new_id("Night Run", id);
    CHECK(strcmp(id, "night-run-2") == 0);

    TournamentProgress p = tournament_progress_load("night-run");
    const int16_t points[TOURNAMENT_RACERS] = { 20 };
    tournament_progress_race(&p, &in, "rusty", 0, points);
    CHECK(tournament_progress_save("night-run", &p));
    t.race[0].laps = 4;   /* the same tracks: it goes on */
    CHECK(tournament_store_save("night-run", &t, why, sizeof why));
    CHECK_EQ_INT(tournament_progress_load("night-run").done, 1);
    snprintf(t.race[1].track, sizeof t.race[1].track, "coastal");   /* another track: from the start */
    CHECK(tournament_store_save("night-run", &t, why, sizeof why));
    CHECK_EQ_INT(tournament_progress_load("night-run").done, 0);

    CHECK(tournament_progress_save("night-run", &p));
    CHECK(tournament_store_delete("night-run", why, sizeof why));
    CHECK(!exists("tournaments/night-run.ini"));
    CHECK(!exists("tournaments/progress/night-run.ini"));   /* a new one of the same name starts clean */
}

static void test_refusals(void)
{
    char why[160] = "";
    TournamentIni t = two_races("Ours");
    CHECK(!tournament_store_save("midnight-cup", &t, why, sizeof why) && why[0] != '\0');
    CHECK(!tournament_store_delete("midnight-cup", why, sizeof why) && why[0] != '\0');
    CHECK(!tournament_store_delete("nothing", why, sizeof why) && why[0] != '\0');
    CHECK(!tournament_store_save("Bad Id", &t, why, sizeof why) && why[0] != '\0');
    t.races = 0;   /* a file the game would refuse is not written */
    CHECK(!tournament_store_save("empty", &t, why, sizeof why) && why[0] != '\0');
    CHECK(!exists("tournaments/empty.ini"));
}

/* a w x h one-colour PNG */
static uint8_t *picture(uint32_t w, uint32_t h, size_t *size)
{
    static uint8_t rgba[CARD_ART_W * CARD_ART_H * 4];
    memset(rgba, 0xff, sizeof rgba);
    uint8_t *png = NULL;
    CHECK(png_write_rgba(rgba, w, h, &png, size) == PNG_OK);
    return png;
}

static void test_picture(void)
{
    const TournamentIni t = two_races("Art cup");
    char why[128];
    size_t size = 0, small_size = 0;
    uint8_t *png = picture(CARD_ART_W, CARD_ART_H, &size), *small = picture(16, 16, &small_size);
    CHECK(!tournament_store_save_art("art-cup", png, size, why, sizeof why));   /* no such tournament yet */
    CHECK(!exists("tournaments/art-cup.png"));
    CHECK(tournament_store_save("art-cup", &t, why, sizeof why));
    CHECK(!tournament_store_save_art("art-cup", small, small_size, why, sizeof why));   /* not the card's size */
    CHECK(why[0] != '\0');
    CHECK(!tournament_store_save_art("art-cup", (const uint8_t *)"junk", 4, why, sizeof why));
    CHECK(!tournament_store_save_art("original", png, size, why, sizeof why));
    CHECK(!exists("tournaments/art-cup.png"));
    CHECK(tournament_store_save_art("art-cup", png, size, why, sizeof why));
    CHECK(exists("tournaments/art-cup.png"));
    CHECK(!exists("tournaments/art-cup.png.new"));
    CHECK(tournament_store_save_art("art-cup", png, size, why, sizeof why));   /* over the one there */
    CHECK(tournament_store_remove_art("art-cup", why, sizeof why));
    CHECK(!exists("tournaments/art-cup.png"));
    CHECK(tournament_store_remove_art("art-cup", why, sizeof why));   /* none is not a failure */
    CHECK(tournament_store_save_art("art-cup", png, size, why, sizeof why));
    CHECK(tournament_store_delete("art-cup", why, sizeof why));
    CHECK(!exists("tournaments/art-cup.png"));
    free(png), free(small);
}

int main(void)
{
    snprintf(base, sizeof base, "%s/tnfs_tournament_store_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    snprintf(pref, sizeof pref, "%s/pref", base);
    mkdir(base, 0777), mkdir(pref, 0777);
    setenv("TNFS_PREF_DIR", pref, 1);
    CHECK(port_profile_select(PROFILE_RESTOMOD));
    test_ids_from_names();
    test_save_and_delete();
    test_refusals();
    test_picture();
    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}
