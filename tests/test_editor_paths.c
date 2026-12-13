/* What Studio expects of files and folders, the same on every system: a save replaces the file that was there, there is a folder for scratch work and a deleted
 * project goes to the trash. HOME is a folder of the test's own where the trash is found from it (not on Windows, whose Recycle Bin takes the folder). */
#include "studio/fsio.h"
#include "test.h"
#include "trash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void write_word(const char *path, const char *word)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(word, f), fclose(f);
}

static int holds(const char *path, const char *word)
{
    char got[32] = "";
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    const size_t n = fread(got, 1, sizeof got - 1, f);
    fclose(f);
    return n == strlen(word) && strcmp(got, word) == 0;
}

static int is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

int main(void)
{
    /* a save writes beside the file and renames over it */
    write_word("paths_saved.txt", "old");
    write_word("paths_saved.tmp", "new");
    CHECK_EQ_INT(rename("paths_saved.tmp", "paths_saved.txt"), 0);
    CHECK(holds("paths_saved.txt", "new"));
    remove("paths_saved.txt"), remove("paths_saved.tmp");

    /* a folder for scratch work, whether or not TMPDIR says which */
    setenv("TMPDIR", "paths_scratch", 1);
    CHECK(strcmp(fsio_temp_dir(), "paths_scratch") == 0);
    unsetenv("TMPDIR");
    CHECK(is_dir(fsio_temp_dir()));

    /* a project goes to the trash */
    char why[256] = "";
    mkdir("paths_home", 0777), mkdir("paths_home/.Trash", 0700), mkdir("paths_project", 0777);
    write_word("paths_project/mod.ini", "x");
#ifndef _WIN32
    setenv("HOME", "paths_home", 1);
    unsetenv("XDG_DATA_HOME");
#endif
    const int moved = trash_move("paths_project", why, sizeof why);
    if (!moved) fprintf(stderr, "trash_move: %s\n", why);
    CHECK(moved);
    CHECK(!is_dir("paths_project"));
    fsio_remove_tree("paths_home");

    return TEST_REPORT();
}
