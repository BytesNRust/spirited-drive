#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* The Library's data (editor/library.h): the projects of cars/, tracks/ and tweaks/ read without opening them: kind, origin, state. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

#include "drive_state.h"
#include "library.h"
#include "library_job.h"
#include <fcntl.h>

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

static void age(const char *rel, long t)
{
    char path[512];
    struct utimbuf u = { t, t };
    snprintf(path, sizeof path, "%s/%s", g_root, rel);
    utime(path, &u);
}

static const LibraryRow *find(const LibraryRow *rows, int n, const char *id)
{
    for (int i = 0; i < n; ++i)
        if (strcmp(rows[i].id, id) == 0) return &rows[i];
    return NULL;
}

#ifndef _WIN32   /* named pipes by mkfifo */
/* a second start while a scan is held by the disk (a mod.ini that is a named pipe): only the second workspace's rows are handed out */
static void job_reads_the_last_asked(void)
{
    make("held"), make("held/cars"), make("held/cars/stuck");
    make("next"), make("next/cars"), make("next/cars/here"), write_file("next/cars/here/mod.ini", "name=Here\n");
    char held[512], next[512], pipe[512];
    snprintf(held, sizeof held, "%s/held", g_root);
    snprintf(next, sizeof next, "%s/next", g_root);
    snprintf(pipe, sizeof pipe, "%s/held/cars/stuck/mod.ini", g_root);
    CHECK(mkfifo(pipe, 0600) == 0, "no pipe");
    static LibraryRow got[LIBRARY_MAX];
    int n = -1;
    LibraryJob *job = library_job_new();
    library_job_start(job, held);
    CHECK(!library_job_wait(job, 100), "a held scan ended");
    library_job_start(job, next);
    CHECK(!library_job_poll(job, got, LIBRARY_MAX, &n), "rows of a scan still held");
    const int fd = open(pipe, O_WRONLY);   /* waits for the scan to read it, and answers */
    CHECK(fd >= 0 && write(fd, "name=Stuck\n", 11) == 11, "pipe not written");
    if (fd >= 0) close(fd);
    CHECK(library_job_wait(job, 20000), "the scans did not end");
    CHECK(library_job_poll(job, got, LIBRARY_MAX, &n) && n == 1 && strcmp(got[0].id, "here") == 0, "not the last asked workspace: %d rows", n);
    CHECK(!library_job_poll(job, got, LIBRARY_MAX, &n), "rows handed out twice");
    library_job_free(job);
}
#endif

