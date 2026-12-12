/* M5 (--mode, --edition): the mode and edition of one run (port_settings_run_mode), on a scratch player folder (TNFS_PREF_DIR). They are
 * read as the player's own, and neither port.cfg nor restomod.cfg gets them; what the player then picks in the game is written as always. */
#include "game/sys/edition.h"
#include "game/sys/port_follow.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "platform/platform.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char base[256], pref[300];

static int file_has(const char *name, const char *line)
{
    char path[400], text[4096];
    snprintf(path, sizeof path, "%s/%s", pref, name);
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    const size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = '\0';
    return strstr(text, line) != NULL;
}

static void save_as_loaded(void)
{
    const PortSettings s = port_settings_load();
    CHECK(port_settings_save(&s));
}

static void test_mode_of_the_run(void)
{
    CHECK(port_profile_select(PROFILE_RESTORED));
    port_settings_run_mode(PROFILE_STOCK, NULL);
    CHECK_EQ_INT(port_settings_profile(), PROFILE_STOCK);
    CHECK_EQ_INT(port_settings_own_profile(), PROFILE_STOCK);
    CHECK_EQ_INT(port_settings_load().profile, PROFILE_STOCK);
    save_as_loaded();
    CHECK(file_has("port.cfg", "profile=restored"));
    port_mode_force(PROFILE_RESTOMOD, "a test");   /* a replay's mode over the run's, and back */
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTOMOD);
    port_mode_force_end();
    CHECK_EQ_INT(port_settings_profile(), PROFILE_STOCK);
    port_settings_run_mode(-1, NULL);
    CHECK_EQ_INT(port_settings_profile(), PROFILE_RESTORED);
}

static void test_edition_of_the_run(void)
{
    CHECK_EQ_INT(edition_set("alpha"), 1);
    port_settings_run_mode(PROFILE_RESTOMOD, "beta");
    CHECK(strcmp(port_settings_load().edition, "beta") == 0);
    save_as_loaded();
    CHECK(file_has("restomod.cfg", "edition=alpha"));
    CHECK(file_has("port.cfg", "profile=restored"));
    CHECK_EQ_INT(edition_set("beta"), 0);   /* Done on what is shown: nothing to write */
    CHECK(file_has("restomod.cfg", "edition=alpha"));
    CHECK_EQ_INT(edition_set("gamma"), 1);   /* the player's own pick ends the run's */
    CHECK(strcmp(port_settings_load().edition, "gamma") == 0);
    CHECK(file_has("restomod.cfg", "edition=gamma"));
}

/* picking what restomod.cfg already holds writes nothing, and what follows the settings (the edition's mods) is still told */
static void test_the_pick_of_the_files_own_edition_is_told(void)
{
    static const char *const OWN[] = { "gamma", "" };
    for (int i = 0; i < 2; i++) {
        CHECK(edition_set(OWN[i]) >= 0);
        port_settings_run_mode(PROFILE_RESTOMOD, "alpha");
        const uint32_t before = port_settings_generation();
        CHECK_EQ_INT(edition_set(OWN[i]), 0);
        CHECK(port_settings_generation() != before);
        CHECK(strcmp(port_settings_load().edition, OWN[i]) == 0);
    }
    CHECK_EQ_INT(edition_set("gamma"), 1);
    port_settings_run_mode(-1, NULL);
}

/* "original" (no edition's id) is the standard edition for one run, over the one restomod.cfg holds (the Manager's "Standard") */
static void test_the_standard_edition_of_the_run(void)
{
    CHECK_EQ_INT(edition_set("alpha") >= 0, 1);
    port_settings_run_mode(PROFILE_RESTOMOD, "original");
    CHECK(strcmp(port_settings_load().edition, "") == 0);
    save_as_loaded();
    CHECK(file_has("restomod.cfg", "edition=alpha"));
    CHECK_EQ_INT(edition_set(""), 0);   /* Done on what is shown: nothing to write */
    CHECK(file_has("restomod.cfg", "edition=alpha"));
    CHECK_EQ_INT(edition_set("gamma"), 1);
    CHECK(file_has("restomod.cfg", "edition=gamma"));
    port_settings_run_mode(-1, NULL);
}

static void test_the_players_mode_ends_it(void)
{
    port_settings_run_mode(PROFILE_RESTOMOD, "beta");
    CHECK(port_profile_select(PROFILE_STOCK));
    CHECK_EQ_INT(port_settings_profile(), PROFILE_STOCK);
    CHECK(file_has("port.cfg", "profile=stock"));
    CHECK(strcmp(port_settings_of_profile(PROFILE_RESTOMOD).edition, "gamma") == 0);
}

int main(void)
{
    snprintf(base, sizeof base, "%s/tnfs_run_mode_test_%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp", (int)getpid());
    snprintf(pref, sizeof pref, "%s/pref", base);
    mkdir(base, 0777), mkdir(pref, 0777);
    setenv("TNFS_PREF_DIR", pref, 1);
    test_mode_of_the_run();
    test_edition_of_the_run();
    test_the_pick_of_the_files_own_edition_is_told();
    test_the_players_mode_ends_it();
    test_the_standard_edition_of_the_run();
    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", base);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", base);
    return TEST_REPORT();
}
