/* The editor's session (editor/session.c, and the parts of editor/app.c that open, close and confirm): the recent projects keep their order, never
 * repeat, never pass RECENT_MAX and survive a save; a trace that changed has another fingerprint; an action asked for with unsaved changes waits
 * for Save / Discard / Cancel; Open wants a project in the folder and New wants none; a failed open leaves the project as it was. */
#include "app.h"
#include "formats/pbs.h"
#include "formats/png.h"
#include "formats/car_piece.h"
#include "formats/car_mask_codec.h"
#include "session.h"
#include "test.h"

#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[512];

static void path_in(char *out, size_t cap, const char *name)
{
    snprintf(out, cap, "%s/%s", root, name);
}

static void write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f != NULL) {
        fputs(text, f);
        fclose(f);
    }
}

static char *read_file(const char *path)
{
    static char text[4096];
    FILE *f = fopen(path, "r");
    size_t n = 0;
    if (f != NULL) {
        n = fread(text, 1, sizeof text - 1, f);
        fclose(f);
    }
    text[n] = '\0';
    return text;
}

static void cleanup_project(const char *dir)
{
    char f[600];
    static const char *const names[] = { "project.ini", "trace.json", "trace.json.tmp", "project.ini.tmp", "GENERIC.FAM" };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        snprintf(f, sizeof f, "%s/%s", dir, names[i]);
        remove(f);
    }
    rmdir(dir);
}

static void put(const char *name, const char *text)
{
    char p[700];
    path_in(p, sizeof p, name);
    FILE *f = fopen(p, "wb");
    if (f != NULL) fputs(text, f), fclose(f);
}

static void dir_in(const char *name)
{
    char p[700];
    path_in(p, sizeof p, name);
    mkdir(p, 0777);
}

#include "editor_session_trace.h"
#include "editor_session_app.h"
#include "editor_session_car.h"

/* the recent list of the start screen: one entry removed, a kind cleared, and "inside the workspace" (a folder under it, not one that only starts with its name) */
static void check_recent_manage(void)
{
    Recent r;
    memset(&r, 0, sizeof r);
    recent_push(&r, "/ws/cars/a", RECENT_CAR);
    recent_push(&r, "/ws/tracks/t", RECENT_TRACK);
    recent_push(&r, "/other/cars/b", RECENT_CAR);
    recent_push(&r, "/ws/cars/c", RECENT_CAR);               /* newest first: c, b, t, a */
    CHECK_EQ_INT(r.count, 4);
    recent_remove(&r, 1);                                    /* b */
    CHECK_EQ_INT(r.count, 3);
    CHECK(strcmp(r.dir[0], "/ws/cars/c") == 0 && strcmp(r.dir[1], "/ws/tracks/t") == 0 && strcmp(r.dir[2], "/ws/cars/a") == 0);
    CHECK(r.kind[0] == RECENT_CAR && r.kind[1] == RECENT_TRACK && r.kind[2] == RECENT_CAR);
    recent_remove(&r, 7);                                    /* no such entry: nothing */
    recent_remove(&r, -1);
    CHECK_EQ_INT(r.count, 3);
    recent_clear(&r, RECENT_CAR, "");                        /* the cars go, the track stays */
    CHECK_EQ_INT(r.count, 1);
    CHECK(strcmp(r.dir[0], "/ws/tracks/t") == 0 && r.kind[0] == RECENT_TRACK);
    recent_clear(&r, RECENT_CAR, "");
    CHECK_EQ_INT(r.count, 1);
    recent_clear(&r, RECENT_TRACK, "");
    CHECK_EQ_INT(r.count, 0);

    /* with the default workspace the Recent lists show only what is outside it: Clear forgets just those */
    recent_push(&r, "/ws/cars/a", RECENT_CAR);
    recent_push(&r, "/other/cars/b", RECENT_CAR);
    recent_push(&r, "/other/tracks/t", RECENT_TRACK);
    recent_clear(&r, RECENT_CAR, "/ws");
    CHECK_EQ_INT(r.count, 2);
    CHECK(strcmp(r.dir[0], "/other/tracks/t") == 0 && strcmp(r.dir[1], "/ws/cars/a") == 0);

    CHECK(recent_inside("/ws/cars/a", "/ws"));
    CHECK(recent_inside("/ws/cars/a", "/ws/"));              /* a slash at the end of the workspace is the same folder */
    CHECK(recent_inside("/ws", "/ws"));
    CHECK(!recent_inside("/ws-two/cars/a", "/ws"));          /* only the name starts the same */
    CHECK(!recent_inside("/other/cars/b", "/ws"));
    CHECK(recent_inside("/other/cars/b", ""));               /* no workspace: everything is inside */
    char real[600], link[700], kit[700];
    path_in(real, sizeof real, "rin-real");
    path_in(link, sizeof link, "rin-link");
    snprintf(kit, sizeof kit, "%s/cars", real);
    mkdir(real, 0777);
    mkdir(kit, 0777);
    CHECK(symlink(real, link) == 0);
    char here[800];
    snprintf(here, sizeof here, "%s/cars", real);
    CHECK(recent_inside(here, link));                        /* the workspace named through a link: the recent list holds real paths */
    unlink(link);
    rmdir(kit);
    rmdir(real);
}

