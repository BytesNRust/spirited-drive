/* Saved games (*.SAV, *.VAR) and replays (*.RPL, *.RPX) live in the player folder's saves/ and replays/ folders: the layer
 * routes them by their extension, still reads and lists what is at the root (older versions, or a move that failed), and
 * the first start moves what is at the root without losing or overwriting a file. */
#include "game/sys/port_log.h"
#include "platform/platform.h"
#include "test.h"
#include "game/sys/data_folder.h"
#include "test_tmp.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char dir[256];

static void poke(const char *rel, const char *text)   /* a file made from outside the layer */
{
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f == NULL) return;
    fputs(text, f);
    fclose(f);
}

static int there(const char *rel)
{
    char path[1400];
    struct stat st;
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return stat(path, &st) == 0;
}

static int reads_as(const char *name, const char *want)
{
    size_t n = 0;
    uint8_t *d = platform_read_user_file(name, &n);
    const int ok = d != NULL && n == strlen(want) && memcmp(d, want, n) == 0;
    if (d != NULL) platform_free_file(d);
    return ok;
}

static int listed(const char *pattern, const char *name)   /* how many times `name` is in the list */
{
    int count = 0, seen = 0;
    char **names = platform_list_user_files(pattern, &count);
    for (int i = 0; i < count; i++)
        if (strcasecmp(names[i], name) == 0) seen++;
    platform_free_names(names);
    return seen;
}

static void put(const char *name, const char *text) { CHECK(platform_write_user_file(name, (const uint8_t *)text, strlen(text))); }

static void test_routing(void)
{
    put("A.SAV", "a"), put("A.VAR", "v"), put("B.rpl", "b"), put("C.RPX", "c"), put("port.cfg", "p");
    CHECK(there("saves/A.SAV") && !there("A.SAV"));
    CHECK(there("saves/A.VAR") && !there("A.VAR"));
    CHECK(there("replays/B.rpl") && !there("B.rpl"));
    CHECK(there("replays/C.RPX") && !there("C.RPX"));
    CHECK(there("port.cfg") && !there("saves/port.cfg"));
    CHECK(reads_as("A.SAV", "a") && reads_as("B.rpl", "b") && platform_user_file_exists("C.RPX"));
    CHECK(listed("*.SAV", "A.SAV") == 1 && listed("*.rpl", "B.rpl") == 1 && listed("*.RPX", "C.RPX") == 1);
    CHECK(platform_remove_user_file("A.SAV") && !platform_user_file_exists("A.SAV") && !there("saves/A.SAV"));
    put("TR1.GHO", "g"), put("TR1-M.GHR", "gr");                 /* the time trial's ghosts and the replays kept with them */
    CHECK(there("ghosts/TR1.GHO") && !there("TR1.GHO"));
    CHECK(there("ghosts/TR1-M.GHR") && !there("TR1-M.GHR"));
    CHECK(reads_as("TR1.GHO", "g"));
}

/* a device model's controls have their folder too, and are found by the end of the name (control_banks.h) */
static void test_controls_folder(void)
{
    put("Game Pad (054c-0ce6).controls", "d");
    CHECK(there("controls/Game Pad (054c-0ce6).controls") && !there("Game Pad (054c-0ce6).controls"));
    CHECK(reads_as("Game Pad (054c-0ce6).controls", "d"));
    CHECK(listed("*(054c-0ce6).controls", "Game Pad (054c-0ce6).controls") == 1);
}

static void test_root_still_read(void)   /* an older version's file, not moved yet */
{
    poke("OLD.SAV", "old"), poke("OLD.rpl", "oldr");
    CHECK(reads_as("OLD.SAV", "old") && platform_user_file_exists("OLD.rpl"));
    CHECK(listed("*.SAV", "OLD.SAV") == 1 && listed("*.RPL", "OLD.rpl") == 1);
    put("OLD.SAV", "new");   /* saved over: the new one is the file, and the root's copy does not come back after a remove */
    CHECK(reads_as("OLD.SAV", "new") && there("saves/OLD.SAV") && !there("OLD.SAV"));
    CHECK(listed("*.SAV", "OLD.SAV") == 1);
    CHECK(platform_remove_user_file("OLD.rpl") && !platform_user_file_exists("OLD.rpl") && !there("OLD.rpl"));
}

static void test_migration(void)
{
    poke("M1.SAV", "m1"), poke("M1.VAR", "v1"), poke("M2.RPL", "r2"), poke("M3.rpx", "x3"), poke("keep.dat", "k");
    poke("DUP.SAV", "root"), poke("saves/DUP.SAV", "kept");
    CHECK(platform_migrate_user_subfolders() == 4);
    CHECK(there("saves/M1.SAV") && there("saves/M1.VAR") && there("replays/M2.RPL") && there("replays/M3.rpx"));
    CHECK(!there("M1.SAV") && !there("M1.VAR") && !there("M2.RPL") && !there("M3.rpx"));
    CHECK(reads_as("M1.SAV", "m1") && reads_as("M1.VAR", "v1") && reads_as("M2.RPL", "r2") && reads_as("M3.rpx", "x3"));
    CHECK(there("keep.dat"));
    CHECK(reads_as("DUP.SAV", "kept") && there("DUP.SAV"));   /* a file in the way: neither is lost nor overwritten */
    CHECK(platform_migrate_user_subfolders() == 0);
}

int main(void)
{
    test_tmp_template(dir, sizeof dir, "tnfs_subfolders_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    setenv("TNFS_PREF_DIR", dir, 1);
    test_routing();
    test_controls_folder();
    test_root_still_read();
    test_migration();

    /* replays is a file (the folder cannot be made): nothing moves, the root's file is still read, and saving still works, at the root */
    for (const char *const *f = (const char *const[]){ "replays/B.rpl", "replays/C.RPX", "replays/M2.RPL", "replays/M3.rpx", NULL }; *f != NULL; f++) {
        char path[1400];
        snprintf(path, sizeof path, "%s/%s", dir, *f);
        remove(path);
    }
    char folder[1400];
    snprintf(folder, sizeof folder, "%s/replays", dir);
    CHECK(rmdir(folder) == 0);
    poke("replays", "in the way"), poke("Z.RPL", "z");
    CHECK(platform_migrate_user_subfolders() == 0 && there("Z.RPL"));
    CHECK(reads_as("Z.RPL", "z") && listed("*.RPL", "Z.RPL") == 1);
    put("Y.RPL", "y");
    CHECK(reads_as("Y.RPL", "y") && there("Y.RPL"));
    /* the program's own hold on the data folder, let go before a move (the Manager's) */
    char where[1400];
    CHECK(platform_data_folder_hold(where, sizeof where) == PLATFORM_DATA_HELD && data_folder_lock_alone(where) == NULL);
    platform_data_folder_release();
    DataFolderLock *const alone = data_folder_lock_alone(where);
    CHECK(alone != NULL);
    data_folder_unlock(alone);
    return TEST_REPORT();
}
