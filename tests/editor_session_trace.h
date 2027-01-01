/* test_editor_session.c: the trace, trace.json and the road and side keys. Part of that file: included there, after its helpers, so one run counts every check. */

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
