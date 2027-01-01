/* test_editor_session.c: opening, closing and switching projects through the app. Part of that file: included there, after its helpers, so one run counts every check. */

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
