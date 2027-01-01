/* test_editor_car_race.c: the job against the fake game, test drives and photos. Part of that file: included there, after its helpers, so one run counts every check. */

static void test_ppm(void)
{
    char path[1100], why[200];
    uint8_t *rgba = NULL;
    int w = 0, h = 0;
    snprintf(path, sizeof path, "%s/f.ppm", base);
    FILE *f = fopen(path, "wb");
    fputs("P6\n640 480\n255\n", f);
    for (int i = 0; i < 640 * 480; ++i) fputc(10, f), fputc(20, f), fputc(30, f);
    fclose(f);
    CHECK(car_race_read_ppm(path, &rgba, &w, &h, why, sizeof why) && w == 640 && h == 480);
    CHECK(rgba != NULL && rgba[0] == 10 && rgba[1] == 20 && rgba[2] == 30 && rgba[3] == 255 && rgba[4 * (640 * 480 - 1) + 2] == 30);
    free(rgba);
    f = fopen(path, "wb");   /* render scale 2: twice each way */
    fputs("P6\n1280 960\n255\n", f);
    for (int i = 0; i < 1280 * 960; ++i) fputc(1, f), fputc(2, f), fputc(3, f);
    fclose(f);
    CHECK(car_race_read_ppm(path, &rgba, &w, &h, why, sizeof why) && w == 1280 && h == 960 && rgba != NULL && rgba[4 * (1280 * 960 - 1)] == 1);
    free(rgba);
    write_text_file(path, "P6\n320 200\n255\nxx", 0644);
    CHECK(!car_race_read_ppm(path, &rgba, &w, &h, why, sizeof why) && strstr(why, "640x480") != NULL && strstr(why, "1280x960") != NULL);
    write_text_file(path, "P6\n640 480\n255\nshort", 0644);
    CHECK(!car_race_read_ppm(path, &rgba, &w, &h, why, sizeof why) && strstr(why, "cut short") != NULL);
    CHECK(!car_race_read_ppm("/nonexistent.ppm", &rgba, &w, &h, why, sizeof why));
    remove(path);
}

/* a fake game: it writes the lines the real one does into --user's log; FAKE_MODE says which traffic it draws */
static void make_fake_game(char *path, size_t cap)
{
    snprintf(path, cap, "%s/fake-tnfs", base);
    /* bash by its name where it is: a Mac's /bin/sh starts a second shell, and this game is started some two hundred times */
    char text[8192];
    snprintf(text, sizeof text, "%s%s", access("/bin/bash", X_OK) == 0 ? "#!/bin/bash\n" : "#!/bin/sh\n",
        "user=; shot=\n"
        "zip=\n"
        "while [ $# -gt 0 ]; do case \"$1\" in --user) user=$2; shift;; --screenshot) shot=$2; shift;; --install) zip=$2; shift;; esac; shift; done\nmkdir -p \"$user/logs\"\n"
        "if [ -n \"$zip\" ]; then echo \"$zip\" > \"$user/../installed_from\"; sleep 1; case \"$zip\" in *broken*) exit 4;; esac; mkdir -p \"$user/mods/loop\"; echo 'installed loop 0.1'; exit 0; fi\n"
        "echo \"fake game out follow=$TNFS_FOLLOW_CAR seed=$TNFS_DRIVE_SEED masks=$TNFS_CAR_MASKS saw=$([ -n \"$TNFS_CAR_MASKS\" ] && ls \"$TNFS_CAR_MASKS\"/*/ 2>/dev/null | tr '\\n' ' ') dashsaw=$([ -n \"$TNFS_DASH_MASKS\" ] && ls \"$TNFS_DASH_MASKS\"/*/ 2>/dev/null | tr '\\n' ' ')\"\n"
        "case \"$FAKE_MODE\" in\n"
        "  drive) [ -f \"$user/config.dat\" ] && had=yes || had=no; echo \"had=$had save=$TNFS_DRIVE_SAVE\"; echo saved-by-the-game > \"$user/config.dat\"; echo hud_units=imperial >> \"$user/restomod.cfg\"\n"
        "         printf 'mods: 1\\ntrack piece: loop is track 18\\n' > \"$user/logs/spirited-drive.log\"; echo \"$@\"; sleep 30; exit 0;;\n"
        "  pieces) printf 'track piece: loop is track 18\\ncar piece: mycar is car 9\\n' > \"$user/logs/spirited-drive.log\"; echo \"$@\"; sleep 30; exit 0;;\n"
        "  carrefused) printf 'car piece: mycar refused: its files are not a car\\n' > \"$user/logs/spirited-drive.log\"; exit 0;;\n"
        "  caronly) printf 'car piece: mycar is car 9\\n' > \"$user/logs/spirited-drive.log\"; echo \"$@\"; sleep 30; exit 0;;\n"
        "  half) printf 'track piece: loop is track 1' > \"$user/logs/spirited-drive.log\"; sleep 1; printf '8\\n' >> \"$user/logs/spirited-drive.log\"; sleep 30; exit 0;;\n"
        "  refused) printf 'track piece: loop refused: there are 8 added tracks already, the most there may be\\n' > \"$user/logs/spirited-drive.log\"; exit 0;;\n"
        "  fail) echo \"error: no such track\" >&2; exit 3;;\n"
        "  hang) sleep 30; exit 0;;\n"
        "esac\n"
        "case \"$FAKE_MODE\" in\n"
        "  old) ;;\n"
        "  police) printf 'race car: slot 0 is TSupra\\nrace car: slot 2 is COPMUST\\n' > \"$user/logs/spirited-drive.log\";;\n"
        "  never) printf 'race car: slot 0 is TSupra\\nrace car: slot 3 is BMW\\n' > \"$user/logs/spirited-drive.log\";;\n"
        "  later) if [ \"$TNFS_DRIVE_SEED\" = 11113 ]; then printf 'race car: slot 0 is TSupra\\nrace car: slot 5 is Wagon\\n' > \"$user/logs/spirited-drive.log\";\n"
        "         else printf 'race car: slot 0 is TSupra\\nrace car: slot 3 is BMW\\n' > \"$user/logs/spirited-drive.log\"; fi;;\n"
        "  *) printf 'race car: slot 0 is TSupra\\nrace car: slot 3 is Wagon\\n' > \"$user/logs/spirited-drive.log\";;\n"
        "esac\n"
        "if [ -n \"$TNFS_FOLLOW_CAR\" ]; then case \"$FAKE_FOLLOW\" in\n"   /* the game's line on the followed car (a game from before it says none) */
        "  road) echo \"follow: slot $TNFS_FOLLOW_CAR on the road from tick 900, the frame at tick 964\";;\n"
        "  parked) echo \"follow: slot $TNFS_FOLLOW_CAR is parked off the road at the frame (tick 4800): it did not come out on the road in the wait\";;\n"
        "  first) if [ -z \"$TNFS_DRIVE_SEED\" ]; then echo \"follow: slot $TNFS_FOLLOW_CAR is parked off the road at the frame (tick 4800)\";\n"
        "         else echo \"follow: slot $TNFS_FOLLOW_CAR on the road from tick 1000, the frame at tick 1064\"; fi;;\n"
        "esac; fi\n"
        "if [ -n \"$shot\" ]; then printf 'P6\\n640 480\\n255\\n' > \"$shot\"; head -c 921600 /dev/zero >> \"$shot\"; fi\n"
        "exit 0\n");
    write_text_file(path, text, 0755);
}

