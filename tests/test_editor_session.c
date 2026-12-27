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

/* a trace kept as the app keeps the saved one (track_undo.h), and whether another is not it: what app_modified tells */
static const Project NO_PROJECT;
static void mark(TrackUndo *u, const Trace *t)
{
    CHECK(track_undo_open(u, &NO_PROJECT, t));
}
static int differs(TrackUndo *u, const Trace *t)
{
    return track_undo_modified(u, &NO_PROJECT, t);
}

static void check_modified_trace(void)
{
    TracePoint p[3] = { { .x = 0, .z = 0 }, { .x = 0, .z = 40 }, { .x = 5, .z = 80 } };
    Trace t = { p, 3, 40.0, NULL, 0, 0, 0, NULL, 0 };
    TrackUndo first;
    mark(&first, &t);
    CHECK(!differs(&first, &t));                             /* the same trace */
    p[1].x = 0.5;
    CHECK(differs(&first, &t));                              /* a point moved */
    p[1].x = 0;
    CHECK(!differs(&first, &t));                             /* and back */
    t.width = 42.0;
    CHECK(differs(&first, &t));                              /* the width */
    t.width = 40.0;
    t.count = 2;
    CHECK(differs(&first, &t));                              /* a point fewer */
    track_undo_free(&first);
}

static void check_road_width(void)
{
    CHECK(project_road_metres(40) == 10.0);                  /* the template's byte is a road of 10 m */
    CHECK(project_road_metres(PROJECT_WIDTH_MIN) == 2.0);
    CHECK(project_road_metres(PROJECT_WIDTH_MAX) == 30.0);
    CHECK(project_width_from_road(10.0) == 40.0);
    for (int byte = PROJECT_WIDTH_MIN; byte <= PROJECT_WIDTH_MAX; ++byte)
        CHECK(project_width_from_road(project_road_metres(byte)) == byte);   /* a quarter of a metre is one byte: nothing is lost */
    CHECK(project_width_from_road(10.1) == 40.4);            /* a value between two bytes converts exactly; the panel rounds it to a byte */
    CHECK(strstr(PROJECT_ROAD_TIP, "CD") == NULL);           /* the tip names no original game */
    CHECK(strstr(PROJECT_ROAD_TIP, "1/8") == NULL);          /* nor the byte's unit: that is in the docs */
    CHECK(strstr(PROJECT_ROAD_TIP, "Default 10 m") != NULL);
}

static void cleanup_project(const char *dir);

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

