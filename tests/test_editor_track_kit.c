#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* The Studio's track kit projects (editor/track_kit_project.h): which folders are one, and the stem a new one gets. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "track_kit_project.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[256];

static const char *at(const char *rel)
{
    static char path[4][512];
    static int k;
    k = (k + 1) % 4;
    snprintf(path[k], sizeof path[k], "%s/%s", g_root, rel);
    return path[k];
}

static void put(const char *rel, const char *text)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", g_root, rel);
    for (char *c = path + strlen(g_root) + 1; *c != '\0'; ++c)
        if (*c == '/') *c = '\0', mkdir(path, 0700), *c = '/';
    FILE *f = fopen(path, "w");
    if (f != NULL) fputs(text, f), fclose(f);
}

static void stem_is(const char *id, const char *want)
{
    char stem[16] = "";
    const int ok = track_kit_stem(at("tracks"), id, stem, sizeof stem);
    CHECK(ok && strcmp(stem, want) == 0, "%s: %d \"%s\", wanted %s", id, ok, stem, want);
}

int main(void)
{
    snprintf(g_root, sizeof g_root, "/tmp/test_editor_track_kit_%d", (int)getpid());
    mkdir(g_root, 0700);

    stem_is("my-road", "MYROAD");
    stem_is("a-very-long-name", "AVERYLO");
    stem_is("alpine-two", "XALPINE");   /* AL, CL, CY and TR begin the game's own */
    stem_is("trail", "XTRAIL");

    put("tracks/one/mod.ini", "id=one\ntype=track\nstem=MYROAD\n");
    stem_is("my-road", "MYROA01");   /* taken by another project of the workspace */

    put("tracks/kit/mod.ini", "id=kit\nname=K\ntype=track\nstem=KIT\n");
    CHECK(!track_kit_present(at("tracks/kit")), "a card alone is no kit");
    put("tracks/kit/stage1/road/nodes.tsv", "n");
    CHECK(track_kit_present(at("tracks/kit")), "a card and a stage's road are a kit");
    CHECK(!track_kit_present(at("tracks/one")) && !track_kit_present(at("nowhere")), "not these");

    char cmd[600];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_root);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", g_root);
    if (g_fail != 0) return fprintf(stderr, "%d failure(s)\n", g_fail), 1;
    puts("ok");
    return 0;
}
