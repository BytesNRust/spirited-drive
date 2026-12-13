#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* The Library and a Retouch (owner 2026-12-13): the working copy a Retouch opens (cars/<kit>, tracks/<STEM>) is part of the Retouch's row, not a row of its own,
 * while the tweak is there; without it, the copy shows as the Retouch it is, so that no edit is out of sight. A car with no origin is New. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "car_export_kit.h"
#include "car_kit.h"
#include "library.h"
#include "tweak.h"

static int g_fail;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static char g_root[256];

static void make(const char *rel)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", g_root, rel);
    mkdir(path, 0777);
}

static void write_file(const char *rel, const char *text)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", g_root, rel);
    FILE *f = fopen(path, "w");
    if (f != NULL) fputs(text, f), fclose(f);
}

/* a car folder with a card and, when `origin` is given, studio/origin.ini */
static void car(const char *id, const char *origin)
{
    char rel[256];
    snprintf(rel, sizeof rel, "cars/%s", id), make(rel);
    snprintf(rel, sizeof rel, "cars/%s/mod.ini", id), write_file(rel, "version=1\n");
    if (origin == NULL) return;
    snprintf(rel, sizeof rel, "cars/%s/studio", id), make(rel);
    snprintf(rel, sizeof rel, "cars/%s/studio/origin.ini", id), write_file(rel, origin);
}

static const LibraryRow *find(const LibraryRow *rows, int n, const char *id)
{
    for (int i = 0; i < n; ++i)
        if (strcmp(rows[i].id, id) == 0) return &rows[i];
    return NULL;
}

int main(void)
{
    snprintf(g_root, sizeof g_root, "/tmp/test_editor_library_retouch_%d", (int)getpid());
    make("");
    make("cars"), make("tracks"), make("tweaks");
    /* three of the game's cars retouched: a folder written by this build, one by 0.16 (origin=clone) and an older one with no origin.ini */
    char kit[3][96], tweak[3][64], rel[256];
    for (int i = 0; i < 3; ++i) {
        car_export_kit_folder(i, kit[i], sizeof kit[i]);
        tweak_id(car_export_car(i)->folder, tweak[i], sizeof tweak[i]);
        snprintf(rel, sizeof rel, "tweaks/%s", tweak[i]), make(rel);
        snprintf(rel, sizeof rel, "tweaks/%s/mod.ini", tweak[i]), write_file(rel, "type=tweak\n");
    }
    car(kit[0], "origin=retouch\nbase=X\n"), car(kit[1], "origin=clone\nbase=X\n"), car(kit[2], NULL);
    car("red-one", "origin=clone\nbase=X\n"), car("empty-one", NULL);
    car("red-one.piece", NULL), car("red-one.project", NULL), car("red-one.making", NULL), car("red-one.exporting", NULL);
    make("tracks/AL1"), write_file("tracks/AL1/original.ini", "x\n"), make("tweaks/al1-tweak"), write_file("tweaks/al1-tweak/mod.ini", "type=tweak\n"), make("tweaks/al1-tweak/track_light");
    make("tracks/coast"), write_file("tracks/coast/project.ini", "x\n"), make("tracks/coast/studio"), write_file("tracks/coast/studio/origin.ini", "origin=clone\nbase=CL1\n");

    LibraryRow rows[LIBRARY_MAX];
    int n = library_scan(g_root, rows, LIBRARY_MAX);
    CHECK(n == 7, "one row for each: three car retouches, a track retouch, a car clone, an empty car, a track clone: %d", n);
    for (int i = 0; i < 3; ++i) {
        const LibraryRow *t = find(rows, n, tweak[i]);
        CHECK(find(rows, n, kit[i]) == NULL, "the working copy %s is no row of its own", kit[i]);
        CHECK(t != NULL && t->origin == LIBRARY_ORIGIN_RETOUCH && !t->copy && strstr(t->edits, kit[i]) != NULL, "%s is the Retouch and knows its copy", tweak[i]);
    }
    const LibraryRow *r = find(rows, n, "red-one"), *e = find(rows, n, "empty-one"), *a = find(rows, n, "al1-tweak"), *c = find(rows, n, "coast");
    CHECK(r && r->origin == LIBRARY_ORIGIN_CLONE, "a car copied from another is a Clone");
    CHECK(e && e->origin == LIBRARY_ORIGIN_NEW, "a car with no origin is New");
    CHECK(a && a->origin == LIBRARY_ORIGIN_RETOUCH && find(rows, n, "AL1") == NULL, "an original track's copy is part of its Retouch");
    CHECK(c && c->origin == LIBRARY_ORIGIN_CLONE, "a track from an original's road is a Clone");

    /* the Retouch opened last comes first: Recent holds the folder that was opened, its working copy */
    char recent_dir[512];
    snprintf(recent_dir, sizeof recent_dir, "%s/cars/%s", g_root, kit[1]);
    const char *recent[1] = { recent_dir };
    library_sort_recent(rows, n, recent, 1);
    CHECK(strcmp(rows[0].id, tweak[1]) == 0, "recent first: %s", rows[0].id);

    /* the tweak deleted: its edits show again, as the Retouch they are */
    snprintf(rel, sizeof rel, "%s/tweaks/%s/mod.ini", g_root, tweak[0]), remove(rel);
    n = library_scan(g_root, rows, LIBRARY_MAX);
    const LibraryRow *o = find(rows, n, kit[0]);
    CHECK(o && o->origin == LIBRARY_ORIGIN_RETOUCH && o->copy, "a working copy without its tweak is listed, a Retouch");

    /* what the Retouch path writes */
    ExchangeError err = { { 0 } };
    char dir[512], line[64] = "";
    snprintf(dir, sizeof dir, "%s/cars/red-one", g_root);
    CHECK(car_kit_save_retouch(dir, "F512TR", &err), "written");
    snprintf(rel, sizeof rel, "%s/studio/origin.ini", dir);
    FILE *f = fopen(rel, "r");
    if (f != NULL) { if (fgets(line, sizeof line, f) == NULL) line[0] = '\0'; fclose(f); }
    char base[16];
    CHECK(strcmp(line, "origin=retouch\n") == 0 && car_kit_base(dir, base, sizeof base) && strcmp(base, "F512TR") == 0, "origin=retouch, the base kept: %s", line);

    char cmd[300];
    snprintf(cmd, sizeof cmd, "rm -rf %s", g_root);
    if (system(cmd) != 0) fprintf(stderr, "cleanup failed\n");
    if (g_fail == 0) puts("test_editor_library_retouch: ok");
    return g_fail != 0;
}