/* trace.json: version 1 (no keys) loads as it always did, version 2 has the road keys, a newer version or a key that is wrong is refused with its reason */
static void check_keys_file(void)
{
    char dir[600], trace[700], why[256];
    path_in(dir, sizeof dir, "keys");
    mkdir(dir, 0777);
    snprintf(trace, sizeof trace, "%s/trace.json", dir);
    char ini[700];
    snprintf(ini, sizeof ini, "%s/project.ini", dir);
    write_file(ini, "id=keys\nname=keys\nauthor=\nstem=KEYS\nart=GENERIC.FAM\nredistributable=1\n");
    Project proj;
    Trace t;

    write_file(trace, "{\n  \"version\": 1,\n  \"width\": 40.0,\n  \"points\": [[0, 0], [0, 100], [0, 200]]\n}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));
    CHECK_EQ_INT(t.key_count, 0);                            /* a version 1 file: no keys, the width is the project's */
    CHECK(t.width == 40.0 && t.count == 3);
    free(t.points);
    free(t.keys);

    /* keys are version 2's: a file with no version, or version 1, that has a "keys" array loads none (and is not refused for it) */
    write_file(trace, "{\"version\": 1, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 1, \"width_m\": 8.0}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));
    CHECK_EQ_INT(t.key_count, 0);
    free(t.points);
    free(t.keys);
    write_file(trace, "{\"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 9, \"width_m\": 8.0}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));   /* not even read: the bad point is no fault in a file without keys */
    CHECK_EQ_INT(t.key_count, 0);
    free(t.points);
    free(t.keys);

    write_file(trace, "{\"version\": 2, \"width\": 36.0, \"points\": [[0, 0], [0, 100], [0, 200]],\n \"keys\": [{\"point\": 2, \"width_m\": 14.0}, {\"point\": 1, \"width_m\": 8.25, \"bank\": 3}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));
    CHECK_EQ_INT(t.key_count, 2);
    CHECK(t.key_count == 2 && t.keys[0].point == 1 && t.keys[0].width_m == 8.25 && (t.keys[0].has & TRACE_KEY_WIDTH));   /* by point, a field of a later step ignored */
    CHECK(t.key_count == 2 && t.keys[1].point == 2 && t.keys[1].width_m == 14.0);
    TrackUndo with_keys;
    mark(&with_keys, &t);
    t.keys[1].width_m = 13.75;
    CHECK(differs(&with_keys, &t));                          /* a key's value */
    t.keys[1].width_m = 14.0;
    CHECK(!differs(&with_keys, &t));
    t.key_count = 1;
    CHECK(differs(&with_keys, &t));                          /* a key fewer */
    t.key_count = 2;

    CHECK(project_save_trace(dir, &t, why, sizeof why));     /* round trip: version 2 and the keys */
    CHECK(strstr(read_file(trace), "\"version\": 2") != NULL && strstr(read_file(trace), "\"keys\"") != NULL);
    Trace back;
    CHECK(project_open(dir, &proj, &back, why, sizeof why));
    CHECK(back.key_count == 2 && back.keys[0].point == 1 && back.keys[0].width_m == 8.25 && back.keys[1].width_m == 14.0);
    CHECK(!differs(&with_keys, &back));
    track_undo_free(&with_keys);
    free(back.points);
    free(back.keys);
    t.key_count = 0;
    CHECK(project_save_trace(dir, &t, why, sizeof why));     /* no keys: no "keys" in the file, still version 2 */
    CHECK(strstr(read_file(trace), "\"version\": 2") != NULL && strstr(read_file(trace), "\"keys\"") == NULL);
    free(t.points);
    free(t.keys);

    write_file(trace, "{\"version\": 9, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]]}\n");
    CHECK(!project_open(dir, &proj, &t, why, sizeof why));   /* a newer file is refused, not read as if it were this one */
    CHECK(strstr(why, "trace.json") != NULL && strstr(why, "version 8") != NULL && strstr(why, "newer") != NULL);

    write_file(trace, "{\"version\": 2, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 3, \"width_m\": 9}]}\n");
    CHECK(!project_open(dir, &proj, &t, why, sizeof why));
    CHECK(strstr(why, "trace.json") != NULL && strstr(why, "point 3") != NULL);
    write_file(trace, "{\"version\": 2, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 1, \"width_m\": 31}]}\n");
    CHECK(!project_open(dir, &proj, &t, why, sizeof why));
    CHECK(strstr(why, "trace.json") != NULL && strstr(why, "31") != NULL);
    write_file(trace, "{\"version\": 2, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 1, \"width_m\": 9}, {\"point\": 1, \"width_m\": 10}]}\n");
    CHECK(!project_open(dir, &proj, &t, why, sizeof why));
    CHECK(strstr(why, "twice") != NULL);
    write_file(trace, "{\"version\": 2, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 1}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));    /* a key with no value of this version is nothing */
    CHECK_EQ_INT(t.key_count, 0);
    free(t.points);
    free(t.keys);
    cleanup_project(dir);
}

/* trace.json version 3: the shoulder's surface of a road key, each side "verge" or "tarmac" (a side not written inherits). The writer says 3 only when a key
 * sets a surface, else 2, so a Studio that reads only 2 refuses a file whose surfaces it would lose on saving, and reads all the others */
static void check_surface_file(void)
{
    char dir[600], ini[700], trace[700], why[256];
    path_in(dir, sizeof dir, "surface");
    mkdir(dir, 0777);
    snprintf(ini, sizeof ini, "%s/project.ini", dir);
    snprintf(trace, sizeof trace, "%s/trace.json", dir);
    write_file(ini, "id=surface\nname=surface\nauthor=\nstem=SURF\nart=GENERIC.FAM\nredistributable=1\n");
    Project proj;
    Trace t;
    write_file(trace, "{\"version\": 3, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200], [0, 300]],\n \"keys\": [{\"point\": 1, \"shoulder_l_surface\": \"tarmac\"},"
                      " {\"point\": 2, \"width_m\": 9.0, \"shoulder_l_surface\": \"verge\", \"shoulder_r_surface\": \"tarmac\"}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));
    CHECK_EQ_INT(t.key_count, 2);
    if (t.key_count == 2) {
        CHECK(t.keys[0].has == TRACE_KEY_SHOULDER_SURFACE && t.keys[0].shoulder_l_surface == TRACE_SURFACE_TARMAC && t.keys[0].shoulder_r_surface == TRACE_SURFACE_INHERIT);
        CHECK(t.keys[1].has == (TRACE_KEY_WIDTH | TRACE_KEY_SHOULDER_SURFACE) && t.keys[1].width_m == 9.0 && t.keys[1].shoulder_l_surface == TRACE_SURFACE_VERGE &&
              t.keys[1].shoulder_r_surface == TRACE_SURFACE_TARMAC);
        TrackUndo print;
        mark(&print, &t);
        t.keys[0].shoulder_r_surface = TRACE_SURFACE_VERGE;
        CHECK(differs(&print, &t));                          /* a side's surface is part of the project */
        t.keys[0].shoulder_r_surface = TRACE_SURFACE_INHERIT;
        CHECK(!differs(&print, &t));
        CHECK(project_save_trace(dir, &t, why, sizeof why));
        const char *text = read_file(trace);
        CHECK(strstr(text, "\"version\": 3") != NULL && strstr(text, "\"shoulder_l_surface\": \"tarmac\"") != NULL &&
              strstr(text, "\"shoulder_r_surface\": \"tarmac\"") != NULL);
        Trace back;
        CHECK(project_open(dir, &proj, &back, why, sizeof why));   /* round trip */
        CHECK(back.key_count == 2 && !differs(&print, &back));
        track_undo_free(&print);
        free(back.points);
        free(back.keys);
        /* the surfaces gone (the width key stays): version 2 again */
        track_trace_key_set_surface(&t.keys, &t.key_count, &t.key_cap, 2, TRACK_GEN_LEFT, TRACE_SURFACE_INHERIT);
        track_trace_key_set_surface(&t.keys, &t.key_count, &t.key_cap, 2, TRACK_GEN_RIGHT, TRACE_SURFACE_INHERIT);
        track_trace_key_set_surface(&t.keys, &t.key_count, &t.key_cap, 1, TRACK_GEN_LEFT, TRACE_SURFACE_INHERIT);
        CHECK_EQ_INT(t.key_count, 1);
        CHECK(project_save_trace(dir, &t, why, sizeof why));
        text = read_file(trace);
        CHECK(strstr(text, "\"version\": 2") != NULL && strstr(text, "surface") == NULL && strstr(text, "\"width_m\": 9.00") != NULL);
    }
    free(t.points);
    free(t.keys);
    /* the longest key (every field this Studio writes) fits the reader's room for one key */
    write_file(trace, "{\"version\": 3, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 1, \"width_m\": 30.00, "
                      "\"shoulder_l_surface\": \"tarmac\", \"shoulder_r_surface\": \"tarmac\"}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));
    CHECK(t.key_count == 1 && t.keys[0].shoulder_r_surface == TRACE_SURFACE_TARMAC);
    free(t.points);
    free(t.keys);
    write_file(trace, "{\"version\": 3, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 1, \"shoulder_r_surface\": \"gravel\"}]}\n");
    CHECK(!project_open(dir, &proj, &t, why, sizeof why));   /* not a surface this version knows: refused, not read as the verge */
    CHECK(strstr(why, "trace.json") != NULL && strstr(why, "gravel") != NULL);
    write_file(trace, "{\"version\": 3, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 5, \"shoulder_l_surface\": \"tarmac\"}]}\n");
    CHECK(!project_open(dir, &proj, &t, why, sizeof why));
    CHECK(strstr(why, "point 5") != NULL);
    write_file(trace, "{\"version\": 2, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 1, \"shoulder_l_surface\": \"tarmac\"}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));    /* a surface is version 3's: a version 2 file has none */
    CHECK_EQ_INT(t.key_count, 0);
    free(t.points);
    free(t.keys);
    cleanup_project(dir);
}

/* dep87 part 2: an edit is on its point alone, so the value that held comes back on the point after it (a ramped value: and on the one before): the keys an
 * edit leaves are the edit's and those restoring ones; this finds a point's */
static TraceKey *key_on(App *a, int point)
{
    const int at = track_trace_key_find(a->trace.keys, a->trace.key_count, point);
    return at < 0 ? NULL : &a->trace.keys[at];
}

/* the editor: a side's surface set on a point is an unsaved change; the same again is none; inheriting both sides clears the key */
static void check_surface_app(void)
{
    char dir[600];
    path_in(dir, sizeof dir, "surfaced");
    mkdir(dir, 0777);
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(app_open(a, dir, "./tnfs", "", NULL));
    CHECK(!app_modified(a));
    app_set_point_surface(a, 2, TRACK_GEN_RIGHT, TRACE_SURFACE_TARMAC);
    CHECK(app_modified(a));
    CHECK(a->trace.key_count == 2 && key_on(a, 2) != NULL && key_on(a, 2)->shoulder_r_surface == TRACE_SURFACE_TARMAC && key_on(a, 3) != NULL);   /* and the verge back on 3 */
    CHECK(app_save(a));
    app_set_point_surface(a, 2, TRACK_GEN_RIGHT, TRACE_SURFACE_TARMAC);
    CHECK(!app_modified(a));                                 /* the same value: nothing changed */
    app_set_point_surface(a, 2, TRACK_GEN_RIGHT, TRACE_SURFACE_INHERIT);
    CHECK(app_modified(a) && a->trace.key_count == 1);
    app_set_point_surface(a, 3, TRACK_GEN_LEFT, TRACE_SURFACE_INHERIT);
    app_set_point_surface(a, 3, TRACK_GEN_RIGHT, TRACE_SURFACE_INHERIT);
    CHECK_EQ_INT(a->trace.key_count, 0);
    app_set_point_surface(a, 99, TRACK_GEN_LEFT, TRACE_SURFACE_TARMAC);   /* no such point: nothing */
    CHECK_EQ_INT(a->trace.key_count, 0);
    app_recompute(a);
    CHECK(a->road_made);
    /* no generic art given: the project's art is not Studio's current one, so a tarmac side has a Problems line; none without one */
    char note[APP_MSG];
    CHECK(!a->art_generic);
    CHECK(!app_tarmac_art_note(a, note, sizeof note));
    app_set_point_surface(a, 1, TRACK_GEN_LEFT, TRACE_SURFACE_TARMAC);
    CHECK(app_tarmac_art_note(a, note, sizeof note) && strstr(note, "asphalt shoulder") != NULL);
    app_set_point_surface(a, 1, TRACK_GEN_LEFT, TRACE_SURFACE_VERGE);   /* a key, but no tarmac in it */
    CHECK(!app_tarmac_art_note(a, note, sizeof note));
    app_free(a);
    free(a);
    cleanup_project(dir);

    /* opened with Studio's generic art: the project's copy is it, so no line */
    char generic[600];
    path_in(generic, sizeof generic, "generic.fam");
    FILE *g = fopen(generic, "wb");
    CHECK(g != NULL);
    if (g != NULL) fputs("FAMILY", g), fclose(g);
    path_in(dir, sizeof dir, "surfaced2");
    mkdir(dir, 0777);
    a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(app_open(a, dir, "./tnfs", "", generic));
    CHECK(a->art_generic);
    app_set_point_surface(a, 1, TRACK_GEN_LEFT, TRACE_SURFACE_TARMAC);
    CHECK(!app_tarmac_art_note(a, note, sizeof note));
    app_free(a);
    free(a);
    cleanup_project(dir);
    remove(generic);
}

/* the road's sides in trace.json (step 3, and the fence step's values: version 4), written only when a key has a value of a version past 2; every field of a
 * full key comes back (the writer grows its text, it never cuts a key short); each side value is in the fingerprint; values off their range are refused
 * naming the point */
static void check_side_keys_file(void)
{
    char dir[600], trace[700], ini[700], why[256];
    path_in(dir, sizeof dir, "sidekeys");
    mkdir(dir, 0777);
    snprintf(trace, sizeof trace, "%s/trace.json", dir);
    snprintf(ini, sizeof ini, "%s/project.ini", dir);
    write_file(ini, "id=sides\nname=sides\nauthor=\nstem=SIDE\nart=GENERIC.FAM\nredistributable=1\n");
    Project proj;
    Trace t;
    write_file(trace, "{\"version\": 4, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200], [0, 300]],\n \"keys\": [\n"
                      "  {\"point\": 1, \"width_m\": 12.5, \"shoulder_l_m\": 4.25, \"shoulder_r_m\": 0, \"barrier_l_m\": 6, \"barrier_r_m\": 12.75,"
                      " \"wall_l\": \"hard\", \"wall_r\": \"soft\", \"fence_l\": false, \"fence_r\": true, \"bank_deg\": -27.5,"
                      " \"fence_height\": \"tall\", \"fence_art\": \"rail\", \"barrier_l_custom\": true, \"barrier_r_custom\": true},\n"
                      "  {\"point\": 3, \"wall_r\": \"hard\"}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));
    if (t.key_count != 2) { fprintf(stderr, "side keys: %s\n", why); CHECK(0); cleanup_project(dir); return; }
    const TraceKey *k = &t.keys[0];
    const unsigned all = TRACE_KEY_WIDTH | TRACE_KEY_SIDE(TRACE_SIDE_SHOULDER, 0) | TRACE_KEY_SIDE(TRACE_SIDE_SHOULDER, 1) | TRACE_KEY_SIDE(TRACE_SIDE_BARRIER, 0) |
                         TRACE_KEY_SIDE(TRACE_SIDE_BARRIER, 1) | TRACE_KEY_SIDE(TRACE_SIDE_WALL, 0) | TRACE_KEY_SIDE(TRACE_SIDE_WALL, 1) |
                         TRACE_KEY_SIDE(TRACE_SIDE_FENCE, 0) | TRACE_KEY_SIDE(TRACE_SIDE_FENCE, 1) | TRACE_KEY_BANK | TRACE_KEY_FENCE_HEIGHT | TRACE_KEY_FENCE_ART |
                         TRACE_KEY_BARRIER_CUSTOM(0) | TRACE_KEY_BARRIER_CUSTOM(1);
    CHECK(k->point == 1 && k->has == all && k->width_m == 12.5 && k->bank_deg == -27.5);
    CHECK(k->side[TRACE_SIDE_SHOULDER][0] == 4.25 && k->side[TRACE_SIDE_SHOULDER][1] == 0 && k->side[TRACE_SIDE_BARRIER][0] == 6 && k->side[TRACE_SIDE_BARRIER][1] == 12.75);
    CHECK(k->side[TRACE_SIDE_WALL][0] == TRACK_GEN_WALL_HARD && k->side[TRACE_SIDE_WALL][1] == TRACK_GEN_WALL_SOFT);
    CHECK(k->side[TRACE_SIDE_FENCE][0] == 0 && k->side[TRACE_SIDE_FENCE][1] == 1);
    CHECK(t.keys[1].point == 3 && t.keys[1].has == TRACE_KEY_SIDE(TRACE_SIDE_WALL, 1) && t.keys[1].side[TRACE_SIDE_WALL][1] == TRACK_GEN_WALL_HARD);   /* sides only: a key */

    TrackUndo print;   /* every side value is a change to save */
    mark(&print, &t);
    for (int f = 0; f < TRACE_SIDE_FIELDS; ++f)
        for (int side = 0; side < 2; ++side) {
            const double was = t.keys[0].side[f][side];
            t.keys[0].side[f][side] = was + 1;
            CHECK(differs(&print, &t));
            t.keys[0].side[f][side] = was;
        }
    CHECK(!differs(&print, &t));
    t.keys[0].bank_deg = -27;   /* the bank too */
    CHECK(differs(&print, &t));
    t.keys[0].bank_deg = -27.5;
    t.keys[0].fence_tall = 0;   /* and the fence step's */
    CHECK(differs(&print, &t));
    t.keys[0].fence_tall = 1;

    CHECK(project_save_trace(dir, &t, why, sizeof why));   /* round trip of the full key: version 4, every field */
    const char *text = read_file(trace);
    CHECK(strstr(text, "\"version\": 4") != NULL);
    static const char *const FIELDS[] = { "\"width_m\": 12.50", "\"shoulder_l_m\": 4.25", "\"shoulder_r_m\": 0.00", "\"barrier_l_m\": 6.00", "\"barrier_r_m\": 12.75",
                                          "\"wall_l\": \"hard\"", "\"wall_r\": \"soft\"", "\"fence_l\": false", "\"fence_r\": true", "\"bank_deg\": -27.50",
                                          "\"fence_height\": \"tall\"", "\"fence_art\": \"rail\"", "\"barrier_l_custom\": true", "\"barrier_r_custom\": true}" };
    for (size_t i = 0; i < sizeof FIELDS / sizeof FIELDS[0]; ++i) {
        if (strstr(text, FIELDS[i]) == NULL) fprintf(stderr, "not written: %s\n%s\n", FIELDS[i], text);
        CHECK(strstr(text, FIELDS[i]) != NULL);
    }
    Trace back;
    CHECK(project_open(dir, &proj, &back, why, sizeof why));
    CHECK(back.key_count == 2 && !differs(&print, &back));
    track_undo_free(&print);
    free(back.points);
    free(back.keys);

    track_trace_key_clear_side(t.keys, &t.key_count, 3, TRACE_SIDE_WALL, 1);   /* only a width left: version 2 again, no side field */
    for (int f = 0; f < TRACE_SIDE_FIELDS; ++f)
        for (int side = 0; side < 2; ++side) track_trace_key_clear_side(t.keys, &t.key_count, 1, f, side);
    track_trace_key_clear_bank(t.keys, &t.key_count, 1);
    static const unsigned FENCE[] = { TRACE_KEY_FENCE_HEIGHT, TRACE_KEY_FENCE_ART, TRACE_KEY_BARRIER_CUSTOM(0), TRACE_KEY_BARRIER_CUSTOM(1) };
    for (size_t b = 0; b < sizeof FENCE / sizeof FENCE[0]; ++b) track_trace_key_clear_fence(t.keys, &t.key_count, 1, FENCE[b]);
    CHECK(t.key_count == 1 && t.keys[0].has == TRACE_KEY_WIDTH);
    CHECK(project_save_trace(dir, &t, why, sizeof why));
    CHECK(strstr(read_file(trace), "\"version\": 2") != NULL && strstr(read_file(trace), "_l") == NULL && strstr(read_file(trace), "bank") == NULL);
    CHECK(track_trace_key_set_bank(&t.keys, &t.key_count, &t.key_cap, 2, 8.0));   /* a bank alone is version 3 */
    CHECK(project_save_trace(dir, &t, why, sizeof why));
    CHECK(strstr(read_file(trace), "\"version\": 3") != NULL && strstr(read_file(trace), "{\"point\": 2, \"bank_deg\": 8.00}") != NULL);
    free(t.points);
    free(t.keys);

    /* side fields are version 3's: a version 2 file that has them reads them as nothing */
    write_file(trace, "{\"version\": 2, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 1, \"wall_l\": \"hard\", \"bank_deg\": 10}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));
    CHECK_EQ_INT(t.key_count, 0);
    free(t.points);
    free(t.keys);
    write_file(trace, "{\"version\": 2, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [{\"point\": 1, \"bank_deg\": 99}]}\n");
    CHECK(project_open(dir, &proj, &t, why, sizeof why));   /* a bank alone in version 2: not read, not refused (even out of range) */
    CHECK_EQ_INT(t.key_count, 0);
    free(t.points);
    free(t.keys);

    static const struct { const char *key, *words; } BAD[] = {
        { "{\"point\": 1, \"shoulder_r_m\": 20.5}", "right shoulder" }, { "{\"point\": 2, \"barrier_l_m\": -1}", "left barrier" },
        { "{\"point\": 1, \"wall_l\": \"bouncy\"}", "wall_l" }, { "{\"point\": 1, \"fence_r\": 1}", "fence_r" },
        { "{\"point\": 5, \"fence_r\": true}", "point 5" },
        /* a point past any int is refused before it is made one (UBSan: the cast of inf), and a value that is no number is refused by name, not dropped */
        { "{\"point\": 1e999, \"fence_r\": true}", "on point inf" }, { "{\"point\": -1e999, \"barrier_l_m\": 3}", "on point -inf" },
        { "{\"point\": 1, \"shoulder_l_m\": \"abc\"}", "shoulder_l_m" }, { "{\"point\": 2, \"barrier_r_m\": null}", "barrier_r_m" },
        { "{\"point\": 1, \"width_m\": \"abc\"}", "width_m" },
        { "{\"point\": 1, \"bank_deg\": 60.5}", "point 1 banks 60.5" }, { "{\"point\": 7, \"bank_deg\": 5}", "point 7" },
        { "{\"point\": 1, \"bank_deg\": \"steep\"}", "bank_deg" }, { "{\"point\": 1, \"bank_deg\": null}", "bank_deg" },
        { "{\"point\": 1, \"bank_deg\": 1e999}", "point 1 banks inf" },
    };
    for (size_t b = 0; b < sizeof BAD / sizeof BAD[0]; ++b) {
        char json[400];
        snprintf(json, sizeof json, "{\"version\": 3, \"width\": 40.0, \"points\": [[0, 0], [0, 100], [0, 200]], \"keys\": [%s]}\n", BAD[b].key);
        write_file(trace, json);
        CHECK(!project_open(dir, &proj, &t, why, sizeof why));
        if (strstr(why, "trace.json") == NULL || strstr(why, BAD[b].words) == NULL) fprintf(stderr, "bad %zu: %s\n", b, why);
        CHECK(strstr(why, "trace.json") != NULL && strstr(why, BAD[b].words) != NULL);
    }
    cleanup_project(dir);
}

/* the editor's side values (step 3): a value set on a point is an unsaved change and saves; widths are kept to a quarter of a metre and to 0..20 m, a
 * kind to hard or soft, a fence to on or off; the same value again is no change; clearing it is one */
static void check_side_keys_app(void)
{
    char dir[600];
    path_in(dir, sizeof dir, "sidekeyed");
    mkdir(dir, 0777);
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(app_open(a, dir, "./tnfs", "", NULL));
    CHECK(!app_modified(a));
    app_set_point_side(a, 2, TRACE_SIDE_SHOULDER, TRACK_GEN_RIGHT, 4.1);
    CHECK(app_modified(a));
    CHECK(a->trace.key_count == 3 && key_on(a, 2) != NULL && key_on(a, 2)->side[TRACE_SIDE_SHOULDER][TRACK_GEN_RIGHT] == 4.0);   /* 4.1 is 4 m; the 3 m back on 1 and 3 */
    CHECK(key_on(a, 1) != NULL && key_on(a, 3) != NULL);
    CHECK(app_save(a));
    CHECK(!app_modified(a));
    app_set_point_side(a, 2, TRACE_SIDE_SHOULDER, TRACK_GEN_RIGHT, 4.0);
    CHECK(!app_modified(a));                                 /* the same value: nothing changed */
    app_set_point_side(a, 2, TRACE_SIDE_BARRIER, TRACK_GEN_LEFT, 99);
    CHECK(key_on(a, 2)->side[TRACE_SIDE_BARRIER][TRACK_GEN_LEFT] == TRACE_SIDE_MAX_M);   /* kept to the range */
    app_set_point_side(a, 2, TRACE_SIDE_BARRIER, TRACK_GEN_LEFT, -3);
    CHECK(key_on(a, 2)->side[TRACE_SIDE_BARRIER][TRACK_GEN_LEFT] == 0);
    app_set_point_side(a, 3, TRACE_SIDE_WALL, TRACK_GEN_LEFT, 7);   /* anything but hard is soft; anything but off is on */
    app_set_point_side(a, 3, TRACE_SIDE_FENCE, TRACK_GEN_RIGHT, 0.4);
    CHECK(key_on(a, 3) != NULL && key_on(a, 3)->side[TRACE_SIDE_WALL][TRACK_GEN_LEFT] == TRACK_GEN_WALL_SOFT &&
          key_on(a, 3)->side[TRACE_SIDE_FENCE][TRACK_GEN_RIGHT] == 1);
    app_set_point_side(a, a->trace.count, TRACE_SIDE_FENCE, TRACK_GEN_RIGHT, 0);   /* no such point: nothing */
    app_set_point_side(a, 3, TRACE_SIDE_FIELDS, TRACK_GEN_RIGHT, 0);   /* no such value: nothing */
    CHECK_EQ_INT(a->trace.key_count, 3);
    CHECK(app_save(a));
    app_clear_point_side(a, 3, TRACE_SIDE_WALL, TRACK_GEN_LEFT);
    CHECK(app_modified(a) && a->trace.key_count == 3);
    app_clear_point_side(a, 3, TRACE_SIDE_FENCE, TRACK_GEN_RIGHT);
    CHECK(key_on(a, 3) != NULL && !(key_on(a, 3)->has & TRACE_KEY_SIDE(TRACE_SIDE_FENCE, TRACK_GEN_RIGHT)));   /* that value is gone from it */
    CHECK(app_save(a));
    app_clear_point_side(a, 3, TRACE_SIDE_FENCE, TRACK_GEN_RIGHT);
    CHECK(!app_modified(a));                                 /* nothing to clear: no change */
    app_free(a);
    free(a);
    cleanup_project(dir);
}

/* every side value on its own: with all eight set on a point (and a width and a surface beside them), setting or clearing one changes only its bit and
 * its value, never the other side's or another field's (a Left / Right swap or an "Inherit again" that clears the wrong one would show here); and the
 * App keeps each point's side values as the keys make them (point_sides, made with the road, not each frame), the inherited ones too */
static void check_side_values_apart(void)
{
    char dir[600];
    path_in(dir, sizeof dir, "sideapart");
    mkdir(dir, 0777);
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(app_open(a, dir, "./tnfs", "", NULL));
    const int P = 1;
    app_set_point_width(a, P, 12.0);
    app_set_point_surface(a, P, TRACK_GEN_LEFT, TRACE_SURFACE_TARMAC);
    double want[TRACE_SIDE_FIELDS][2];
    for (int f = 0; f < TRACE_SIDE_FIELDS; ++f)
        for (int side = 0; side < 2; ++side) {
            want[f][side] = f == TRACE_SIDE_WALL ? (side ? TRACK_GEN_WALL_HARD : TRACK_GEN_WALL_SOFT) : f == TRACE_SIDE_FENCE ? side : 1.0 + f * 2 + side;
            app_set_point_side(a, P, f, side, want[f][side]);
        }
    for (int f = 0; f < TRACE_SIDE_FIELDS; ++f)
        for (int side = 0; side < 2; ++side) {
            const int at = track_trace_key_find(a->trace.keys, a->trace.key_count, P);
            CHECK(at >= 0);
            if (at < 0) break;
            const TraceKey before = a->trace.keys[at];
            app_clear_point_side(a, P, f, side);
            const TraceKey *k = &a->trace.keys[track_trace_key_find(a->trace.keys, a->trace.key_count, P)];
            CHECK_EQ_INT((int)(before.has ^ k->has), (int)TRACE_KEY_SIDE(f, side));   /* only its bit went */
            CHECK(k->width_m == before.width_m && k->shoulder_l_surface == before.shoulder_l_surface && k->shoulder_r_surface == before.shoulder_r_surface);
            for (int g = 0; g < TRACE_SIDE_FIELDS; ++g)
                for (int s2 = 0; s2 < 2; ++s2)
                    if (g != f || s2 != side) CHECK(k->side[g][s2] == want[g][s2]);
            const double other = f == TRACE_SIDE_WALL || f == TRACE_SIDE_FENCE ? 1 - want[f][side] : want[f][side] + 0.5;
            app_set_point_side(a, P, f, side, other);
            k = &a->trace.keys[track_trace_key_find(a->trace.keys, a->trace.key_count, P)];
            CHECK(k->has == before.has && k->side[f][side] == other);   /* back, with its new value alone */
            for (int g = 0; g < TRACE_SIDE_FIELDS; ++g)
                for (int s2 = 0; s2 < 2; ++s2)
                    if (g != f || s2 != side) CHECK(k->side[g][s2] == want[g][s2]);
            want[f][side] = other;
        }
    app_recompute(a);
    CHECK(a->road_made && a->point_sides != NULL && a->point_count == a->trace.count);
    if (a->road_made && a->point_sides != NULL) {
        double (*fresh)[TRACE_SIDE_FIELDS][2] = malloc(sizeof *fresh * (size_t)a->trace.count);
        CHECK(fresh != NULL);
        if (fresh != NULL) {
            track_trace_point_sides(a->trace.points, a->trace.count, a->trace.keys, a->trace.key_count, fresh);
            CHECK(memcmp(fresh, a->point_sides, sizeof *fresh * (size_t)a->trace.count) == 0);
            CHECK(a->point_sides[P][TRACE_SIDE_SHOULDER][TRACK_GEN_RIGHT] == want[TRACE_SIDE_SHOULDER][TRACK_GEN_RIGHT]);
            free(fresh);
        }
    }
    app_free(a);
    free(a);
    cleanup_project(dir);
}

/* the editor: a key set on a point is an unsaved change, it saves, clearing it is another, the keys stay on their points when points come and go,
 * and the width is clamped to the road's range and to a quarter of a metre */
static void check_keys_app(void)
{
    char dir[600];
    path_in(dir, sizeof dir, "keyed");
    mkdir(dir, 0777);
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(app_open(a, dir, "./tnfs", "", NULL));
    CHECK(!app_modified(a));
    app_set_point_width(a, 2, 14.1);
    CHECK(app_modified(a));
    CHECK_EQ_INT(a->trace.key_count, 3);                     /* the edit on point 2 and the road's width back on 1 and 3 */
    CHECK(key_on(a, 2) != NULL && key_on(a, 2)->width_m == 14.0);   /* 14.1 is 14 m: a quarter of a metre is a byte */
    CHECK(app_save(a));
    CHECK(!app_modified(a));
    app_set_point_width(a, 2, 14.0);
    CHECK(!app_modified(a));                                 /* the same value: nothing changed */
    app_set_point_width(a, 3, 99.0);
    CHECK(key_on(a, 3) != NULL && key_on(a, 3)->width_m == 30.0);       /* clamped to the road's range */
    app_set_point_width(a, 4, 0.5);
    CHECK(key_on(a, 4) != NULL && key_on(a, 4)->width_m == 2.0);
    for (int i = 0; i < a->trace.count; ++i)
        if (i != 2) app_clear_point_width(a, i);             /* the edit's own key and its restoring ones go; point 2's stays */
    CHECK_EQ_INT(a->trace.key_count, 1);
    app_set_point_bank(a, 2, 12.34);                         /* the bank: a tenth of a degree, on the width's key */
    CHECK(key_on(a, 2)->has == (TRACE_KEY_WIDTH | TRACE_KEY_BANK) && key_on(a, 2)->bank_deg == 12.3 && key_on(a, 1) != NULL && key_on(a, 3) != NULL);   /* level back on 1 and 3 */
    CHECK(app_save(a));
    app_set_point_bank(a, 2, 12.3);
    CHECK(!app_modified(a));                                 /* the same value: nothing changed */
    app_set_point_bank(a, 1, -75);
    CHECK(key_on(a, 1)->bank_deg == -TRACE_BANK_INPUT_MAX_DEG && (key_on(a, 1)->has & TRACE_KEY_BANK));   /* clamped to the input's */
    app_recompute(a);   /* the Points column's values: each point's bank as the keys make it */
    CHECK(a->point_bank != NULL && a->point_count > 2 && a->point_bank[0] == 0 && a->point_bank[1] == -60 && a->point_bank[2] == 12.3);
    for (int i = 0; i < a->trace.count; ++i) app_clear_point_bank(a, i);   /* the edits' keys and their restoring ones */
    CHECK(app_modified(a) && a->trace.key_count == 1 && a->trace.keys[0].has == TRACE_KEY_WIDTH);
    CHECK(app_save(a));
    a->selected = 1;
    app_insert_point(a);                                     /* a point after 1: the key on 2 is on 3 now */
    CHECK(a->trace.key_count == 1 && a->trace.keys[0].point == 3);
    a->selected = 3;
    app_remove_point(a);                                     /* its point is gone, the key with it */
    CHECK_EQ_INT(a->trace.key_count, 0);
    app_recompute(a);
    CHECK(a->road_made);
    app_free(a);
    free(a);
    cleanup_project(dir);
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

/* New > Circuit on a folder that holds a road and no project.ini (no workspace: the folder is picked): the road is the player's, and it stays */
static void check_new_circuit_keeps_road(void)
{
    static const char ROAD[] = "{\n  \"version\": 2,\n  \"width\": 40.0,\n  \"points\": [\n    [0, 0],\n    [0, 400],\n    [400, 400],\n    [400, 0]\n  ]\n}\n";
    char dir[600], trace[700];
    path_in(dir, sizeof dir, "kept");
    mkdir(dir, 0777);
    snprintf(trace, sizeof trace, "%s/trace.json", dir);
    write_file(trace, ROAD);
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    a->new_circuit = 1;
    CHECK(app_new_project(a, dir));
    CHECK(strcmp(read_file(trace), ROAD) == 0);
    app_free(a);
    free(a);
    cleanup_project(dir);
}

static void check_app_flow(void)
{
    char one[600], two[600], three[600];
    path_in(one, sizeof one, "one");
    path_in(two, sizeof two, "two");
    path_in(three, sizeof three, "three");
    mkdir(one, 0777);
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(app_open(a, one, "./tnfs", "", NULL));
    CHECK(a->race_look.reflections && a->race_look.car_colours && a->race_look.soft_shadow && a->race_look.texture_filter && a->race_look.scale == 2);   /* T6: all on, full detail */
    char recent[600];
    path_in(recent, sizeof recent, "recent.txt");
    app_keep_recent(a, recent);
    CHECK_EQ_INT(a->recent.count, 1);                        /* the project that is open */

    /* nothing unsaved: an action goes at once, but leaving Studio is always asked (Esc, Cmd+Q and the window's close all come as a quit) */
    CHECK(!app_modified(a));
    app_ask(a, APP_ACT_QUIT, "");
    CHECK_EQ_INT(a->go, APP_ACT_NONE);
    CHECK_EQ_INT(a->confirm, APP_ACT_QUIT);
    app_answer(a, APP_ANSWER_CANCEL);                        /* "Cancel": Studio stays */
    CHECK_EQ_INT(a->confirm, APP_ACT_NONE);
    CHECK_EQ_INT(a->go, APP_ACT_NONE);
    app_ask(a, APP_ACT_QUIT, "");
    app_answer(a, APP_ANSWER_DISCARD);                       /* "Quit": nothing to save, so it goes */
    CHECK_EQ_INT(a->go, APP_ACT_QUIT);
    CHECK_EQ_INT(a->confirm, APP_ACT_NONE);
    a->go = APP_ACT_NONE;
    app_ask(a, APP_ACT_MAIN, "");
    CHECK_EQ_INT(a->go, APP_ACT_MAIN);                       /* the other actions are not asked when nothing is unsaved */
    a->go = APP_ACT_NONE;

    /* a point added: unsaved; the action waits, and a second one asked meanwhile is dropped */
    app_add_point(a);
    CHECK(app_modified(a));
    app_ask(a, APP_ACT_QUIT, "");
    CHECK_EQ_INT(a->go, APP_ACT_NONE);
    CHECK_EQ_INT(a->confirm, APP_ACT_QUIT);
    app_ask(a, APP_ACT_NEW, "");
    CHECK_EQ_INT(a->confirm, APP_ACT_QUIT);
    app_answer(a, APP_ANSWER_CANCEL);                        /* cancel: nothing happens, still unsaved */
    CHECK_EQ_INT(a->confirm, APP_ACT_NONE);
    CHECK_EQ_INT(a->go, APP_ACT_NONE);
    CHECK(app_modified(a));
    app_ask(a, APP_ACT_OPEN, "");
    app_answer(a, APP_ANSWER_DISCARD);                       /* discard: goes on, the file is as it was */
    CHECK_EQ_INT(a->go, APP_ACT_OPEN);
    CHECK_EQ_INT(a->confirm, APP_ACT_NONE);
    a->go = APP_ACT_NONE;
    app_ask(a, APP_ACT_RECENT, two);
    app_answer(a, APP_ANSWER_SAVE);                          /* save: written, goes on with the path it was asked with */
    CHECK_EQ_INT(a->go, APP_ACT_RECENT);
    CHECK(strcmp(a->go_path, two) == 0);
    CHECK(!app_modified(a));
    a->go = APP_ACT_NONE;

    /* the verge material changed: unsaved like a point is; Save writes edge= to project.ini and a reopened project has it */
    snprintf(a->project.edge, sizeof a->project.edge, "sand");
    CHECK(app_modified(a));
    CHECK(app_save(a));
    CHECK(!app_modified(a));
    CHECK(app_open_project(a, one));
    CHECK(strcmp(a->project.edge, "sand") == 0 && !app_modified(a));

    /* the Gameplay step's keys: unsaved until Save, kept by a reopened project; road, ground and "races as" start the records anew, the times and length do not */
    CHECK(strcmp(a->project.road, "asphalt") == 0 && a->project.traits_from[0] == '\0' && !app_records_change(a));
    snprintf(a->project.times, sizeof a->project.times, "day,night");
    snprintf(a->project.length, sizeof a->project.length, "9 mi");
    CHECK(app_modified(a) && !app_records_change(a));
    snprintf(a->project.road, sizeof a->project.road, "dirt");
    CHECK(app_records_change(a));
    snprintf(a->project.road, sizeof a->project.road, "asphalt");
    snprintf(a->project.traits_from, sizeof a->project.traits_from, "coastal");
    CHECK(app_records_change(a));
    CHECK(app_save(a) && !app_modified(a) && !app_records_change(a));
    CHECK(app_open_project(a, one));
    CHECK(strcmp(a->project.traits_from, "coastal") == 0 && strcmp(a->project.times, "day,night") == 0 && strcmp(a->project.length, "9 mi") == 0);
    CHECK(!app_modified(a));

    /* port (studio P2): the traits keys: each unsaved until Save, part of the records' print, kept by a reopened project */
    struct {
        char *value;
        size_t cap;
        const char *word;
    } const own[] = { { a->project.traffic, sizeof a->project.traffic, "no" }, { a->project.police, sizeof a->project.police, "yes" },
                      { a->project.ground, sizeof a->project.ground, "sand" }, { a->project.sound_gravel, sizeof a->project.sound_gravel, "yes" },
                      { a->project.sound_water, sizeof a->project.sound_water, "no" }, { a->project.rally_dust, sizeof a->project.rally_dust, "yes" } };
    for (size_t i = 0; i < sizeof own / sizeof own[0]; ++i) {
        CHECK(own[i].value[0] == '\0' && !app_records_change(a));
        snprintf(own[i].value, own[i].cap, "%s", own[i].word);
        CHECK(app_modified(a) && app_records_change(a));
        CHECK(app_save(a) && !app_modified(a) && !app_records_change(a));
    }
    CHECK(app_open_project(a, one) && !app_modified(a));
    for (size_t i = 0; i < sizeof own / sizeof own[0]; ++i) CHECK(strcmp(own[i].value, own[i].word) == 0);
    char refused[APP_MSG];
    CHECK(!project_set_key(one, "traffic", "maybe", refused, sizeof refused) && strstr(refused, "yes or no") != NULL);
    CHECK(!project_set_key(one, "ground", "snow", refused, sizeof refused) && strstr(refused, "verge, dirt, sand or grass") != NULL);

    /* port (police_car): the track's police cars: unsaved until Save, kept by a reopened project; four long ids fit, and they are not of the records */
    static const char FOUR[] = "police-car-with-a-long-name-0001,police-car-with-a-long-name-0002,police-car-with-a-long-name-0003,police-car-with-a-long-name-0004";
    snprintf(a->project.police_car, sizeof a->project.police_car, "%s", FOUR);
    CHECK(app_modified(a) && !app_records_change(a));
    CHECK(app_save(a) && !app_modified(a));
    CHECK(app_open_project(a, one) && strcmp(a->project.police_car, FOUR) == 0);
    CHECK(!project_set_key(one, "police_car", "Cop", refused, sizeof refused) && strstr(refused, "ids") != NULL);

    /* port (P12): where the stage starts and finishes and its split points: unsaved until Save, part of the records' print, kept by a reopened project */
    struct {
        char *value;
        size_t cap;
        const char *word;
    } const lines[] = { { a->project.start, sizeof a->project.start, "200" }, { a->project.run_off, sizeof a->project.run_off, "90" },
                        { a->project.splits, sizeof a->project.splits, "10,30,50,90" } };
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i) {
        CHECK(lines[i].value[0] == '\0' && !app_records_change(a));
        snprintf(lines[i].value, lines[i].cap, "%s", lines[i].word);
        CHECK(app_modified(a) && app_records_change(a));
        CHECK(app_save(a) && !app_modified(a) && !app_records_change(a));
    }
    CHECK(app_open_project(a, one) && !app_modified(a));
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i) CHECK(strcmp(lines[i].value, lines[i].word) == 0);
    /* a start past what the road holds: the editor says the road is too short, as for one under the CD's lines */
    snprintf(a->project.start, sizeof a->project.start, "1900");
    a->dirty = 1, app_recompute(a);
    CHECK(a->stage_short && strstr(a->stage_text, "point 1900") != NULL);
    snprintf(a->project.start, sizeof a->project.start, "200");
    a->dirty = 1, app_recompute(a);
    CHECK(!project_set_key(one, "start", "31", refused, sizeof refused) && strstr(refused, "32 to 2000") != NULL);
    CHECK(!project_set_key(one, "run_off", "59", refused, sizeof refused) && strstr(refused, "60 to 2000") != NULL);
    CHECK(!project_set_key(one, "splits", "20,20,60,80", refused, sizeof refused) && strstr(refused, "four rising") != NULL);
    CHECK(!project_set_key(one, "splits", "20,40,60,", refused, sizeof refused));

    /* Open wants a project; New wants none */
    CHECK(!app_open_project(a, two));                        /* no project.ini there yet */
    CHECK(strstr(a->status, "no project") != NULL);
    CHECK(strcmp(a->dir, one) == 0);                         /* the project is as it was */
    mkdir(two, 0777);
    CHECK(!app_open_project(a, two));                        /* an empty folder */
    CHECK(app_new_project(a, two));                          /* New makes the project there */
    CHECK(strcmp(a->dir, two) == 0);
    app_recompute(a);                                        /* a straight born at the shortest stage the game races: nothing red, nothing amber */
    CHECK(a->road_made && !a->stage_short && a->stage_text[0] == '\0' && a->summary_count == 0 && a->problem_count == 0);
    CHECK(a->trace.count == project_start_points() && a->trace.points[a->trace.count - 1].z == track_trace_stage_min_length());
    CHECK(a->trace.points[1].z - a->trace.points[0].z <= PROJECT_START_GAP);
    a->trace.points[a->trace.count - 1].z -= 30.0;           /* shorter by a few nodes: too short, said with what it needs */
    a->dirty = 1;
    app_recompute(a);
    CHECK(a->road_made && a->stage_short && strstr(a->stage_text, "too short for a stage") != NULL && strstr(a->stage_text, "214 points") != NULL);
    CHECK(!app_test_drive(a) && strstr(a->status, "too short for a stage") != NULL && !app_race_busy(a));   /* Test drive says the Problems' text, runs nothing */
    a->trace.points[a->trace.count - 1].z += 30.0;
    /* a point dragged near the next (our flow): 17 m before it the nodes bunch up with no red node and the generator refuses the road;
     * Problems has Build's words before Build. 11 m before it a node turns past the red limit: that is Problems' row, and Build names it */
    a->dirty = 1;
    app_recompute(a);
    CHECK(app_road_refusal(a) == NULL && a->build_text[0] == '\0');
    const double kept_z = a->trace.points[2].z;
    a->trace.points[2].z = a->trace.points[3].z - 17.0;
    a->dirty = 1;
    app_recompute(a);
    const char *refusal = app_road_refusal(a);
    CHECK(a->problem_count == 0 && refusal != NULL && strstr(refusal, "units from the point before") != NULL);
    CHECK(!app_build(a) && strncmp(a->status, "build refused: ", 15) == 0);
    CHECK(refusal != NULL && strcmp(a->status + 15, refusal) == 0);
    a->trace.points[2].z = a->trace.points[3].z - 11.0;
    a->dirty = 1;
    app_recompute(a);
    CHECK(app_road_refusal(a) == NULL && a->problem_count > 0 && a->problems[0].red);
    CHECK(!app_build(a) && strstr(a->status, "turns more than") != NULL);
    char node[16];
    snprintf(node, sizeof node, "point %d ", a->problems[0].node);
    CHECK(strstr(a->status, node) != NULL);   /* the row's node is the one Build names */
    a->trace.points[2].z = kept_z;
    a->dirty = 1;
    app_recompute(a);
    CHECK(app_road_refusal(a) == NULL && a->build_text[0] == '\0');
    a->dirty = 1;
    app_recompute(a);
    snprintf(a->game, sizeof a->game, "%s/no-game-here", two);
    CHECK(!app_test_drive(a) && strstr(a->status, "game was not found") != NULL && !app_race_busy(a));   /* a stage the game races, but no game */
    CHECK_EQ_INT(a->drive_pick, 0);                          /* the menu's first car, until one is picked */
    {   /* Install does not hold the window: the game's installer (a second, here) runs in the background, its end in the status */
        char slow[PATH_MAX], user[PATH_MAX], made[PATH_MAX + 32], old_user[APP_PATH];
        memcpy(old_user, a->user, sizeof old_user);
        snprintf(slow, sizeof slow, "%s/slow-tnfs", two);
        snprintf(user, sizeof user, "%s/player", two);
        FILE *f = fopen(slow, "w");
        CHECK(f != NULL);
        if (f != NULL) {
            fputs("#!/bin/sh\nuser=\nwhile [ $# -gt 0 ]; do case \"$1\" in --user) user=$2; shift;; esac; shift; done\nsleep 1; mkdir -p \"$user/mods/two\"; echo 'installed two 0.1'\n", f);
            fclose(f);
        }
        chmod(slow, 0755);
        snprintf(a->game, sizeof a->game, "%s", slow);
        snprintf(a->user, sizeof a->user, "%s", user);
        a->zip[0] = '\0';
        CHECK(!app_install(a) && strstr(a->status, "Zip first (Deliver > Zip, or B)") != NULL);   /* key U with no zip: names what makes one */
        snprintf(a->zip, sizeof a->zip, "%s/build/two.zip", two);   /* as Build leaves it (this test has no art to build with; the fake installer does not read it) */
        CHECK(app_install(a) && app_install_busy(a) && strstr(a->status, "installing") != NULL);
        CHECK(!app_install(a) && strstr(a->status, "already") != NULL);   /* one at a time */
        CHECK(!app_test_drive(a) && strstr(a->status, "install") != NULL);   /* nor a test drive while it installs */
        CHECK(!app_build(a) && strstr(a->status, "installing") != NULL);   /* nor a Build: the installer reads the zip */
        for (int i = 0; i < 1000 && app_install_poll(a); ++i) usleep(10000);
        CHECK(!app_install_busy(a) && strstr(a->status, "installed into") != NULL);
        CHECK(strstr(a->status, "Restomod") != NULL && strstr(a->status, "edition") != NULL);   /* installing alone turns nothing on: the author is told what does */
        snprintf(made, sizeof made, "%s/mods/two", user);
        struct stat st;
        CHECK(stat(made, &st) == 0);
        snprintf(a->game, sizeof a->game, "%s/no-game-here", two);
        memcpy(a->user, old_user, sizeof a->user);
        a->zip[0] = '\0';
    }
    CHECK(a->fit_pending);
    CHECK_EQ_INT(a->recent.count, 2);                        /* both are in the list, the new one first */
    char real_one[PATH_MAX], real_two[PATH_MAX];   /* the list holds real paths (a symlinked TMPDIR is another name) */
    CHECK(realpath(one, real_one) != NULL && realpath(two, real_two) != NULL);
    CHECK(strcmp(a->recent.dir[0], real_two) == 0 && strcmp(a->recent.dir[1], real_one) == 0);
    CHECK(!app_new_project(a, one));                         /* a folder with a project is not new */
    CHECK(strstr(a->status, "already") != NULL);
    CHECK(strcmp(a->dir, two) == 0);
    CHECK(app_open_project(a, one));                         /* Open takes it, with the point that was saved */
    CHECK(strcmp(a->dir, one) == 0);
    CHECK_EQ_INT(a->trace.count, project_start_points() + 1);
    CHECK(!app_modified(a));

    Recent back;
    recent_load(&back, recent);                              /* what was kept is what is in memory */
    CHECK_EQ_INT(back.count, 2);
    CHECK(back.count == 2 && strcmp(back.dir[0], real_one) == 0);

    /* a save that fails keeps the question waiting, with the reason; once it can write, the same answer goes through */
    app_add_point(a);
    chmod(one, 0555);
    app_ask(a, APP_ACT_QUIT, "");
    app_answer(a, APP_ANSWER_SAVE);
    CHECK_EQ_INT(a->confirm, APP_ACT_QUIT);
    CHECK_EQ_INT(a->go, APP_ACT_NONE);
    CHECK(app_modified(a));
    chmod(one, 0777);
    app_answer(a, APP_ANSWER_SAVE);
    CHECK_EQ_INT(a->go, APP_ACT_QUIT);
    CHECK(!app_modified(a));
    a->go = APP_ACT_NONE;

    /* a folder whose project cannot be read: the open fails and the project is as it was */
    char broken[600], ini[700], trace[700];
    path_in(broken, sizeof broken, "broken");
    mkdir(broken, 0777);
    snprintf(ini, sizeof ini, "%s/project.ini", broken);
    snprintf(trace, sizeof trace, "%s/trace.json", broken);
    FILE *f = fopen(ini, "w");
    if (f != NULL) { fputs("id=broken\nname=broken\nauthor=\nstem=BRK\nart=GENERIC.FAM\nredistributable=1\n", f); fclose(f); }
    f = fopen(trace, "w");
    if (f != NULL) { fputs("{ this is not a trace", f); fclose(f); }
    const int points = a->trace.count;
    CHECK(!app_open_project(a, broken));
    CHECK(strcmp(a->dir, one) == 0);
    CHECK_EQ_INT(a->trace.count, points);
    CHECK(a->status[0] != '\0');
    cleanup_project(broken);

    app_free(a);
    free(a);
    remove(recent);
    mkdir(three, 0777);
    cleanup_project(one);
    cleanup_project(two);
    cleanup_project(three);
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

/* one project of either kind: nothing open, a car, a track, back; the track's actions do nothing for a car; a car has nothing unsaved */
static void check_kinds(void)
{
    char dirs[][40] = { "kit", "kit/art-generated", "kit/art-generated/model", "kit/art-generated/model/near", "kit/art-generated/model/near/bank", "tr" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; ++i) dir_in(dirs[i]);
    put("kit/mod.ini", "id=carrera-84\nname=911\nversion=1\ntype=car\nstem=C84\nsound_from=911\n");
    put("kit/art-generated/model/near/bank/0010_rsid.png", "x");
    char kit[700], two[700], blank[700], recent[700], real_kit[PATH_MAX];
    path_in(kit, sizeof kit, "kit");
    path_in(two, sizeof two, "tr");
    path_in(blank, sizeof blank, "blank");
    path_in(recent, sizeof recent, "kinds.txt");
    CHECK(realpath(kit, real_kit) != NULL);

    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);                        /* the start screen: nothing open, nothing to save, nothing that asks */
    CHECK_EQ_INT(a->kind, APP_KIND_NONE);
    CHECK(!app_modified(a));
    CHECK(!app_save(a) && !app_build(a) && !app_install(a) && !app_test_drive(a));
    app_add_point(a);                                        /* nothing to add a point to */
    app_ask(a, APP_ACT_OPEN, "");
    CHECK_EQ_INT(a->go, APP_ACT_OPEN);                       /* so no question first */
    a->go = APP_ACT_NONE;
    app_keep_recent(a, recent);
    CHECK_EQ_INT(a->recent.count, 0);                        /* nothing open puts nothing in the list */

    CHECK(app_open_car(a, kit));                             /* the kit's folder opens it, built or not */
    CHECK_EQ_INT(a->kind, APP_KIND_CAR);
    CHECK(strcmp(a->dir, real_kit) == 0 && strcmp(a->car.info.stem, "C84") == 0 && a->car.texture_count == 1);
    CHECK_EQ_INT(a->recent.count, 1);
    CHECK(a->recent.kind[0] == RECENT_CAR && strcmp(a->recent.dir[0], real_kit) == 0);
    CHECK(!app_modified(a));
    CHECK(app_save(a) && strstr(a->status, "nothing to save") != NULL);   /* nothing changed: mod.ini is not touched */
    CHECK(!app_build(a) && !app_install(a) && !app_test_drive(a));   /* Test drive is a track's */
    app_ask(a, APP_ACT_NEW, "");                             /* switching from a car with nothing unsaved asks nothing */
    CHECK_EQ_INT(a->go, APP_ACT_NEW);
    a->go = APP_ACT_NONE;

    /* a card with unsaved changes asks before it is left, and Save writes mod.ini only */
    CHECK_EQ_INT(car_edit_set(&a->edit, CE_YEAR, "1990"), 1);
    CHECK(app_modified(a));
    app_ask(a, APP_ACT_NEW, "");
    CHECK_EQ_INT(a->confirm, APP_ACT_NEW);
    CHECK_EQ_INT(a->go, APP_ACT_NONE);
    app_answer(a, APP_ANSWER_CANCEL);
    CHECK(app_modified(a) && a->kind == APP_KIND_CAR);
    CHECK_EQ_INT(car_edit_set(&a->edit, CE_YEAR, "12345678901234567"), 1);   /* a field with a problem: Save is refused and the question stays */
    app_ask(a, APP_ACT_NEW, "");
    app_answer(a, APP_ANSWER_SAVE);
    CHECK_EQ_INT(a->confirm, APP_ACT_NEW);
    CHECK(strstr(a->status, "Year") != NULL);
    CHECK_EQ_INT(car_edit_set(&a->edit, CE_YEAR, "1990"), 1);
    app_answer(a, APP_ANSWER_SAVE);
    CHECK_EQ_INT(a->go, APP_ACT_NEW);
    CHECK(!app_modified(a) && strstr(a->status, "saved mod.ini") != NULL);
    a->go = APP_ACT_NONE;
    {
        char ini[900];
        path_in(ini, sizeof ini, "kit/mod.ini");
        FILE *card = fopen(ini, "rb");
        char text[400] = "";
        if (card != NULL) text[fread(text, 1, sizeof text - 1, card)] = '\0', fclose(card);
        CHECK(strcmp(text, "id=carrera-84\nname=911\nversion=1\ntype=car\nstem=C84\nsound_from=911\nyear=1990\n") == 0);   /* only that line was added */
    }

    CHECK(!app_open_car(a, two));                            /* not a car: the car stays, the status says what is missing */
    CHECK(a->kind == APP_KIND_CAR && strcmp(a->dir, real_kit) == 0 && strstr(a->status, "No car found") != NULL);
    CHECK(!app_open_car(a, blank));
    CHECK(strstr(a->status, "not a folder") != NULL);

    CHECK(app_new_project(a, two));                          /* a track after the car */
    CHECK_EQ_INT(a->kind, APP_KIND_TRACK);
    CHECK(a->trace.count == project_start_points() && a->car.info.id[0] == '\0');
    CHECK_EQ_INT(a->recent.count, 2);
    CHECK(a->recent.kind[0] == RECENT_TRACK && a->recent.kind[1] == RECENT_CAR);
    app_add_point(a);                                        /* a track with a change asks before a car replaces it */
    CHECK(app_modified(a));
    app_ask(a, APP_ACT_OPEN_CAR, "");
    CHECK_EQ_INT(a->confirm, APP_ACT_OPEN_CAR);
    app_answer(a, APP_ANSWER_CANCEL);
    CHECK(a->kind == APP_KIND_TRACK && app_modified(a));
    app_ask(a, APP_ACT_OPEN_CAR_AT, kit);
    app_answer(a, APP_ANSWER_DISCARD);
    CHECK_EQ_INT(a->go, APP_ACT_OPEN_CAR_AT);
    CHECK(strcmp(a->go_path, kit) == 0);
    a->go = APP_ACT_NONE;

    /* an Open is asked once: Discard (or Save) carries through to the folder the picker gives, and is spent by that open */
    const AppAction PICKS[3] = { APP_ACT_OPEN_CAR, APP_ACT_OPEN, APP_ACT_NEW };
    const AppAction GIVES[3] = { APP_ACT_OPEN_CAR_AT, APP_ACT_OPEN_AT, APP_ACT_NEW_AT };
    for (int k = 0; k < 3; ++k) {
        app_ask(a, PICKS[k], "");
        CHECK_EQ_INT(a->confirm, PICKS[k]);
        app_answer(a, APP_ANSWER_DISCARD);
        CHECK_EQ_INT(a->go, PICKS[k]);
        a->go = APP_ACT_NONE;                                /* main.c's dialog is up */
        app_ask(a, GIVES[k], kit);
        CHECK_EQ_INT(a->confirm, APP_ACT_NONE);              /* the folder it gave: no second question */
        CHECK_EQ_INT(a->go, GIVES[k]);
        a->go = APP_ACT_NONE;
        app_ask(a, GIVES[k], kit);                           /* the answer was spent: the next one asks again */
        CHECK_EQ_INT(a->confirm, GIVES[k]);
        app_answer(a, APP_ANSWER_CANCEL);
        app_ask(a, PICKS[k], "");                            /* Cancel in the picker: nothing is lost, and the next open asks again */
        app_answer(a, APP_ANSWER_DISCARD);
        a->go = APP_ACT_NONE;
        app_pick_cancelled(a);
        app_ask(a, GIVES[k], kit);
        CHECK_EQ_INT(a->confirm, GIVES[k]);
        app_answer(a, APP_ANSWER_CANCEL);
        CHECK(app_modified(a));
    }
    app_ask(a, APP_ACT_RECENT, real_kit);                    /* an answer about something that is not a picker's open licenses nothing */
    app_answer(a, APP_ANSWER_DISCARD);
    a->go = APP_ACT_NONE;
    app_ask(a, APP_ACT_OPEN_CAR_AT, kit);
    CHECK_EQ_INT(a->confirm, APP_ACT_OPEN_CAR_AT);
    app_answer(a, APP_ANSWER_CANCEL);
    app_ask(a, APP_ACT_QUIT, "");
    app_answer(a, APP_ANSWER_DISCARD);
    a->go = APP_ACT_NONE;
    app_ask(a, APP_ACT_OPEN_AT, kit);
    CHECK_EQ_INT(a->confirm, APP_ACT_OPEN_AT);
    app_answer(a, APP_ANSWER_CANCEL);

    /* Main menu: asks once about unsaved changes, then closes the project and keeps the window's things (the recent list) */
    const int recent_before = a->recent.count;
    CHECK_EQ_INT(app_room(a), APP_ROOM_TRACKS);
    app_ask(a, APP_ACT_MAIN, "");
    CHECK_EQ_INT(a->confirm, APP_ACT_MAIN);
    app_answer(a, APP_ANSWER_CANCEL);
    CHECK(a->kind == APP_KIND_TRACK && app_modified(a));
    app_ask(a, APP_ACT_MAIN, "");
    app_answer(a, APP_ANSWER_DISCARD);
    CHECK_EQ_INT(a->go, APP_ACT_MAIN);
    a->go = APP_ACT_NONE;
    /* a car that came into the workspace's cars/ while a project was open is in the hub's list on arriving there (the list was scanned before it came) */
    char ws[600], ws_cars[700], ws_link[800];
    path_in(ws, sizeof ws, "hubws");
    snprintf(ws_cars, sizeof ws_cars, "%s/cars", ws);
    snprintf(ws_link, sizeof ws_link, "%s/came-later", ws_cars);
    mkdir(ws, 0777);
    CHECK(app_workspace_set(a, ws));
    CHECK_EQ_INT(a->workspace_list.cars, 0);
    CHECK(symlink(kit, ws_link) == 0);                       /* a folder of its own in cars/ (a link to the kit keeps the test short) */
    CHECK_EQ_INT(a->workspace_list.cars, 0);                 /* the list is as it was scanned */
    CHECK(app_close_project(a));
    CHECK_EQ_INT(a->workspace_list.cars, 1);                 /* the hub scans it again */
    CHECK(a->workspace_list.cars == 1 && strcmp(a->workspace_list.car[0], "came-later") == 0);
    unlink(ws_link);
    app_workspace_clear(a);
    CHECK_EQ_INT(a->kind, APP_KIND_NONE);
    CHECK_EQ_INT(app_room(a), APP_ROOM_HUB);
    CHECK_EQ_INT(a->recent.count, recent_before);
    app_ask(a, APP_ACT_OPEN_CAR, "");                        /* nothing open: nothing to ask */
    CHECK_EQ_INT(a->go, APP_ACT_OPEN_CAR);
    a->go = APP_ACT_NONE;
    CHECK(app_open_car(a, kit));
    CHECK_EQ_INT(app_room(a), APP_ROOM_CARS);
    CHECK(app_open_recent(a, real_kit));                     /* a recent car opens as a car, a recent track as a track */
    CHECK_EQ_INT(a->kind, APP_KIND_CAR);
    char real_two[PATH_MAX];
    CHECK(realpath(two, real_two) != NULL && app_open_recent(a, real_two));
    CHECK_EQ_INT(a->kind, APP_KIND_TRACK);
    CHECK(a->recent.kind[0] == RECENT_TRACK && a->recent.kind[1] == RECENT_CAR);
    app_free(a);

    /* the command line's folder: a kit opens as a car, a project as a track, a folder with neither as a new track, a card that is not a car says so */
    CHECK(app_open_any(a, kit, "./tnfs", "", NULL) && a->kind == APP_KIND_CAR);
    app_free(a);
    CHECK(app_open_any(a, two, "./tnfs", "", NULL) && a->kind == APP_KIND_TRACK);
    app_free(a);
    dir_in("newtrack");
    path_in(blank, sizeof blank, "newtrack");
    CHECK(app_open_any(a, blank, "./tnfs", "", NULL) && a->kind == APP_KIND_TRACK);
    app_free(a);
    dir_in("notcar");
    dir_in("notcar/model");
    put("notcar/mod.ini", "id=a\nname=A\nversion=1\ntype=track\nstem=TT\n");
    path_in(blank, sizeof blank, "notcar");
    CHECK(!app_open_any(a, blank, "./tnfs", "", NULL));      /* it is not made a track project: the card says what it is */
    CHECK(strstr(a->status, "type=track") != NULL && a->kind == APP_KIND_NONE);
    struct stat st;
    snprintf(two, sizeof two, "%s/project.ini", blank);
    CHECK(stat(two, &st) != 0);
    app_free(a);
    free(a);
    path_in(blank, sizeof blank, "newtrack");
    cleanup_project(blank);
    char cmd[1200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s/kit' '%s/notcar'", root, root);
    if (system(cmd) != 0) fprintf(stderr, "could not clean up\n");
    path_in(two, sizeof two, "tr");
    cleanup_project(two);
    remove(recent);
}

/* a synthetic mask: a PNG header and filler; Export original car copies files, it never decodes them */
static void put_mask(const char *name, uint32_t w, uint32_t h)
{
    uint8_t png[40] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 'I', 'H', 'D', 'R' };
    png[19] = (uint8_t)w, png[23] = (uint8_t)h, png[24] = 8;
    char p[700];
    path_in(p, sizeof p, name);
    FILE *f = fopen(p, "wb");
    if (f != NULL) fwrite(png, 1, sizeof png, f), fclose(f);
}

static int remove_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw)
{
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

/* Export original car through the app (dep100): the car is made a KIT in the current layout, the shape the migration of the originals makes, and opened. A refusal leaves the open
 * project as it was and nothing behind. The fixture game's car files are not real CFMs, so what needs a real one (the kit made, opened, its Build and Install refused with
 * words, the photo, the second export refused) runs on the repository's original/ and data/ when they are given (`real_cd`, `real_data`), as the tests that need the game do */
static void check_export(const char *real_cd, const char *real_data)
{
    char dirs[][40] = { "ex", "ex/cd", "ex/cd/SIMDATA", "ex/cd/SIMDATA/CARFAMS", "ex/cd/SIMDATA/CARSPECS", "ex/data", "ex/data/car_masks", "ex/data/car_masks/Wagon",
                        "ex/data/car_masks/P911", "ex/out" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; ++i) dir_in(dirs[i]);
    put("ex/cd/SIMDATA/CARFAMS/WAGON.CFM", "cfm");
    put("ex/cd/SIMDATA/CARFAMS/P911.CFM", "cfm");
    put("ex/cd/SIMDATA/CARFAMS/PROBE.CFM", "cfm");
    put("ex/cd/SIMDATA/CARFAMS/P911.PDN", "pdn");
    uint8_t pbs[PBS_SIZE] = { 0 };
    char pbs_path[700];
    path_in(pbs_path, sizeof pbs_path, "ex/cd/SIMDATA/CARSPECS/P911.PBS");
    FILE *f = fopen(pbs_path, "wb");
    if (f != NULL) fwrite(pbs, 1, sizeof pbs, f), fclose(f);
    put_mask("ex/data/car_masks/Wagon/side_mask.png", 100, 50);
    put_mask("ex/data/car_masks/P911/side_mask.png", 64, 32);
    char out[700], cd[700], data[700];
    path_in(out, sizeof out, "ex/out");
    path_in(cd, sizeof cd, "ex/cd");
    path_in(data, sizeof data, "ex/data");

    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    CHECK_EQ_INT(a->export_pick, -1);
    ExportSource src;
    snprintf(src.cd, sizeof src.cd, "%s", cd);
    snprintf(src.data, sizeof src.data, "%s", data);
    app_set_export_source(a, &src);
    CHECK(!app_export_car(a, out));                                   /* nothing chosen */
    CHECK(strstr(a->open_error, "no car") != NULL);
    a->open_error[0] = '\0';
    for (int i = 0; car_export_car(i) != NULL; ++i) {
        if (strcmp(car_export_car(i)->folder, "probe") == 0) a->export_pick = i;
    }
    CHECK(!app_export_car(a, out));                                   /* probe has no masks: exported bare, so it gets as far as its car file, which is not a CFM here */
    CHECK(strstr(a->open_error, "Could not export Probe") != NULL && strstr(a->open_error, "not a car model") != NULL);
    CHECK(strstr(a->open_error, "no masks") == NULL);
    CHECK_EQ_INT(a->kind, APP_KIND_NONE);
    a->open_error[0] = '\0';
    for (int i = 0; car_export_car(i) != NULL; ++i) {
        if (strcmp(car_export_car(i)->folder, "Wagon") == 0) a->export_pick = i;
    }
    CHECK(!app_export_car(a, out));                                   /* a car file that is not a CFM: refused with the reason, nothing opened, nothing left */
    CHECK(strstr(a->open_error, "Could not export Wagon") != NULL);
    CHECK_EQ_INT(a->kind, APP_KIND_NONE);
    {
        char left[700];
        snprintf(left, sizeof left, "ls %s | grep -q .", out);
        CHECK(system(left) != 0);   /* out/ is empty: no wagon, wagon.exporting, wagon.project or wagon.piece */
    }
    app_free(a);
    free(a);
    if (real_cd != NULL && real_data != NULL) {
        char real_out[700];
        dir_in("exr");
        dir_in("exr/out");
        path_in(real_out, sizeof real_out, "exr/out");
        a = calloc(1, sizeof *a);
        CHECK(a != NULL);
        if (a == NULL) return;
        app_begin(a, "./tnfs", "", NULL);
        snprintf(src.cd, sizeof src.cd, "%s", real_cd);
        snprintf(src.data, sizeof src.data, "%s", real_data);
        app_set_export_source(a, &src);
        for (int i = 0; car_export_car(i) != NULL; ++i) {
            if (strcmp(car_export_car(i)->folder, "Wagon") == 0) a->export_pick = i;
        }
            CHECK(app_export_car(a, real_out));                           /* a traffic car: a kit, opened (it is no longer a masks project) */
        CHECK_EQ_INT(a->kind, APP_KIND_CAR);
        CHECK(!a->car.masks_only && !a->car.legacy && strcmp(a->car.info.stem, "WAGON") == 0 && a->car.mask_count > 0);
        CHECK(app_car_is_kit(a) && car_piece_stem_is_original(a->car.info.stem));
        CHECK(strstr(a->status, "do not share") != NULL);
        CHECK(a->recent.count == 1 && a->recent.kind[0] == RECENT_CAR);
        CHECK(strcmp(a->export_src.data, real_data) == 0 && a->export_pick >= 0);   /* where the game's files are stays with the window */
        CHECK(!app_modified(a));
        CHECK(car_race_original_of(&a->car) == car_export_car(a->export_pick));      /* the kit's stem finds its original, of any kind */
        CHECK(strcmp(car_race_track(a->race_track)->stem, "CL1") == 0);   /* a traffic car starts on a stage: the circuits have no traffic */
        /* until then the views have no car file to read: they say the car is being built, never that a file cannot be opened */
        CHECK(app_car_building(a) && app_car_wait(a) != NULL && strstr(app_car_wait(a), "Building") != NULL);
        for (int i = 0; i < 4000 && app_car_building(a); ++i) {          /* the car file for the Preview: made as it opens, with no package */
            app_car_build_poll(a);
            usleep(2000);
        }
        CHECK(!app_car_building(a));
        CHECK(app_car_wait(a) == NULL && a->car.built);
        {
            char car_file[900], zip[900];
            snprintf(car_file, sizeof car_file, "%s/wagon/build/piece/SIMDATA/CARFAMS/WAGON.CFM", real_out);
            snprintf(zip, sizeof zip, "%s/wagon/build", real_out);
            CHECK(access(car_file, R_OK) == 0);
            CHECK(a->car.built || access(car_file, R_OK) == 0);
            char cmd[1000];
            snprintf(cmd, sizeof cmd, "ls %s/*.zip >/dev/null 2>&1", zip);
            CHECK(system(cmd) != 0);                                  /* no package */
        }
        CHECK(!app_build(a) && strstr(a->status, "original car") != NULL && !app_car_building(a));   /* Build and Install are refused for it, with words */
        snprintf(a->game, sizeof a->game, "%s", "/bin/sh");
        CHECK(!app_install(a) && strstr(a->status, "original car") != NULL);
        snprintf(a->game, sizeof a->game, "%s", "/nonexistent/tnfs");
        CHECK(!app_race_busy(a) && !app_race(a, 1) && strstr(a->status, "game's program") != NULL);   /* no game where Studio looked */
        {   /* In-game photo through the app, against a fake game: the kit's masks are staged for it */
            char fake[700];
            path_in(fake, sizeof fake, "ex/fake-tnfs");
            put("ex/fake-tnfs", "#!/bin/sh\nuser=; shot=\nwhile [ $# -gt 0 ]; do case \"$1\" in --user) user=$2; shift;; --screenshot) shot=$2; shift;; esac; shift; done\nmkdir -p \"$user/logs\"\n"
                                "printf 'race car: slot 0 is TSupra\\nrace car: slot 3 is Wagon\\n' > \"$user/logs/spirited-drive.log\"\n"
                                "printf 'P6\\n640 480\\n255\\n' > \"$shot\"; if [ -n \"$TNFS_CAR_MASKS\" ]; then head -c 921600 /dev/zero | tr '\\0' 'x' >> \"$shot\"; else head -c 921600 /dev/zero >> \"$shot\"; fi\n");
            chmod(fake, 0755);
            snprintf(a->game, sizeof a->game, "%s", fake);
            a->race_night = 1;
            const int started = app_race(a, 1);
            if (!started) fprintf(stderr, "app_race: %s\n", a->status);
            CHECK(started && app_race_busy(a));
            app_ask(a, APP_ACT_NEW, "");                              /* nothing else is opened while the game runs */
            CHECK_EQ_INT(a->go, APP_ACT_NONE);
            CHECK(strstr(a->status, "race is running") != NULL || strstr(a->status, "photo") != NULL);
            for (int i = 0; i < 2000 && app_race_poll(a); ++i) usleep(5000);
            CHECK(!app_race_busy(a) && a->race.ok && a->race.photo != NULL && strstr(a->status, "slot 3") != NULL);
            /* A/B against the base: the project's photo, then the original's at the same place and time, one window to flip between them */
            CHECK(app_ab_start(a) && app_race_busy(a));
            for (int i = 0; i < 4000 && (app_race_poll(a) || app_ab_busy(a)); ++i) usleep(5000);
            CHECK(a->ab.open && a->ab.project == 1 && a->ab.photo[0].rgba != NULL && a->ab.photo[1].rgba != NULL);
            CHECK(a->ab.photo[0].rgba[0] == 0 && a->ab.photo[1].rgba[0] == 'x');   /* [0] the original (no masks), [1] the project */
            app_ab_flip(a);
            CHECK(a->ab.project == 0);
            app_ab_flip(a);
            CHECK(a->ab.project == 1);
            app_ab_close(a);
            CHECK(!a->ab.open && a->ab.photo[0].rgba == NULL && a->ab.photo[1].rgba == NULL);
            CHECK(app_ab_start(a));
            app_race_stop(a);                                          /* Stop leaves no half pair */
            for (int i = 0; i < 4000 && (app_race_poll(a) || app_ab_busy(a)); ++i) usleep(5000);
            CHECK(!a->ab.open && !app_ab_busy(a) && a->ab.photo[1].rgba == NULL);
            a->race_track = car_race_track_find("TR5");
            CHECK(!app_race(a, 1) && strstr(a->status, "no traffic") != NULL);   /* a circuit has none */
            CHECK(!app_race_busy(a));
        }
        char kit_dir[700];
        snprintf(kit_dir, sizeof kit_dir, "%s/wagon", real_out);
        CHECK(car_project_present(kit_dir));
        a->open_error[0] = '\0';
        CHECK(!app_export_car(a, real_out));                          /* the same car into the same parent again: refused, the kit stays open */
        CHECK(strstr(a->open_error, "already there") != NULL);
        CHECK(a->kind == APP_KIND_CAR && !a->car.masks_only);
        app_free(a);   /* app_open_any begins the App anew (the command line gives it a fresh one): what this one holds is let go first */
        CHECK(app_open_any(a, kit_dir, "./tnfs", "", NULL) && a->kind == APP_KIND_CAR && app_car_is_kit(a));   /* the command line opens it as a car */
        for (int i = 0; car_export_car(i) != NULL; ++i) {
            if (strcmp(car_export_car(i)->folder, "P911") == 0) a->export_pick = i;
        }
        app_set_export_source(a, &src);
        CHECK(app_export_car(a, real_out));                           /* a car you drive: a kit with its specs */
        CHECK(!a->car.masks_only && strcmp(a->car.info.stem, "P911") == 0 && a->car.mask_count > 0);
        CHECK(car_race_original_of(&a->car) == car_export_car(a->export_pick));
        CHECK(!app_modified(a));
        app_free(a);
        free(a);
    }
    char scratch[700];
    path_in(scratch, sizeof scratch, "ex");
    nftw(scratch, remove_entry, 16, FTW_DEPTH | FTW_PHYS);   /* what this check made, and only it */
    path_in(scratch, sizeof scratch, "exr");
    nftw(scratch, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
}

/* app_free of an app that never ran a race must not close descriptor 0 (an all-zero runner holds fd 0) */
/* «Show texture file»: a mask opened in a kit knows its texture's bank PNG (the Mask panel's button shows it); outside a kit, or once closed, it has none */
static void check_mask_texture_file(void)
{
    char kit[600], p[900];
    snprintf(kit, sizeof kit, "%s/tex_file_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(kit) == NULL) { CHECK(0); return; }
    const char *dirs[] = { "art-generated", "art-generated/model", "art-generated/model/near", "art-generated/model/near/bank", "art-generated/car_masks" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) snprintf(p, sizeof p, "%s/%s", kit, dirs[i]), mkdir(p, 0777);
    snprintf(p, sizeof p, "%s/art-generated/model/near/bank/entries.tsv", kit);
    FILE *f = fopen(p, "wb");
    if (f != NULL) fputs("# index\tname_hex\tlabel\ttype\tblock_size\twidth\theight\tmisc0\tmisc1\tmisc2\tmisc3\tfile\ttail_hex\tpos\n"
                         "1\t66726e74\tfrnt\t123\t0\t8\t6\t0\t0\t0\t0\t0001_frnt.png\t\t1\n", f), fclose(f);
    snprintf(p, sizeof p, "%s/art-generated/model/near/bank/0001_frnt.png", kit);
    f = fopen(p, "wb");
    if (f != NULL) fputs("x", f), fclose(f);
    uint8_t grey[8 * 6], *png = NULL;
    size_t len = 0;
    memset(grey, 255, sizeof grey);
    snprintf(p, sizeof p, "%s/art-generated/car_masks/frnt_mask.png", kit);
    f = png_write_grey(grey, 8, 6, &png, &len) == PNG_OK ? fopen(p, "wb") : NULL;
    if (f != NULL) fwrite(png, 1, len, f), fclose(f);
    free(png);

    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    a->kind = APP_KIND_CAR;
    snprintf(a->car.root, sizeof a->car.root, "%s", kit);
    snprintf(a->car.piece, sizeof a->car.piece, "%s", kit);
    snprintf(a->car.folder, sizeof a->car.folder, "KC");
    MaskUi *m = &a->mask;
    m->tex_count = 1;
    m->tex[0] = (MaskTexInfo){ 0, "frnt", "frnt_mask.png", 8, 6 };
    m->has_mask[0] = 1;
    char want[900];
    snprintf(want, sizeof want, "%s/art-generated/model/near/bank/0001_frnt.png", kit);
    CHECK(app_mask_open(a, 0));
    CHECK(strcmp(m->tex_file, want) == 0);
    app_mask_close(a);
    CHECK(m->tex_file[0] == '\0');
    m->tex_count = 1;   /* the far texture of the same name: the kit has no far bank, so no file */
    m->tex[0] = (MaskTexInfo){ 1, "frnt", "frnt_mask.png", 8, 6 };
    m->has_mask[0] = 1;
    CHECK(app_mask_open(a, 0));
    CHECK(m->tex_file[0] == '\0');
    app_free(a);
    free(a);
    snprintf(p, sizeof p, "rm -rf '%s'", kit);
    if (system(p) != 0) fprintf(stderr, "could not remove %s\n", kit);
}

/* the mask editor in the app: a car with no readable car file has no textures to edit, and what is refused says why; Undo is the card's while no mask is open */
static void check_mask_app(void)
{
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    a->kind = APP_KIND_CAR;
    app_mask_scan(a);
    CHECK_EQ_INT(a->mask.tex_count, 0);
    CHECK_EQ_INT(a->mask.sel, -1);
    CHECK(a->mask.show == 1 && a->mask.opacity > 0);
    CHECK(!app_mask_open(a, 0));
    CHECK(!app_mask_open_by_name(a, "side"));
    CHECK(strstr(a->mask.error, "no texture side") != NULL);
    a->mask.focus = 1;
    CHECK(!app_can_undo(a) && !app_can_redo(a));
    CHECK(!app_undo(a));
    CHECK(!app_modified(a));
    app_free(a);
    free(a);
}

/* a track's undo and redo through the app (2026-11-20), and the window's title with its unsaved mark: set by an edit, cleared by Save,
 * back after an undo past the save; an undo of a point added takes the road back with it */
static void check_track_undo_title(void)
{
    char dir[600], title[APP_PATH + 64];
    path_in(dir, sizeof dir, "undo");
    mkdir(dir, 0777);
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_title(a, title, sizeof title);
    CHECK(strcmp(title, "Spirited Drive Studio") == 0);   /* nothing open */
    CHECK(app_open(a, dir, "./tnfs", "", NULL));
    app_title(a, title, sizeof title);
    CHECK(strcmp(title, "Spirited Drive Studio \xe2\x80\x94 undo") == 0);
    CHECK(!app_can_undo(a) && !app_can_redo(a));
    const int points = a->trace.count;
    app_add_point(a);
    app_track_commit(a);
    CHECK_EQ_INT(a->trace.count, points + 1);
    app_title(a, title, sizeof title);
    CHECK(strcmp(title, "Spirited Drive Studio \xe2\x80\x94 undo *") == 0);
    CHECK(app_can_undo(a) && app_undo(a));
    CHECK_EQ_INT(a->trace.count, points);
    CHECK(!app_modified(a));                              /* back to the file: nothing to save */
    CHECK_EQ_INT(a->point_count, points);                 /* the road made again from the points undone */
    CHECK(app_can_redo(a) && app_redo(a));
    CHECK_EQ_INT(a->trace.count, points + 1);
    CHECK(app_modified(a));
    CHECK(app_save(a));
    app_title(a, title, sizeof title);
    CHECK(strcmp(title, "Spirited Drive Studio \xe2\x80\x94 undo") == 0);
    CHECK(app_undo(a));
    CHECK(app_modified(a));                               /* an undo past the save is a change to save */
    snprintf(a->project.edge, sizeof a->project.edge, "sand");
    app_track_commit(a);
    CHECK(!app_can_redo(a));                              /* a new edit: nothing to redo */
    CHECK(app_undo(a) && strcmp(a->project.edge, "grass") == 0);
    snprintf(a->project.times, sizeof a->project.times, "night");
    app_track_commit(a);
    CHECK(app_undo(a) && a->project.times[0] == '\0');
    CHECK(app_redo(a) && strcmp(a->project.times, "night") == 0);
    app_free(a);
    free(a);
    cleanup_project(dir);
}

/* a car's undo is the card's edits (masks are painted elsewhere): Undo walks them back, Redo forward, a new edit after an undo leaves nothing to redo */
static void check_car_history(void)
{
    char card[600], why[256] = "";
    path_in(card, sizeof card, "common_mod.ini");
    write_file(card, "id=k1\nname=Kit One\nversion=1\ntype=car\nstem=K1\nsound_from=911\n");
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    a->kind = APP_KIND_CAR;
    CHECK(car_edit_open(&a->edit, card, why, sizeof why));
    CHECK(car_edit_set_by_text(&a->edit, "year=1990"));
    CHECK(car_edit_set_by_text(&a->edit, "country=Spain"));
    CHECK(app_can_undo(a) && app_undo(a));
    CHECK(car_edit_modified(&a->edit) && app_can_redo(a));
    CHECK(app_undo(a) && !car_edit_modified(&a->edit));
    CHECK(!app_can_undo(a) && !app_undo(a));
    CHECK(app_redo(a) && app_redo(a));
    CHECK(!app_can_redo(a));
    CHECK(app_undo(a));
    CHECK(car_edit_set_by_text(&a->edit, "author=Ana"));   /* a new edit: nothing to redo */
    CHECK(!app_can_redo(a) && !app_redo(a));
    app_free(a);
    free(a);
    remove(card);
}

static void check_free_keeps_stdin(void)
{
    const int saved = dup(0);
    const int null = open("/dev/null", O_RDONLY);
    CHECK(null >= 0);
    dup2(null, 0);   /* make sure 0 is open whatever the test runs under */
    close(null);
    App *a = calloc(1, sizeof *a);   /* calloc, not app_begin: the all-zero state is what is guarded */
    CHECK(a != NULL);
    if (a != NULL) {
        app_free(a);
        free(a);
    }
    CHECK(fcntl(0, F_GETFD) != -1);
    App *b = calloc(1, sizeof *b);
    if (b != NULL) {
        app_begin(b, "./tnfs", "", NULL);
        app_free(b);
        free(b);
    }
    CHECK(fcntl(0, F_GETFD) != -1);
    if (saved >= 0) {
        dup2(saved, 0);
        close(saved);
    }
}

/* a kit with no car file is built as it opens, in a thread: the window is not held, the end is told in the status, the car is read again. This kit has no Blender
 * OBJ, so the build says why it cannot; an old-shape piece and a built kit start nothing */
static void check_kit_builds_on_open(void)
{
    dir_in("bk");
    dir_in("bk/model");
    put("bk/mod.ini", "id=bk\nname=B\nversion=1\ntype=car\nstem=BK\n");
    dir_in("bp");   /* a piece: mod.ini and SIMDATA */
    dir_in("bp/SIMDATA");
    dir_in("bp/SIMDATA/CARFAMS");
    put("bp/mod.ini", "id=bp\nname=B\nversion=1\ntype=car\nstem=BP\n");
    put("bp/SIMDATA/CARFAMS/BP.CFM", "cfm");
    char kit[700], piece[700];
    path_in(kit, sizeof kit, "bk");
    path_in(piece, sizeof piece, "bp");
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);
    CHECK(app_open_car(a, piece) && !app_car_building(a) && a->car.legacy && a->car.built);   /* nothing to build: it is the car as it is */
    CHECK(app_open_car(a, kit));
    CHECK(!a->car.built && !a->car.legacy);
    for (int i = 0; i < 4000 && app_car_build_poll(a); ++i) usleep(2000);
    CHECK(!app_car_building(a));
    CHECK(strstr(a->status, "could not be built") != NULL && strstr(a->status, "near.obj") != NULL);
    CHECK(!a->car.built && a->kind == APP_KIND_CAR);   /* the car stays open, with no car file */
    /* Build and Install on a kit: Install wants a package first; Build is refused with changes not saved, and says why it fails; a piece folder has no build */
    CHECK(app_car_is_kit(a));
    CHECK(!app_install(a) && (strstr(a->status, "Zip first (Deliver > Zip)") != NULL || strstr(a->status, "game was not found") != NULL));
    CHECK(car_edit_set(&a->edit, CE_YEAR, "1990") == 1 && !app_build(a) && strstr(a->status, "not saved") != NULL && !app_car_building(a));
    car_edit_undo(&a->edit);
    CHECK(app_build(a) && app_car_building(a));
    CHECK(!app_build(a) && !app_install(a));                     /* one build at a time; nothing is installed while it runs */
    for (int i = 0; i < 4000 && app_car_build_poll(a); ++i) usleep(2000);
    CHECK(strstr(a->status, "could not be built") != NULL && a->zip[0] == '\0');
    CHECK(app_open_car(a, piece) && !app_car_is_kit(a));
    CHECK(!app_build(a) && strstr(a->status, "for a car kit") != NULL && !app_car_building(a));
    CHECK(!app_install(a) && strstr(a->status, "for a car kit") != NULL);
    app_free(a);
    free(a);
    char cmd[1500];
    snprintf(cmd, sizeof cmd, "rm -rf '%s/bk' '%s/bp'", root, root);
    if (system(cmd) != 0) fprintf(stderr, "could not clean up\n");
}

/* 2026-11-24: Studio opens projects, not installed mods: a folder with a mod.ini directly in mods/ or mods_backup/ of the player is refused by Open, Open car and the command line's folder, with the words, and
 * nothing is written in it (no project.ini, trace.json); the same folder anywhere else, or one inside the workspace, is no installed mod */
static void mod_put(const char *dir, const char *name, const char *text)
{
    char path[900];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(text, f), fclose(f);
}

static int mod_has(const char *dir, const char *name)
{
    char path[900];
    struct stat st;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    return stat(path, &st) == 0;
}

static void check_installed_mod(void)
{
    char user[600], mods[600], car[700], track[700], ws[600], inws[700], elsewhere[700], backup[700], id[64];
    path_in(user, sizeof user, "player"), path_in(ws, sizeof ws, "wsmod");
    snprintf(mods, sizeof mods, "%s/mods", user), snprintf(car, sizeof car, "%s/zzcar", mods), snprintf(track, sizeof track, "%s/zztrk", mods);
    snprintf(backup, sizeof backup, "%s/mods_backup/old", user), snprintf(inws, sizeof inws, "%s/mods/kit", ws), snprintf(elsewhere, sizeof elsewhere, "%s/elsewhere", user);
    const char *const dirs[] = { user, mods, car, track, ws, user, backup, inws, elsewhere };
    char path[700];
    mkdir(user, 0777), mkdir(mods, 0777), mkdir(car, 0777), mkdir(track, 0777), mkdir(ws, 0777), snprintf(path, sizeof path, "%s/mods_backup", user), mkdir(path, 0777), mkdir(backup, 0777);
    snprintf(path, sizeof path, "%s/mods", ws), mkdir(path, 0777), mkdir(inws, 0777), mkdir(elsewhere, 0777);
    (void)dirs;
    snprintf(path, sizeof path, "%s/SIMDATA", car), mkdir(path, 0777), snprintf(path, sizeof path, "%s/SIMDATA/CARFAMS", car), mkdir(path, 0777);
    mod_put(car, "mod.ini", "id=zzcar\nname=Z\nversion=1\ntype=car\nstem=ZZCAR\nsound_from=viper\n");
    mod_put(path, "ZZCAR.CFM", "x");
    mod_put(track, "mod.ini", "id=zztrk\nname=T\nversion=1\ntype=track\nstem=XTRK\n");
    mod_put(backup, "mod.ini", "id=old\nname=O\nversion=1\n");
    mod_put(inws, "mod.ini", "id=kit\nname=K\nversion=1\ntype=car\nstem=KIT\n");
    mod_put(elsewhere, "mod.ini", "id=else\nname=E\nversion=1\n");
    CHECK(installed_mod_of(car, "", id, sizeof id) && strcmp(id, "zzcar") == 0);
    CHECK(installed_mod_of(track, ws, id, sizeof id) && strcmp(id, "zztrk") == 0);
    CHECK(installed_mod_of(backup, "", id, sizeof id) && strcmp(id, "old") == 0);   /* mods_backup/ too */
    CHECK(!installed_mod_of(inws, ws, id, sizeof id));        /* inside the workspace: the player's own */
    CHECK(!installed_mod_of(elsewhere, "", id, sizeof id));   /* not directly in a mods folder */
    CHECK(!installed_mod_of(mods, "", id, sizeof id));        /* the mods folder itself has no card */
    CHECK(!installed_mod_of("/no/such/folder", "", id, sizeof id) && !installed_mod_of(NULL, "", id, sizeof id));
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "", user, NULL);
    CHECK(!app_open_car(a, car) && strstr(a->status, "installed mods are not edited here") != NULL && strstr(a->open_error, "zzcar") != NULL);
    CHECK(!app_open_project(a, track) && strstr(a->status, "installed mods are not edited here") != NULL);
    CHECK(!app_open_any(a, track, "", user, NULL) && strstr(a->status, "installed mods are not edited here") != NULL);   /* the command line's folder: no project.ini, no trace.json */
    app_free(a);
    CHECK(!app_open_any(a, car, "", user, NULL) && strstr(a->status, "installed mods are not edited here") != NULL);
    app_free(a);
    free(a);
    CHECK(!mod_has(track, "project.ini") && !mod_has(track, "trace.json") && !mod_has(car, "project.ini") && !mod_has(car, "trace.json"));
    CHECK(mod_has(track, "mod.ini") && mod_has(car, "mod.ini"));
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