int main(void)
{
    snprintf(g_root, sizeof g_root, "/tmp/test_editor_library_%d", (int)getpid());
    make("");
    make("cars"), make("tracks"), make("tweaks");
    make("cars/coastal"), write_file("cars/coastal/mod.ini", "name=Coastal Plus\nstem=CL1\n");
    make("cars/coastal/studio"), write_file("cars/coastal/body.txt", "x");
    make("tracks/hills"), write_file("tracks/hills/project.ini", "x\n");
    make("tracks/ring"), write_file("tracks/ring/project.ini", "x\n"), write_file("tracks/ring/trace.json", "{}"), make("tracks/ring/studio");
    make("tweaks/lap-tweak"), write_file("tweaks/lap-tweak/mod.ini", "type=tweak\n"), make("tweaks/lap-tweak/track_light");
    make("tweaks/dia-tweak"), write_file("tweaks/dia-tweak/mod.ini", "type=tweak\nname=Diablo\n"), make("tweaks/dia-tweak/car_masks");
    make("tracks/whole"), make("tracks/whole/stage1"), make("tracks/whole/stage1/road"), make("tracks/whole/studio");
    write_file("tracks/whole/mod.ini", "name=Whole coast\ntype=track\nstem=WCOAST\n"), write_file("tracks/whole/studio/origin.ini", "origin=clone\nbase=CL\n");
    make("cars/empty");   /* not a project */
    make("tracks/notes"), write_file("tracks/notes/readme.txt", "x");

    LibraryRow rows[LIBRARY_MAX];
    int n = library_scan(g_root, rows, LIBRARY_MAX);
    CHECK(n == 6, "six projects, the two stray folders left out: %d", n);
    const LibraryRow *c = find(rows, n, "coastal"), *h = find(rows, n, "hills"), *r = find(rows, n, "ring"), *l = find(rows, n, "lap-tweak"), *d = find(rows, n, "dia-tweak");
    CHECK(c && c->kind == LIBRARY_KIND_CAR && c->origin == LIBRARY_ORIGIN_NEW && strcmp(c->name, "Coastal Plus") == 0, "a kit without origin.ini is New, named by its card");
    CHECK(h && h->kind == LIBRARY_KIND_TRACK && h->origin == LIBRARY_ORIGIN_NEW && strcmp(h->name, "hills") == 0, "a plain track is New, named by its id");
    CHECK(r && r->origin == LIBRARY_ORIGIN_NEW, "a track with a trace but no origin.ini is New (an empty new track has one too)");
    CHECK(library_origin_save_clone(r->dir, "CY1"), "origin.ini written");
    n = library_scan(g_root, rows, LIBRARY_MAX);
    r = find(rows, n, "ring");
    c = find(rows, n, "coastal");   /* the rows were scanned again: the pointers are to this scan */
    CHECK(r && r->origin == LIBRARY_ORIGIN_CLONE, "a track made from an original says so: Clone");
    CHECK(l && l->kind == LIBRARY_KIND_TRACK && l->origin == LIBRARY_ORIGIN_RETOUCH, "a tweak with track light is a track's Retouch");
    CHECK(d && d->kind == LIBRARY_KIND_CAR && d->origin == LIBRARY_ORIGIN_RETOUCH && strcmp(d->name, "Diablo") == 0, "a tweak with car masks is a car's Retouch");
    CHECK(n == 6 && rows[0].kind == LIBRARY_KIND_CAR && strcmp(rows[0].id, "coastal") == 0 && strcmp(rows[1].id, "dia-tweak") == 0, "cars first, by name without regard to case: Coastal Plus, Diablo");
    const LibraryRow *wt = find(rows, n, "whole");
    CHECK(wt && wt->kind == LIBRARY_KIND_TRACK && wt->origin == LIBRARY_ORIGIN_CLONE && strcmp(wt->name, "Whole coast") == 0, "a track kit is a track's Clone");
    CHECK(c && c->state == LIBRARY_STATE_DRAFT, "never checked is Draft");
    CHECK(library_scan(g_root, rows, 2) == 2, "the cap holds");
    CHECK(library_scan("/nonexistent/workspace", rows, LIBRARY_MAX) == 0, "no workspace, no rows");

    /* Valid: a clean Check, nothing newer */
    age("cars/coastal/mod.ini", 1000), age("cars/coastal/body.txt", 1000), age("cars/coastal", 1000);
    CHECK(library_check_save(c->dir, 0, 2000), "check.ini written");
    CHECK(library_state(c->dir) == LIBRARY_STATE_VALID, "a clean Check and no newer file is Valid");
    age("cars/coastal/body.txt", 3000);
    CHECK(library_state(c->dir) == LIBRARY_STATE_DRAFT, "a file changed after the Check: Draft again");
    age("cars/coastal/body.txt", 1000);
    CHECK(library_check_save(c->dir, 3, 2000) && library_state(c->dir) == LIBRARY_STATE_DRAFT, "a Check with problems is Draft");
    CHECK(library_check_save(c->dir, 0, 2000), "clean again");
    write_file("cars/coastal/studio/other.txt", "x");
    CHECK(library_state(c->dir) == LIBRARY_STATE_VALID, "Studio's own studio/ files do not undo Valid");

    /* Tested: the zip in build/ is the one state.ini holds */
    make("cars/coastal/build"), write_file("cars/coastal/build/coastal.zip", "zipbytes");
    uint32_t hash = 0;
    char zip[600];
    snprintf(zip, sizeof zip, "%s/cars/coastal/build/coastal.zip", g_root);
    CHECK(drive_file_hash(zip, &hash) && drive_tested_set(c->dir, hash), "tested recorded");
    CHECK(library_state(c->dir) == LIBRARY_STATE_TESTED, "the driven build is the current one: Tested");
    write_file("cars/coastal/build/coastal.zip", "other bytes");
    CHECK(library_state(c->dir) == LIBRARY_STATE_VALID, "a new build was not driven: back to Valid");

    /* Packed: the zip made to share is still what the project holds; a later Check (the build after Write zip runs one) keeps the record */
    age("cars/coastal/mod.ini", 1000), age("cars/coastal/body.txt", 1000), age("cars/coastal", 1000), age("cars/coastal/build", 1000);
    CHECK(!library_packed_save(c->dir, "coastal-1.0.zip", 2500), "no zip, nothing to record");
    write_file("cars/coastal/build/coastal-1.0.zip", "shared bytes");
    CHECK(library_packed_save(c->dir, "coastal-1.0.zip", 2500) && library_state(c->dir) == LIBRARY_STATE_PACKED, "packed: %s", library_state_name(library_state(c->dir)));
    CHECK(library_check_save(c->dir, 0, 3000) && library_state(c->dir) == LIBRARY_STATE_PACKED, "a later Check keeps Packed");
    age("cars/coastal/body.txt", 2600);
    CHECK(library_state(c->dir) == LIBRARY_STATE_VALID, "a file changed after the zip was made: not Packed");
    age("cars/coastal/body.txt", 1000);
    write_file("cars/coastal/build/coastal-1.0.zip", "other shared bytes");
    CHECK(library_state(c->dir) == LIBRARY_STATE_VALID, "another zip under that name: not Packed");

    make("tracks/pine");
    write_file("tracks/pine/project.ini", "source=aw6\nid=pine\n");
    n = library_scan(g_root, rows, LIBRARY_MAX);
    const LibraryRow *im = find(rows, n, "pine");
    CHECK(im && im->kind == LIBRARY_KIND_TRACK && im->origin == LIBRARY_ORIGIN_IMPORTED && strcmp(library_origin_name(im->origin), "Imported") == 0, "an imported track says Imported");
    CHECK(strcmp(library_kind_name(LIBRARY_KIND_TRACK), "Track") == 0 && strcmp(library_origin_name(LIBRARY_ORIGIN_CLONE), "Clone") == 0 && strcmp(library_state_name(LIBRARY_STATE_TESTED), "Ready") == 0 && strcmp(library_state_name(LIBRARY_STATE_VALID), "Ready") == 0 && strcmp(library_state_name(LIBRARY_STATE_PACKED), "Delivered") == 0 && strcmp(library_state_name(LIBRARY_STATE_DRAFT), "Draft") == 0, "the words");

    /* the recently opened first, in that list's order (a path spelled another way counts too); the rest keep theirs */
    n = library_scan(g_root, rows, LIBRARY_MAX);
    char ring[600], hills[600];
    snprintf(ring, sizeof ring, "%s/tracks/../tracks/ring", g_root);
    snprintf(hills, sizeof hills, "%s/tracks/hills", g_root);
    const char *recent[3] = { ring, "/nowhere/else", hills };
    library_sort_recent(rows, n, recent, 3);
    CHECK(strcmp(rows[0].id, "ring") == 0 && strcmp(rows[1].id, "hills") == 0 && strcmp(rows[2].id, "coastal") == 0 && strcmp(rows[3].id, "dia-tweak") == 0 && strcmp(rows[4].id, "lap-tweak") == 0,
          "recent first: %s %s %s %s %s", rows[0].id, rows[1].id, rows[2].id, rows[3].id, rows[4].id);
    CHECK(library_row_is(&rows[1], hills) && !library_row_is(&rows[0], hills), "a row is its own folder and no other");
    /* one project's row, as the Library shows it: the project bar's label */
    LibraryRow one;
    char at[600];
    snprintf(at, sizeof at, "%s/tracks/whole", g_root);
    CHECK(library_row(at, &one) && one.origin == LIBRARY_ORIGIN_CLONE && strcmp(one.name, "Whole coast") == 0, "one row: a track kit");
    make("cars/f512tr"), make("cars/f512tr/studio"), write_file("cars/f512tr/mod.ini", "name=Copy\n"), write_file("cars/f512tr/studio/origin.ini", "origin=retouch\nbase=F512TR\n");
    make("tweaks/f512tr-tweak"), write_file("tweaks/f512tr-tweak/mod.ini", "name=Retouched\n");
    snprintf(at, sizeof at, "%s/cars/f512tr", g_root);
    CHECK(library_row(at, &one) && one.origin == LIBRARY_ORIGIN_RETOUCH && strcmp(one.name, "Retouched") == 0, "a working copy open: its tweak's row (%s)", one.name);
    snprintf(at, sizeof at, "%s/cars/empty", g_root);
    CHECK(!library_row(at, &one), "no project, no row");

    /* what changes a row's state is counted, so the bar reads it again only then */
    const unsigned before = library_changes();
    snprintf(at, sizeof at, "%s/tracks/hills", g_root);
    CHECK(library_check_save(at, 0, 5000) && library_changes() != before, "a Check is a change");

    /* the chosen row's line: what it starts from, its state and the last zip made to share */
    char line[256], want[256], day[16];
    const time_t made = 1800000000;
    strftime(day, sizeof day, "%Y-%m-%d", localtime(&made));
    char zipped[600];
    snprintf(zipped, sizeof zipped, "%s/cars/coastal", g_root);
    write_file("cars/coastal/build/coastal-1.0.zip", "shared bytes");
    CHECK(library_packed_save(zipped, "coastal-1.0.zip", (long)made), "packed again");
    LibraryRow shown;
    CHECK(library_row(zipped, &shown), "the row");
    library_detail(&shown, line, sizeof line);
    snprintf(want, sizeof want, "%s \xc2\xb7 last zip coastal-1.0.zip, %s", library_state_name(shown.state), day);
    CHECK(strcmp(line, want) == 0, "a project with a zip: %s", line);
    make("cars/based"), make("cars/based/studio"), write_file("cars/based/mod.ini", "name=Based\n"), write_file("cars/based/studio/origin.ini", "origin=clone\nbase=F512TR\n");
    snprintf(want, sizeof want, "%s/cars/based", g_root);
    CHECK(library_row(want, &shown), "the new row");
    library_detail(&shown, line, sizeof line);
    CHECK(strcmp(line, "from F512TR \xc2\xb7 Draft \xc2\xb7 no zip yet") == 0, "a clone never zipped: %s", line);
    make("cars/f430"), make("cars/f430/studio"), write_file("cars/f430/mod.ini", "name=Copy\n"), write_file("cars/f430/studio/origin.ini", "origin=retouch\nbase=F512TR\n");
    snprintf(want, sizeof want, "%s/cars/f430", g_root);
    CHECK(library_row(want, &shown), "a lone working copy");
    library_detail(&shown, line, sizeof line);
    CHECK(strncmp(line, "from F512TR ", 12) == 0, "a working copy names its original: %s", line);

    char cmd[300];
#ifndef _WIN32
    job_reads_the_last_asked();
#endif
    snprintf(cmd, sizeof cmd, "rm -rf %s", g_root);
    if (system(cmd) != 0) fprintf(stderr, "cleanup failed\n");
    if (g_fail == 0) puts("test_editor_library: ok");
    return g_fail != 0;
}
