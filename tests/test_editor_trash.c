#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* Moving a project to the system trash (editor/trash.h): the folder lands in the user's trash, a second one of the same name keeps the first, and where there is no trash nothing is
 * touched. HOME is a folder of the test's own. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "trash.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[256];

static const char *at(const char *rel)
{
    static char path[4][600];
    static int turn;
    char *p = path[turn++ % 4];
    snprintf(p, sizeof path[0], "%s/%s", g_root, rel);
    return p;
}

static int there(const char *rel)
{
    struct stat st;
    return stat(at(rel), &st) == 0;
}

static void project(const char *rel)
{
    mkdir(at(rel), 0777);
    char file[600];
    snprintf(file, sizeof file, "%s/mod.ini", at(rel));
    FILE *f = fopen(file, "w");
    if (f != NULL) fputs("x\n", f), fclose(f);
}

#ifdef __APPLE__
#define TRASHED "home/.Trash/"
#else
#define TRASHED "home/.local/share/Trash/files/"
#endif

int main(void)
{
    snprintf(g_root, sizeof g_root, "/tmp/test_editor_trash_%d", (int)getpid());
    mkdir(g_root, 0777), mkdir(at("home"), 0777), mkdir(at("ws"), 0777);
#ifdef __APPLE__
    mkdir(at("home/.Trash"), 0700);
#endif
    setenv("HOME", at("home"), 1);
    unsetenv("XDG_DATA_HOME");
    char why[256];

    project("ws/coastal");
    CHECK(trash_move(at("ws/coastal"), why, sizeof why), "moved: %s", why);
    CHECK(!there("ws/coastal"), "gone from the workspace");
    CHECK(there(TRASHED "coastal/mod.ini"), "in the trash, whole");
#ifndef __APPLE__
    CHECK(there("home/.local/share/Trash/info/coastal.trashinfo"), "with its info file, so the file manager can put it back");
#endif

    project("ws/coastal");
    CHECK(trash_move(at("ws/coastal"), why, sizeof why), "a second of the same name: %s", why);
    CHECK(there(TRASHED "coastal 2/mod.ini"), "beside the first, under another name");
    CHECK(there(TRASHED "coastal/mod.ini"), "the first is still there");

    project("ws/ring");
    setenv("HOME", "", 1);
    why[0] = '\0';
    CHECK(!trash_move(at("ws/ring"), why, sizeof why), "no home: no trash");
    CHECK(there("ws/ring/mod.ini"), "and nothing is touched");
    CHECK(why[0] != '\0', "and it says why");

    setenv("HOME", at("home"), 1);
    CHECK(!trash_move(at("ws/none"), why, sizeof why), "a folder that is not there");

    char cmd[300];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_root);
    if (system(cmd) != 0) fprintf(stderr, "left behind: %s\n", g_root);
    return g_fail ? 1 : 0;
}