static void run_job(RaceJob *job)
{
    for (int i = 0; i < 12000 && car_race_poll(job); ++i) usleep(5000);   /* a minute at most: every draw tried twice is 50 runs of the fake */
}

static int temps_left(void)
{
    char cmd[700];
    snprintf(cmd, sizeof cmd, "ls %s | grep -q studio-race-", base);
    return system(cmd) == 0;
}

/* a kit keeps its masks flat in art-generated/ (no stem level): the run is given a scratch folder with the stem level the game reads, linked to them, and the kit's files
 * are left as they were when it goes */
static void test_kit_masks(void)
{
    char game[600], why[300], kit[600], path[700];
    make_fake_game(game, sizeof game);
    snprintf(kit, sizeof kit, "%s/kitproj", base);
    snprintf(path, sizeof path, "%s/art-generated", kit);
    mkdir(kit, 0777), mkdir(path, 0777);
    snprintf(path, sizeof path, "%s/art-generated/car_masks", kit);
    mkdir(path, 0777);
    snprintf(path, sizeof path, "%s/art-generated/car_masks/side_mask.png", kit);
    write_text_file(path, "not a png", 0644);
    snprintf(path, sizeof path, "%s/art-generated/dash_masks", kit);
    mkdir(path, 0777);
    snprintf(path, sizeof path, "%s/art-generated/dash_masks/dash_mask.png", kit);
    write_text_file(path, "not a png", 0644);
    RaceJob job;
    memset(&job, 0, sizeof job);
    job.run.fd = -1;
    const ExportCar *p911 = car_export_car(index_of("P911")), *wagon = car_export_car(index_of("Wagon"));
    setenv("FAKE_MODE", "ok", 1);
    CHECK(car_race_start_photo(&job, game, "/cd", kit, p911, "TR5", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && strstr(job.log, "saw=side_mask.png") != NULL && strstr(job.log, "dashsaw=dash_mask.png") != NULL);
    CHECK(strstr(job.log, "masks=") != NULL && strstr(job.log, "/kitproj/") == NULL && strstr(job.log, "studio-race-") != NULL);   /* the scratch folder's, not the kit's */
    snprintf(path, sizeof path, "%s/art-generated/car_masks/side_mask.png", kit);
    struct stat st;
    CHECK(job.temp[0] == '\0' && !temps_left() && stat(path, &st) == 0 && st.st_size == 9);   /* the scratch folder went, the kit's file did not */
    CHECK(car_race_start_photo(&job, game, "/cd", kit, wagon, "CL1", 0, NULL, why, sizeof why));   /* a traffic car: no dash masks */
    run_job(&job);
    CHECK(job.ok && strstr(job.log, "saw=side_mask.png") != NULL && strstr(job.log, "dashsaw=\n") != NULL);   /* a traffic car has no dash masks: TNFS_DASH_MASKS is not set (an unset one in the fake's ls was the whole root, which filled the log) */
    CHECK(car_race_start_photo_original(&job, game, "/cd", p911, "TR5", 0, NULL, why, sizeof why));   /* the A/B's other side: the game's own car, no project's masks */
    run_job(&job);
    CHECK(job.ok && job.photo != NULL && strstr(job.log, "masks= saw=") != NULL);
    CHECK(stat(path, &st) == 0 && !temps_left());
    /* Test drive (a race, not a photo) of the same kit: the game's own car with the same staged masks, the scratch folder gone at the end, the kit's files as they were */
    CHECK(car_race_start_race(&job, game, "/cd", kit, p911, "TR2", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && strstr(job.log, "saw=side_mask.png") != NULL && strstr(job.log, "dashsaw=dash_mask.png") != NULL);
    CHECK(strstr(job.log, "/kitproj/") == NULL && strstr(job.log, "studio-race-") != NULL);
    CHECK(job.temp[0] == '\0' && !temps_left() && stat(path, &st) == 0 && st.st_size == 9);
    car_race_free(&job);
}

/* the draws of the traffic, tried one after another until the car is on screen or none is left: a hundred runs of the fake game, a test of its own (argument "draws") */
static void test_traffic_draws(void)
{
    char game[600], why[300], project[600];
    make_fake_game(game, sizeof game);
    snprintf(project, sizeof project, "%s/proj", base);
    mkdir(project, 0777);
    RaceJob job;
    memset(&job, 0, sizeof job);
    job.run.fd = -1;
    const ExportCar *wagon = car_export_car(index_of("Wagon")), *cop = car_export_car(index_of("COPMUST"));
    /* found in the third draw: the seeds are tried in order */
    setenv("FAKE_MODE", "later", 1);
    CHECK(car_race_start_photo(&job, game, "/cd", project, wagon, "CL1", 1, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && job.photo_slot == 5 && job.photo_seed == 11113 && strstr(job.log, "seed=11112") != NULL && strstr(job.log, "follow=5") != NULL);
    CHECK(strstr(job.log, "the car is not in it") != NULL && job.probes == 2);
    /* in none of the draws: no photo, said plainly, nothing left */
    setenv("FAKE_MODE", "never", 1);
    const int serial = job.photo_serial;
    CHECK(car_race_start_photo(&job, game, "/cd", project, wagon, "CL1", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.finished && !job.ok && strstr(job.summary, "none of") != NULL && strstr(job.summary, "no tick where it is on screen") != NULL);
    CHECK(job.probes == RACE_SEEDS + 1 && job.photo == NULL && job.photo_serial == serial && !temps_left());
    /* T3: the game says the car was on the road at the frame: the summary says so, and the tick */
    setenv("FAKE_MODE", "ok", 1);
    setenv("FAKE_FOLLOW", "road", 1);
    CHECK(car_race_start_photo(&job, game, "/cd", project, wagon, "CL1", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && job.photo != NULL && strstr(job.summary, "the Wagon on the road") != NULL && strstr(job.summary, "964 ticks") != NULL);
    CHECK(strstr(job.summary, "cannot see") == NULL);
    /* parked off the road in the game's own draw: the next draw is tried, and its photo has the car on the road */
    setenv("FAKE_FOLLOW", "first", 1);
    CHECK(car_race_start_photo(&job, game, "/cd", project, wagon, "CL1", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && job.photo_seed == RACE_SEED_FIRST && strstr(job.summary, "1064 ticks") != NULL && strstr(job.log, "stayed parked") != NULL);
    /* parked in every draw: no photo, said plainly */
    setenv("FAKE_FOLLOW", "parked", 1);
    const int before = job.photo_serial;
    CHECK(car_race_start_photo(&job, game, "/cd", project, wagon, "CL1", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.finished && !job.ok && strstr(job.summary, "parked off the road") != NULL && job.photo == NULL && job.photo_serial == before && !temps_left());
    CHECK(job.parked == RACE_PARKED_DRAWS && job.probes == RACE_PARKED_DRAWS);   /* a few parked draws are enough: each one is a long run */
    /* the police car is never parked: a line that says so is not a reason to try another draw (the old summary) */
    setenv("FAKE_MODE", "police", 1);
    CHECK(car_race_start_photo(&job, game, "/cd", project, cop, "AL1", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && job.probes == 0 && job.parked == 0 && strstr(job.summary, "cannot see") != NULL);
    /* parked in the draws that have it, absent from the others (the last one tried among them): still said as parked */
    setenv("FAKE_MODE", "later", 1);
    CHECK(car_race_start_photo(&job, game, "/cd", project, wagon, "CL1", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.finished && !job.ok && strstr(job.summary, "parked off the road") != NULL && job.probes == RACE_SEEDS + 1 && job.parked == 1);
    unsetenv("FAKE_FOLLOW");
    unsetenv("FAKE_MODE");
    car_race_free(&job);
    rmdir(project);
    unlink(game);
}

static void test_job(void)
{
    char game[600], why[300], project[600];
    make_fake_game(game, sizeof game);
    snprintf(project, sizeof project, "%s/proj", base);
    mkdir(project, 0777);
    RaceJob job;
    memset(&job, 0, sizeof job);
    job.run.fd = -1;
    const ExportCar *p911 = car_export_car(index_of("P911")), *wagon = car_export_car(index_of("Wagon")), *cop = car_export_car(index_of("COPMUST"));
    setenv("FAKE_MODE", "ok", 1);
    /* an installed track (item 6): the window's race on its folder; a traffic car refused before anything is made; no folder refused */
    CHECK(!car_race_start_race_mod(&job, game, "/cd", project, wagon, "my-track", "/u/mods/my-track", 0, NULL, why, sizeof why) && strstr(why, "no traffic") != NULL);
    CHECK(!car_race_start_race_mod(&job, game, "/cd", project, p911, "my-track", "", 0, NULL, why, sizeof why) && strstr(why, "no folder") != NULL);
    CHECK(car_race_start_race_mod(&job, game, "/cd", project, p911, "my-track", "/u/mods/my-track", 1, NULL, why, sizeof why));
    run_job(&job);
    CHECK(!car_race_busy(&job) && job.finished && strstr(job.log, "Drive on the installed track my-track, night") != NULL && job.temp[0] == '\0' && !temps_left());
    /* a car you drive: one run, a photo, the scratch folder gone after */
    CHECK(car_race_start_photo(&job, game, "/cd", project, p911, "TR5", 1, NULL, why, sizeof why));
    CHECK(car_race_busy(&job) && !car_race_start_photo(&job, game, "/cd", project, p911, "TR5", 1, NULL, why, sizeof why) && strstr(why, "already") != NULL);
    run_job(&job);
    CHECK(!car_race_busy(&job) && job.finished && job.ok && job.photo != NULL && job.photo_serial == 1 && job.photo_night == 1);
    CHECK(strstr(job.summary, "Porsche 911 Carrera on Rusty Springs rally, night") != NULL && strstr(job.summary, " off") == NULL && strstr(job.summary, "TR5") == NULL);
    CHECK(strstr(job.log, "In-game photo: Porsche 911 Carrera on Rusty Springs rally, night") != NULL);
    CHECK(job.photo_w == 640 && job.photo_h == 480);   /* the size the game wrote (the fake's) */
    {   /* T6: what was switched off is said in the summary and the log */
        RaceLook look = car_race_look_default();
        look.reflections = 0;
        CHECK(car_race_start_photo(&job, game, "/cd", project, p911, "TR5", 0, &look, why, sizeof why));
        run_job(&job);
        CHECK(job.ok && strstr(job.summary, "Reflections off") != NULL && strstr(job.log, "Reflections off") != NULL);
    }
    CHECK(strstr(job.log, "fake game out") != NULL && strstr(job.log, "masks=") != NULL && strstr(job.log, "/proj/car_masks") != NULL);
    CHECK(job.temp[0] == '\0' && !temps_left());
    /* a traffic car found at once: the probe, then the shot following its slot */
    CHECK(car_race_start_photo(&job, game, "/cd", project, wagon, "CL1", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && job.photo_serial == 3 && job.photo_slot == 3 && strstr(job.summary, "slot 3") != NULL && strstr(job.summary, "800 ticks") != NULL && strstr(job.summary, "Coastal 1") != NULL && strstr(job.summary, "CL1") == NULL);
    CHECK(strstr(job.log, "follow=3") != NULL && strstr(job.log, "the car is in it") != NULL && !temps_left());
    /* a game that does not say who is in which slot (an older one) */
    setenv("FAKE_MODE", "old", 1);
    CHECK(car_race_start_photo(&job, game, "/cd", project, cop, "AL1", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(!job.ok && strstr(job.summary, "older") != NULL && !temps_left());
    /* the police car is in slot 3 of the fake: any car is found by its name */
    setenv("FAKE_MODE", "ok", 1);
    /* a game that fails: its exit code and its output are in the log, no photo */
    setenv("FAKE_MODE", "fail", 1);
    CHECK(car_race_start_photo(&job, game, "/cd", project, p911, "TR5", 0, NULL, why, sizeof why));
    run_job(&job);
    CHECK(!job.ok && strstr(job.summary, "exit code 3") != NULL && strstr(job.log, "no such track") != NULL && job.photo == NULL && !temps_left());
    /* Test drive: the game in its window, run to its end */
    setenv("FAKE_MODE", "ok", 1);
    CHECK(car_race_start_race(&job, game, "/cd", project, p911, "TR2", 1, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && strstr(job.summary, "ended") != NULL && !temps_left());
    /* Stop ends a game that does not */
    setenv("FAKE_MODE", "hang", 1);
    CHECK(car_race_start_race(&job, game, "/cd", project, p911, "TR2", 0, NULL, why, sizeof why));
    usleep(100000);
    CHECK(car_race_busy(&job));
    car_race_stop(&job);
    run_job(&job);
    CHECK(!car_race_busy(&job) && strstr(job.summary, "Stopped") != NULL && !temps_left());
    /* refusals: no game, a car that is not an original, an unknown track */
    CHECK(!car_race_start_race(&job, "/nonexistent/tnfs", "/cd", project, p911, "TR2", 0, NULL, why, sizeof why) && strstr(why, "Locate game") != NULL);
    CHECK(!car_race_start_race(&job, game, "/cd", project, NULL, "TR2", 0, NULL, why, sizeof why) && strstr(why, "Edit tweak") != NULL);
    CHECK(!car_race_start_race(&job, game, "/cd", project, p911, "ZZ9", 0, NULL, why, sizeof why));
    CHECK(!car_race_start_race(&job, game, "/cd", project, wagon, "TR5", 0, NULL, why, sizeof why) && strstr(why, "no traffic") != NULL && !temps_left());   /* nothing made before the refusal */
    car_race_free(&job);
    rmdir(project);
    unlink(game);
}

static void test_original_of(void)
{
    CarProject c;
    memset(&c, 0, sizeof c);
    snprintf(c.info.stem, sizeof c.info.stem, "%s", "P911");
    CHECK(car_race_original_of(&c) == car_export_car(index_of("P911")));
    snprintf(c.info.stem, sizeof c.info.stem, "%s", "TSUPRA");
    CHECK(car_race_original_of(&c) == car_export_car(index_of("TSupra")));
    snprintf(c.info.stem, sizeof c.info.stem, "%s", "C84");   /* a car of somebody's own */
    CHECK(car_race_original_of(&c) == NULL);
    c.masks_only = 1;
    snprintf(c.folder, sizeof c.folder, "%s", "axxess");
    CHECK(car_race_original_of(&c) == car_export_car(index_of("axxess")));
    snprintf(c.folder, sizeof c.folder, "%s", "NOPE");
    CHECK(car_race_original_of(&c) == NULL);
    c.masks_only = 0;
    snprintf(c.info.stem, sizeof c.info.stem, "%s", "WAGON");   /* a traffic car's kit (Export original car makes one now): its stem finds its original, of any kind */
    CHECK(car_race_original_of(&c) == car_export_car(index_of("Wagon")));
    snprintf(c.info.stem, sizeof c.info.stem, "%s", "COPMUST");
    CHECK(car_race_original_of(&c) == car_export_car(index_of("COPMUST")));
}

/* Test drive of a track piece (the track editor's Drive window): the menu's cars in its order, and the command, a time trial on the piece the run installed */
static void test_drive_command(void)
{
    const ExportCar *first = car_race_menu_car(0);
    CHECK(first != NULL && first->kind == EXPORT_DRIVABLE && car_race_menu_pick(first->model) == 0);   /* the menu's first */
    int all = 1;
    for (int pick = 0; pick < 8; ++pick) all &= car_race_menu_car(pick) != NULL && car_race_menu_pick(car_race_menu_car(pick)->model) == pick;
    CHECK(all && car_race_menu_car(8) == NULL && car_race_menu_car(-1) == NULL);

    char *env[] = { "HOME=/h", "TNFS_CAR_MASKS=/elsewhere", "PATH=/bin", NULL };
    RaceSetup s = { 0 };
    s.game = "/g/tnfs", s.cd = "/cd", s.project = "/p/loop", s.user = "/tmp/u", s.car = car_race_menu_car(3), s.piece = "loop";
    RaceCommand c;
    memset(&c, 0, sizeof c);
    char why[300];
    CHECK(car_race_command(&s, env, &c, why, sizeof why));
    CHECK(!has_arg(&c, "--mods") && arg_pair(&c, "--drive", "loop") && arg_pair(&c, "--car", "3") && arg_pair(&c, "--type", "0"));
    CHECK(arg_pair(&c, "--user", "/tmp/u") && arg_pair(&c, "--data", "/cd") && !has_arg(&c, "--racers") && !has_arg(&c, "--node"));
    CHECK(!has_env_key(&c, "TNFS_CAR_MASKS") && has_env(&c, "HOME=/h") && has_env(&c, "TNFS_MIDDAY=1"));   /* no masks of a car's project, and none of the person's TNFS_ */
    car_race_command_free(&c);   /* a command built again starts over: the words of the one before are let go */
    s.car = car_export_car(index_of("Wagon"));
    CHECK(!car_race_command(&s, env, &c, why, sizeof why) && strstr(why, "drive") != NULL);   /* a traffic car is not driven */
    s.car = car_race_menu_car(0), s.photo_ticks = 200, s.shot = "/tmp/f.ppm";
    CHECK(car_race_command(&s, env, &c, why, sizeof why));   /* the photo of a piece: a model number, one car, no HUD, headless */
    CHECK(arg_pair(&c, "--node", "200") && arg_pair(&c, "--screenshot", "/tmp/f.ppm") && arg_pair(&c, "--racers", "1") && !has_arg(&c, "--type"));
    CHECK(has_env(&c, "TNFS_NO_HUD=1") && has_env(&c, "SDL_VIDEO_DRIVER=dummy") && has_env(&c, "TNFS_AUTOPILOT=1") && has_env(&c, "TNFS_START_NODE=0"));
    car_race_command_free(&c);
    s.shot = NULL;
    CHECK(!car_race_command(&s, env, &c, why, sizeof why));   /* no file for the photo */
    s.photo_ticks = 0, s.piece = "../x";
    CHECK(!car_race_command(&s, env, &c, why, sizeof why));   /* an id that is no folder name */
    car_race_command_free(&c);
}

/* the whole Test drive against the fake game: installed into the scratch folder, the game's own log says whether it took the piece, Stop ends it */
static void test_drive_job(void)
{
    char game[600], why[300];
    make_fake_game(game, sizeof game);
    RaceJob job;
    memset(&job, 0, sizeof job);
    job.run.fd = -1;
    setenv("FAKE_MODE", "drive", 1);
    CHECK(car_race_start_drive(&job, game, "/cd", "/p/loop/build/loop.zip", "loop", car_race_menu_car(0), NULL, why, sizeof why));
    CHECK(car_race_busy(&job) && car_race_installing(&job));   /* the install runs in the job: the start does not wait for it (it takes a second) */
    for (int i = 0; i < 4000 && car_race_installing(&job) && car_race_poll(&job); ++i) usleep(5000);
    char from[700] = "";
    char path[700];
    snprintf(path, sizeof path, "%s/installed_from", job.temp);
    FILE *f = fopen(path, "r");
    if (f != NULL) (void)!fgets(from, sizeof from, f), fclose(f);
    CHECK(strncmp(from, "/p/loop/build/loop.zip", 22) == 0 && !car_race_installing(&job) && car_race_busy(&job));   /* the zip given, then the game */
    for (int i = 0; i < 4000 && job.piece_track == 0 && car_race_poll(&job); ++i) usleep(5000);
    CHECK_EQ_INT(job.piece_track, 18);   /* read from the game's log while it runs */
    CHECK(strstr(job.piece_line, "track piece: loop is track 18") != NULL);
    car_race_stop(&job);
    run_job(&job);
    CHECK(!car_race_busy(&job) && job.ok && strstr(job.summary, "loop") != NULL && strstr(job.summary, "track 18") != NULL);
    CHECK(strstr(job.log, "--drive loop") != NULL || strstr(job.log, "Drive") != NULL);
    CHECK(!temps_left());

    /* what the game saved in the drive is there for the next one */
    char kept[700];
    snprintf(kept, sizeof kept, "%s/studio-settings", base);
    car_race_set_studio(kept);
    for (int round = 0; round < 2; ++round) {
        CHECK(car_race_start_drive(&job, game, "/cd", "/p/loop/build/loop.zip", "loop", car_race_menu_car(0), NULL, why, sizeof why));
        for (int i = 0; i < 4000 && job.piece_track == 0 && car_race_poll(&job); ++i) usleep(5000);
        car_race_stop(&job);
        run_job(&job);
        CHECK(job.ok && strstr(job.log, round == 0 ? "had=no save=1" : "had=yes save=1") != NULL);
        CHECK(file_has(kept, "config.dat", "saved-by-the-game"));
        CHECK(!temps_left());
    }
    car_race_set_studio("");

    setenv("FAKE_MODE", "half", 1);   /* a line the game is still writing ("track 1" of "track 18") is not taken */
    CHECK(car_race_start_drive(&job, game, "/cd", "/p/loop/build/loop.zip", "loop", car_race_menu_car(0), NULL, why, sizeof why));
    for (int i = 0; i < 4000 && job.piece_track == 0 && car_race_poll(&job); ++i) usleep(5000);
    CHECK_EQ_INT(job.piece_track, 18);
    car_race_stop(&job);
    run_job(&job);
    CHECK(!temps_left());

    setenv("FAKE_MODE", "refused", 1);   /* the game does not take it: said, not ok */
    CHECK(car_race_start_drive(&job, game, "/cd", "/p/loop/build/loop.zip", "loop", car_race_menu_car(0), NULL, why, sizeof why));
    run_job(&job);
    CHECK(!job.ok && job.piece_track < 0 && strstr(job.summary, "refused") != NULL && strstr(job.summary, "already") != NULL);
    CHECK(!temps_left());

    CHECK(car_race_start_drive(&job, game, "/cd", "/p/broken.zip", "loop", car_race_menu_car(0), NULL, why, sizeof why));
    run_job(&job);   /* an install that fails: the game does not run, the job says why, nothing left */
    CHECK(!job.ok && strstr(job.summary, "status 4") != NULL && strstr(job.summary, "install") != NULL && strstr(job.log, "--drive") == NULL && !temps_left());
    CHECK(car_race_start_drive(&job, game, "/cd", "/p/loop.zip", "loop", car_race_menu_car(0), NULL, why, sizeof why));
    car_race_stop(&job);   /* Stop while it installs: no game after it */
    run_job(&job);
    CHECK(!job.ok && strstr(job.summary, "Stopped") != NULL && strstr(job.log, "--drive") == NULL && !temps_left());
    CHECK(!car_race_start_drive(&job, game, "/cd", "/p/loop.zip", "loop", car_export_car(index_of("Wagon")), NULL, why, sizeof why));
    car_race_free(&job);
}

/* Test drive with the workspace's own pieces (Studio M3 PR3): an own car on an original track, an own track with the game's car, both at once */
static void test_drive_pieces_command(void)
{
    char *env[] = { "HOME=/h", "TNFS_CAR_MASKS=/elsewhere", NULL };
    RaceSetup s = { 0 };
    RaceCommand c;
    char why[300];
    memset(&c, 0, sizeof c);
    s.game = "/g/tnfs", s.cd = "/cd", s.project = "/p/car", s.user = "/tmp/u", s.track = "TR1", s.car_piece = "mycar";
    CHECK(car_race_command(&s, env, &c, why, sizeof why));   /* an own car on an original track: --drive TR1 --car mycar, no --mods */
    CHECK(arg_pair(&c, "--drive", "TR1") && arg_pair(&c, "--car", "mycar") && arg_pair(&c, "--type", "0") && !has_arg(&c, "--mods") && !has_env_key(&c, "TNFS_CAR_MASKS") && has_env(&c, "TNFS_MIDDAY=1"));
    car_race_command_free(&c);
    s.piece = "loop";   /* both pieces: the track's id is the drive's, the car's id the car's */
    CHECK(car_race_command(&s, env, &c, why, sizeof why));
    CHECK(arg_pair(&c, "--drive", "loop") && arg_pair(&c, "--car", "mycar") && !has_arg(&c, "--mods"));
    car_race_command_free(&c);
    s.piece = NULL, s.track = "NOPE";
    CHECK(!car_race_command(&s, env, &c, why, sizeof why) && strstr(why, "track") != NULL);   /* an own car needs a track of the game's list */
    s.track = "CY1", s.car_piece = "../x";
    CHECK(!car_race_command(&s, env, &c, why, sizeof why) && strstr(why, "piece") != NULL);
    s.car_piece = NULL, s.car = car_race_menu_car(0), s.photo_ticks = 4, s.shot = "/tmp/f.ppm", s.from_node = 200, s.stage_photo = 1;
    CHECK(car_race_command(&s, env, &c, why, sizeof why));   /* the original's photo of the A/B: no piece, the node all the same */
    CHECK(arg_pair(&c, "--drive", "CY1") && has_env(&c, "TNFS_START_NODE=200") && !has_env_key(&c, "TNFS_DRIVE_STAGE"));
    car_race_command_free(&c);
}

static void test_drive_pieces_job(void)
{
    char game[600], why[300];
    make_fake_game(game, sizeof game);
    RaceJob job;
    memset(&job, 0, sizeof job);
    job.run.fd = -1;
    const ExportCar *car = car_race_menu_car(0);
    DrivePieces p = { 0 };
    CHECK(!car_race_start_pieces(&job, game, "/cd", &p, NULL, why, sizeof why) && strstr(why, "piece") != NULL);   /* no piece at all: the old Drive is for that */
    p.track_zip = "/p/loop.zip", p.track_id = "loop", p.car_zip = "/p/mycar.zip", p.car_id = "mycar";
    p.track_stem = "TR1";
    CHECK(!car_race_start_pieces(&job, game, "/cd", &p, NULL, why, sizeof why) && strstr(why, "track") != NULL);   /* an own track and an original one: one only */
    p.track_stem = NULL, p.car = car;
    CHECK(!car_race_start_pieces(&job, game, "/cd", &p, NULL, why, sizeof why) && strstr(why, "car") != NULL);
    p.car = NULL;
    p.track_id = "../x";
    CHECK(!car_race_start_pieces(&job, game, "/cd", &p, NULL, why, sizeof why) && strstr(why, "piece") != NULL);
    p.track_id = "loop";

    setenv("FAKE_MODE", "pieces", 1);   /* both installed, one after the other, then one game that takes both */
    CHECK(car_race_start_pieces(&job, game, "/cd", &p, NULL, why, sizeof why));
    CHECK(car_race_installing(&job));
    for (int i = 0; i < 4000 && car_race_installing(&job) && car_race_poll(&job); ++i) usleep(5000);
    char from[700] = "", path[700];
    snprintf(path, sizeof path, "%s/installed_from", job.temp);
    FILE *f = fopen(path, "r");
    if (f != NULL) (void)!fgets(from, sizeof from, f), fclose(f);
    CHECK(strncmp(from, "/p/mycar.zip", 12) == 0);   /* the last installed is the car's: the track's went first */
    snprintf(path, sizeof path, "%s/editions/studio-test.ini", job.own[3]);
    char ini[4096] = "";
    f = fopen(path, "r");
    if (f != NULL) ini[fread(ini, 1, sizeof ini - 1, f)] = '\0', fclose(f);
    CHECK(strstr(ini, "loop") != NULL && strstr(ini, "mycar") != NULL);
    snprintf(path, sizeof path, "%s/restomod.cfg", job.own[3]);
    char cfg[4096] = "";
    f = fopen(path, "r");
    if (f != NULL) cfg[fread(cfg, 1, sizeof cfg - 1, f)] = '\0', fclose(f);
    CHECK(strstr(cfg, "light_time=day\n") != NULL && strstr(cfg, "light_time=night") == NULL);   /* by day unless the pieces say night */
    for (int i = 0; i < 4000 && (job.piece_track == 0 || job.car_piece_n == 0) && car_race_poll(&job); ++i) usleep(5000);
    CHECK_EQ_INT(job.piece_track, 18);
    CHECK_EQ_INT(job.car_piece_n, 9);
    CHECK(strstr(job.log, "--drive loop") != NULL || strstr(job.log, "Drive") != NULL);
    car_race_stop(&job);
    run_job(&job);
    CHECK(!car_race_busy(&job) && job.ok && strstr(job.summary, "car 9") != NULL && strstr(job.summary, "track 18") != NULL);
    CHECK(!temps_left());

    setenv("FAKE_MODE", "carrefused", 1);   /* the game does not take the car: said, not ok */
    CHECK(car_race_start_pieces(&job, game, "/cd", &p, NULL, why, sizeof why));
    run_job(&job);
    CHECK(!job.ok && strstr(job.summary, "mycar") != NULL && strstr(job.summary, "refused") != NULL && !temps_left());

    p.night = 1;   /* the same pieces at night: the scratch folder's restomod.cfg says so and the job's note too */
    setenv("FAKE_MODE", "pieces", 1);
    CHECK(car_race_start_pieces(&job, game, "/cd", &p, NULL, why, sizeof why));
    snprintf(path, sizeof path, "%s/restomod.cfg", job.own[3]);
    cfg[0] = '\0';
    f = fopen(path, "r");
    if (f != NULL) cfg[fread(cfg, 1, sizeof cfg - 1, f)] = '\0', fclose(f);
    CHECK(strstr(cfg, "light_time=night\n") != NULL && strstr(cfg, "light_effects=1\n") != NULL && job.setup.night == 1 && strstr(job.log, "night") != NULL);
    car_race_stop(&job);
    run_job(&job);
    p.night = 0;

    DrivePieces q = { 0 };   /* an own car alone, on an original track */
    q.car_zip = "/p/mycar.zip", q.car_id = "mycar", q.track_stem = "TR1";
    setenv("FAKE_MODE", "caronly", 1);
    CHECK(car_race_start_pieces(&job, game, "/cd", &q, NULL, why, sizeof why));
    for (int i = 0; i < 4000 && job.car_piece_n == 0 && car_race_poll(&job); ++i) usleep(5000);
    CHECK_EQ_INT(job.car_piece_n, 9);
    car_race_stop(&job);
    run_job(&job);
    CHECK(job.ok && strstr(job.summary, "car 9") != NULL && !temps_left());

    DrivePieces t = { 0 };   /* an own track with the game's car */
    t.track_zip = "/p/loop.zip", t.track_id = "loop", t.car = car;
    setenv("FAKE_MODE", "drive", 1);
    CHECK(car_race_start_pieces(&job, game, "/cd", &t, NULL, why, sizeof why));
    for (int i = 0; i < 4000 && job.piece_track == 0 && car_race_poll(&job); ++i) usleep(5000);
    CHECK_EQ_INT(job.piece_track, 18);
    car_race_stop(&job);
    run_job(&job);
    CHECK(job.ok && !temps_left());

    char inst_track[600], inst_car[600], ipath[800];   /* pieces installed in the player's folder: copied into the scratch folder, no installer run */
    snprintf(inst_track, sizeof inst_track, "%s/inst_loop", base), snprintf(inst_car, sizeof inst_car, "%s/inst_mycar", base);
    mkdir(inst_track, 0777), mkdir(inst_car, 0777);
    snprintf(ipath, sizeof ipath, "%s/mod.ini", inst_track);
    write_text_file(ipath, "id=loop\nname=Loop\nversion=1\ntype=track\nkind=circuit\n", 0644);
    snprintf(ipath, sizeof ipath, "%s/mod.ini", inst_car);
    write_text_file(ipath, "id=mycar\nname=My car\nversion=1\ntype=car\nstem=MYCAR\n", 0644);
    DrivePieces m = { 0 };
    m.track_id = "loop", m.track_dir = inst_track, m.car_id = "mycar", m.car_dir = inst_car;
    setenv("FAKE_MODE", "pieces", 1);
    CHECK(car_race_start_pieces(&job, game, "/cd", &m, NULL, why, sizeof why));
    CHECK(!car_race_installing(&job));
    CHECK_EQ_INT(job.setup.laps, RACE_CIRCUIT_LAPS);
    struct stat ist;
    snprintf(ipath, sizeof ipath, "%s/mods/loop/mod.ini", job.own[3]);
    CHECK(stat(ipath, &ist) == 0);
    snprintf(ipath, sizeof ipath, "%s/mods/mycar/mod.ini", job.own[3]);
    CHECK(stat(ipath, &ist) == 0);
    for (int i = 0; i < 4000 && job.car_piece_n == 0 && car_race_poll(&job); ++i) usleep(5000);
    CHECK_EQ_INT(job.car_piece_n, 9);
    car_race_stop(&job);
    run_job(&job);
    CHECK(job.ok && !temps_left());

    m.track_dir = NULL, m.track_zip = "/p/loop.zip";   /* an installed car with a track of the workspace: the installer runs for the track alone */
    setenv("FAKE_MODE", "pieces", 1);
    CHECK(car_race_start_pieces(&job, game, "/cd", &m, NULL, why, sizeof why) && car_race_installing(&job));
    run_job(&job);
    CHECK(job.ok && !temps_left());
    m.car_id = "loop";   /* one id cannot be two pieces of one player folder */
    CHECK(!car_race_start_pieces(&job, game, "/cd", &m, NULL, why, sizeof why) && strstr(why, "id") != NULL);

    t.photo = 1, t.from_node = 300;   /* the A/B's photos of a whole track: the track's own installed first, one frame at the node, a picture in the job */
    setenv("FAKE_MODE", "shot", 1);
    int serial = job.photo_serial;
    CHECK(car_race_start_pieces(&job, game, "/cd", &t, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && job.photo != NULL && job.photo_serial == serial + 1 && !temps_left());

    DrivePieces o = { 0 };   /* and the stage it was cloned from: no piece at all, which only a photo may have */
    o.track_stem = "TR1", o.car = car, o.photo = 1, o.from_node = 300;
    serial = job.photo_serial;
    CHECK(car_race_start_pieces(&job, game, "/cd", &o, NULL, why, sizeof why));
    run_job(&job);
    CHECK(job.ok && job.photo != NULL && job.photo_serial == serial + 1 && !temps_left());
    car_race_free(&job);
}

/* In-game photo of a car with its tweak: the tweak is installed into the scratch folder like a Test drive's, the photo is taken by the game that took it, and the run has no masks env */
static void test_photo_tweak(void)
{
    char game[600], why[300];
    make_fake_game(game, sizeof game);
    RaceJob job;
    memset(&job, 0, sizeof job);
    job.run.fd = -1;
    const ExportCar *p911 = car_export_car(index_of("P911")), *wagon = car_export_car(index_of("Wagon"));
    CHECK(!car_race_start_photo_tweak(&job, game, "/cd", wagon, "CL1", 0, NULL, "/p/t.zip", "mine", why, sizeof why) && strstr(why, "drive") != NULL);   /* a traffic car has no tweak to see */
    CHECK(!car_race_start_photo_tweak(&job, game, "/cd", p911, "TR5", 0, NULL, "/p/t.zip", "../x", why, sizeof why) && strstr(why, "piece") != NULL);
    CHECK(!car_race_start_photo_tweak(&job, game, "/cd", p911, "NOPE", 0, NULL, "/p/t.zip", "mine", why, sizeof why) && strstr(why, "track") != NULL);
    CHECK(!car_race_busy(&job) && !temps_left());

    setenv("FAKE_MODE", "ok", 1);
    CHECK(car_race_start_photo_tweak(&job, game, "/cd", p911, "TR5", 0, NULL, "/p/t.zip", "mine", why, sizeof why));
    CHECK(car_race_installing(&job) && job.setup.tweaked && job.setup.photo_ticks == RACE_TICKS_DRIVEN);
    run_job(&job);
    CHECK(job.ok && job.photo != NULL && strstr(job.log, "In-game photo") != NULL && strstr(job.log, "masks= saw= dashsaw=") != NULL);   /* the game had no TNFS_CAR_MASKS */
    CHECK(!car_race_busy(&job) && !temps_left());
    car_race_free(&job);
}

/* The look's weather (2026-12-01: rain in Test drive, to see the wipers on a dash): rain or a storm gives the game the weather and the wipers on, a photo and a
 * window alike; fog the weather alone; clear neither, and the person's own TNFS_WEATHER never reaches the test. The look's summary names a weather that is not clear. */
static void test_weather_command(void)
{
    char *base_env[] = { "HOME=/h", "TNFS_WEATHER=storm", "TNFS_WIPERS=0", NULL };
    static const char *const WORDS[] = { "clear", "fog", "rain", "storm" };
    RaceCommand c;
    char why[300];
    for (int w = 0; w < RACE_WEATHERS; ++w) {
        for (int window = 0; window < 2; ++window) {
            RaceSetup s = setup_of("ANSX", "TR5", 0, window ? 0 : RACE_TICKS_DRIVEN);
            s.cockpit = 1, s.weather = w;
            CHECK(car_race_command(&s, base_env, &c, why, sizeof why));
            char want[32];
            snprintf(want, sizeof want, "TNFS_WEATHER=%s", WORDS[w]);
            CHECK(w == 0 ? !has_env_key(&c, "TNFS_WEATHER") : has_env(&c, want));
            CHECK(w >= 2 ? has_env(&c, "TNFS_WIPERS=1") : !has_env_key(&c, "TNFS_WIPERS"));
            CHECK(!has_env(&c, "TNFS_WEATHER=storm") || w == 3);
            car_race_command_free(&c);
        }
        CHECK(strcmp(car_race_weather_name(w), (const char *[]){ "Clear", "Fog", "Rain", "Storm" }[w]) == 0);
    }
    CHECK(car_race_weather_name(-1) == NULL && car_race_weather_name(RACE_WEATHERS) == NULL);
    RaceSetup piece = { 0 };   /* the track editor's test drive (Drive window) shares the Look: its weather too */
    piece.game = "/g/tnfs", piece.cd = "/cd", piece.project = "/p/loop", piece.user = "/tmp/u", piece.car = car_race_menu_car(3), piece.piece = "loop", piece.weather = 2;
    CHECK(car_race_command(&piece, base_env, &c, why, sizeof why));
    CHECK(has_env(&c, "TNFS_WEATHER=rain") && has_env(&c, "TNFS_WIPERS=1") && !has_env(&c, "TNFS_WEATHER=storm"));
    car_race_command_free(&c);
    piece.weather = 0;
    CHECK(car_race_command(&piece, base_env, &c, why, sizeof why));
    CHECK(!has_env_key(&c, "TNFS_WEATHER") && !has_env_key(&c, "TNFS_WIPERS"));
    car_race_command_free(&c);
    RaceSetup s = setup_of("ANSX", "TR5", 0, 0);
    s.weather = RACE_WEATHERS;   /* out of range: refused, not run as some other weather */
    CHECK(!car_race_command(&s, base_env, &c, why, sizeof why) && strstr(why, "weather") != NULL);
    RaceLook look = car_race_look_default();
    CHECK(look.weather == 0);
    char off[200];
    look.weather = 2;
    car_race_look_off(&look, off, sizeof off);
    CHECK(strcmp(off, "Rain") == 0);
    look.reflections = 0, look.weather = 3;
    car_race_look_off(&look, off, sizeof off);
    CHECK(strcmp(off, "Reflections off, Storm") == 0);
}

/* where there are no links (Windows) the kit's flat folder of masks is copied instead */
static void test_copy_folder(void)
{
    char from[600], to[600], path[700];
    snprintf(from, sizeof from, "%s/copy_from", base), snprintf(to, sizeof to, "%s/copy_to", base);
    mkdir(from, 0777), mkdir(to, 0777);
    snprintf(path, sizeof path, "%s/side_mask.png", from);
    write_text_file(path, "not a png", 0644);
    CHECK(car_race_copy_folder(from, to));
    snprintf(path, sizeof path, "%s/side_mask.png", to);
    struct stat st;
    CHECK(lstat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size == 9);   /* a file of its own, not a link */
    CHECK(!car_race_copy_folder("/no/such/folder", to));
}