static void check_recent(void)
{
    Recent r;
    memset(&r, 0, sizeof r);
    char name[16], dir[600];
    for (int i = 0; i < RECENT_MAX + 3; ++i) {
        snprintf(name, sizeof name, "p%d", i);
        path_in(dir, sizeof dir, name);
        recent_push(&r, dir, RECENT_TRACK);
    }
    CHECK_EQ_INT(r.count, RECENT_MAX);                       /* the oldest three fell off */
    path_in(dir, sizeof dir, "p10");
    CHECK(strcmp(r.dir[0], dir) == 0);                       /* the newest first */
    path_in(dir, sizeof dir, "p5");
    recent_push(&r, dir, RECENT_TRACK);                                    /* opened again: it moves to the front, no copy */
    CHECK(strcmp(r.dir[0], dir) == 0);
    CHECK_EQ_INT(r.count, RECENT_MAX);
    int copies = 0;
    for (int i = 0; i < r.count; ++i) copies += strcmp(r.dir[i], dir) == 0;
    CHECK_EQ_INT(copies, 1);
    recent_push(&r, "", RECENT_TRACK);                                     /* nothing */
    CHECK_EQ_INT(r.count, RECENT_MAX);

    char file[600];
    path_in(file, sizeof file, "recent.txt");
    CHECK(recent_save(&r, file));
    Recent back;
    recent_load(&back, file);
    CHECK_EQ_INT(back.count, r.count);
    for (int i = 0; i < r.count && i < back.count; ++i) CHECK(strcmp(back.dir[i], r.dir[i]) == 0);
    path_in(file, sizeof file, "none.txt");                  /* a missing file is an empty list */
    recent_load(&back, file);
    CHECK_EQ_INT(back.count, 0);
    path_in(file, sizeof file, "recent.txt");
    remove(file);
}

