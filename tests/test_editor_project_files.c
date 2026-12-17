#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* The Files panel's list (editor/project_files.h): a project's own files, in tree order, without Studio's own folders. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "project_files.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[256];

static void make(const char *rel)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", g_root, rel);
    mkdir(path, 0777);
}

static void write_file(const char *rel)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", g_root, rel);
    FILE *f = fopen(path, "w");
    if (f != NULL) fputs("x", f), fclose(f);
}

static void write_text(const char *rel, const char *text)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", g_root, rel);
    FILE *f = fopen(path, "w");
    if (f != NULL) fputs(text, f), fclose(f);
}

static int holds(const char *path, const char *text)
{
    char got[64] = "";
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    const size_t n = fread(got, 1, sizeof got - 1, f);
    fclose(f);
    got[n] = '\0';
    return strcmp(got, text) == 0;
}

int main(void)
{
    snprintf(g_root, sizeof g_root, "/tmp/test_editor_project_files_%d", (int)getpid());
    make("");
    write_file("mod.ini"), write_file("card.png"), write_file(".DS_Store");
    make("art-source"), make("art-source/mesh"), write_file("art-source/mesh/near.obj"), write_file("art-source/a.psd");
    make("build"), write_file("build/car.zip"), make("studio"), write_file("studio/check.ini");

    ProjectFile out[16];
    const int n = project_files_list(g_root, out, 16);
    static const struct { const char *path; int depth, is_dir; } want[] = {
        { "art-source", 0, 1 }, { "art-source/a.psd", 1, 0 }, { "art-source/mesh", 1, 1 }, { "art-source/mesh/near.obj", 2, 0 }, { "card.png", 0, 0 }, { "mod.ini", 0, 0 },
    };
    const int want_n = (int)(sizeof want / sizeof want[0]);
    CHECK(n == want_n, "%d entries, not %d", n, want_n);
    for (int i = 0; i < want_n && i < n; ++i)
        CHECK(strcmp(out[i].path, want[i].path) == 0 && out[i].depth == want[i].depth && out[i].is_dir == want[i].is_dir, "entry %d: %s depth %d dir %d", i, out[i].path, out[i].depth, out[i].is_dir);

    CHECK(project_files_list(g_root, out, 2) == want_n, "a cut list still counts all of them");
    CHECK(project_files_list("/tmp/no-such-folder-here", out, 16) == -1, "a folder that cannot be read");

    static const char *const yes[] = { "mod.ini", "art/a.PSD", "card.png", "x/y.Wav", "README.txt", "specs/pdn.tsv", "mesh/near.obj", "car.blend" };
    static const char *const no[] = { "run.bat", "a/setup.EXE", "x.sh", "x.command", "x.ps1", "x.vbs", "x.js", "x.lnk", "x.scr", "x.py", "x.html", "x.svg", "Makefile", "png", "a.png/run", "x.txt.", "x.txt ", "x.png.exe" };
    for (size_t i = 0; i < sizeof yes / sizeof yes[0]; ++i) CHECK(project_files_may_open(yes[i]), "%s is not opened", yes[i]);
    for (size_t i = 0; i < sizeof no / sizeof no[0]; ++i) CHECK(!project_files_may_open(no[i]), "%s is opened", no[i]);

    ProvenanceRow rows[2] = { { "card.png", "", 1, PROVENANCE_OWN, "", "" }, { "SIMDATA/A.PBS", "SIMDATA/A.PBS", 1, PROVENANCE_PATCHED, "", "" } };
    static char cd[1][PROVENANCE_PATH] = { "README.txt" };
    CHECK(project_files_origin(rows, 2, cd, 1, "card.png") == PROJECT_ORIGIN_YOURS, "the author's file");
    CHECK(project_files_origin(rows, 2, cd, 1, "SIMDATA/A.PBS") == PROJECT_ORIGIN_CHANGED, "a changed file");
    CHECK(project_files_origin(rows, 2, cd, 1, "README.txt") == PROJECT_ORIGIN_CD, "the CD's file");
    CHECK(project_files_origin(rows, 2, cd, 1, "mod.ini") == PROJECT_ORIGIN_NONE, "a file the Compare does not name");

    write_text("mine.png", "edited"), write_text("game.png", "original");
    char mine[512], game[512], backup[512], why[200];
    snprintf(mine, sizeof mine, "%s/mine.png", g_root), snprintf(game, sizeof game, "%s/game.png", g_root), snprintf(backup, sizeof backup, "%s/studio/reverted/art/mine.png", g_root);
    CHECK(project_files_revert(mine, game, backup, why, sizeof why), "revert: %s", why);
    CHECK(holds(mine, "original"), "the project's file is not the game's");
    CHECK(holds(backup, "edited"), "what was there is not kept");
    write_text("mine.png", "again");
    CHECK(!project_files_revert(mine, "/tmp/no-such-file-here", backup, why, sizeof why) && why[0] != '\0', "a game file that is not there");
    CHECK(holds(mine, "again") && holds(backup, "edited"), "a failed revert changed something");
    char second[512], third[512];
    snprintf(second, sizeof second, "%s/studio/reverted/art/mine.2.png", g_root), snprintf(third, sizeof third, "%s/studio/reverted/art/mine.3.png", g_root);
    CHECK(project_files_revert(mine, game, backup, why, sizeof why), "second revert: %s", why);
    CHECK(holds(mine, "original"), "the second revert did not write the game's file");
    CHECK(holds(backup, "edited") && holds(second, "again"), "the second revert lost a kept copy");
    write_text("mine.png", "once more");
    CHECK(project_files_revert(mine, game, backup, why, sizeof why), "third revert: %s", why);
    CHECK(holds(second, "again") && holds(third, "once more"), "the third revert lost a kept copy");

    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -r %s", g_root);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", g_root);
    printf("project files: %d failures\n", g_fail);
    return g_fail != 0;
}