/* cars and tracks in one recent list: each keeps its kind through a push, a save and a load; an old list (no marks) is tracks */
static void check_recent_kinds(void)
{
    Recent r;
    memset(&r, 0, sizeof r);
    recent_push(&r, "/home/p/a-track", RECENT_TRACK);
    recent_push(&r, "/home/p/a-car", RECENT_CAR);
    recent_push(&r, "/home/p/b-track", RECENT_TRACK);
    CHECK_EQ_INT(r.count, 3);
    CHECK(strcmp(r.dir[1], "/home/p/a-car") == 0 && r.kind[1] == RECENT_CAR && r.kind[0] == RECENT_TRACK && r.kind[2] == RECENT_TRACK);
    recent_push(&r, "/home/p/a-car", RECENT_CAR);            /* opened again: to the front, its kind with it, no copy */
    CHECK(r.count == 3 && strcmp(r.dir[0], "/home/p/a-car") == 0 && r.kind[0] == RECENT_CAR && r.kind[1] == RECENT_TRACK);
    for (int i = 0; i < RECENT_MAX + 2; ++i) {               /* the oldest fall off, whatever they are */
        char dir[64];
        snprintf(dir, sizeof dir, "/home/p/n%d", i);
        recent_push(&r, dir, i % 2 ? RECENT_CAR : RECENT_TRACK);
    }
    CHECK_EQ_INT(r.count, RECENT_MAX);
    CHECK(r.kind[0] == RECENT_CAR && r.kind[1] == RECENT_TRACK);   /* n9 then n8 */
    char file[600];
    path_in(file, sizeof file, "mixed.txt");
    CHECK(recent_save(&r, file));
    Recent back;
    recent_load(&back, file);
    CHECK_EQ_INT(back.count, r.count);
    for (int i = 0; i < r.count && i < back.count; ++i) CHECK(strcmp(back.dir[i], r.dir[i]) == 0 && back.kind[i] == r.kind[i]);
    put("old.txt", "/home/p/old-one\n/home/p/old-two\n");     /* the first Studio's file: one folder a line */
    path_in(file, sizeof file, "old.txt");
    recent_load(&back, file);
    CHECK(back.count == 2 && back.kind[0] == RECENT_TRACK && back.kind[1] == RECENT_TRACK && strcmp(back.dir[1], "/home/p/old-two") == 0);
    put("odd.txt", "car\t\ncar\t/home/p/c\n/home/p/c\n");     /* an empty car line is skipped; the same folder twice is one */
    path_in(file, sizeof file, "odd.txt");
    recent_load(&back, file);
    CHECK(back.count == 1 && back.kind[0] == RECENT_CAR);
    remove(file);
    path_in(file, sizeof file, "old.txt");
    remove(file);
    path_in(file, sizeof file, "mixed.txt");
    remove(file);

    /* a car is present while its mod.ini is; a track while its project.ini is */
    dir_in("kitp");
    dir_in("kitp/model");
    put("kitp/mod.ini", "id=a\n");
    dir_in("trk");
    put("trk/project.ini", "id=t\n");
    char kit[700], trk[700];
    path_in(kit, sizeof kit, "kitp");
    path_in(trk, sizeof trk, "trk");
    CHECK(recent_present(kit, RECENT_CAR) && !recent_present(kit, RECENT_TRACK));
    CHECK(recent_present(trk, RECENT_TRACK) && !recent_present(trk, RECENT_CAR));
    CHECK(!recent_present("/home/p/nowhere", RECENT_CAR) && !recent_present("/home/p/nowhere", RECENT_TRACK));
    path_in(kit, sizeof kit, "kitp/mod.ini");
    remove(kit);
    path_in(kit, sizeof kit, "kitp/model");
    rmdir(kit);
    path_in(kit, sizeof kit, "kitp");
    rmdir(kit);
    path_in(trk, sizeof trk, "trk/project.ini");
    remove(trk);
    path_in(trk, sizeof trk, "trk");
    rmdir(trk);
}

int main(int argc, char **argv)
{
    const char *tmp = getenv("TMPDIR");
    snprintf(root, sizeof root, "%s/tnfs-editor-session-XXXXXX", tmp != NULL && tmp[0] != '\0' ? tmp : "/tmp");
    if (mkdtemp(root) == NULL) {
        fprintf(stderr, "no scratch folder\n");
        return 1;
    }
    check_recent();
    check_recent_manage();
    check_modified_trace();
    check_road_width();
    check_keys_file();
    check_side_keys_file();
    check_side_keys_app();
    check_side_values_apart();
    check_keys_app();
    check_surface_file();
    check_surface_app();
    check_app_flow();
    check_new_circuit_keeps_road();
    check_recent_kinds();
    check_kinds();
    check_kit_builds_on_open();
    check_export(argc > 2 ? argv[1] : NULL, argc > 2 ? argv[2] : NULL);
    check_mask_app();
    check_mask_texture_file();
    check_track_undo_title();
    check_car_history();
    check_free_keeps_stdin();
    check_installed_mod();
    rmdir(root);
    return TEST_REPORT();
}
