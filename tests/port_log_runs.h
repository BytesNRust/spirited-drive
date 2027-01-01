/* test_port_log.c: second copies, moving older runs and their size limits. Part of that file: included there, where these were, so one run counts every check. */

/* a second copy of the game (--mods-list, --install, a second LAN player) while the first runs: it moves nothing and writes a file of its own */
static void test_second_copy(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_second_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[260], text[1024];
    numbered(dir, 0, path, sizeof path);
    port_log_set_verbose(0);
#ifdef _WIN32
    snprintf(other, sizeof other, "%s.lock", path);
    put(path, FORMAT_LINE "first 1\n");
    const HANDLE held = CreateFileA(other, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);   /* the first copy's lock */
    CHECK(held != INVALID_HANDLE_VALUE);
#else
    int ready[2], go[2];
    CHECK(pipe(ready) == 0 && pipe(go) == 0);
    fflush(NULL);
    const pid_t child = fork();
    if (child == 0) {   /* the first copy: it runs while this one starts and ends, and then dies without an end */
        char c = 0;
        if (!port_log_open_file(path)) _exit(1);
        port_log("first 1\n");
        if (write(ready[1], &c, 1) != 1 || read(go[0], &c, 1) != 1) _exit(1);
        port_log("first 2\n");
        _exit(0);
    }
    char c = 0;
    CHECK(read(ready[0], &c, 1) == 1);
#endif
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log("second\n");
    port_log_exit();
#ifdef _WIN32
    CloseHandle(held);
#else
    CHECK(write(go[1], &c, 1) == 1);
    int status = -1;
    CHECK(waitpid(child, &status, 0) == child && status == 0);
    close(ready[0]), close(ready[1]), close(go[0]), close(go[1]);
#endif
    text_of(path, text, sizeof text);
    CHECK(strstr(text, "first 1\n") != NULL);
    CHECK(strstr(text, "second\n") == NULL && strstr(text, "exit: ") == NULL);   /* the first one's log is its own */
#ifndef _WIN32
    CHECK(strstr(text, "first 2\n") != NULL);
#endif
    snprintf(other, sizeof other, "%s/spirited-drive-second.log", dir);
    CHECK(strstr(text_of(other, text, sizeof text), "second\nexit: clean\n") != NULL);
    CHECK_EQ_INT(run_count(dir), 0);
    numbered(dir, -1, other, sizeof other);
    CHECK_EQ_INT((int)size_of(other), -1);
    CHECK_EQ_INT(port_log_open_file(path), 1);   /* the next run: the first copy did not end, and the second's end does not hide it */
    CHECK(strstr(text_of(path, text, sizeof text), "did not end cleanly") != NULL);
    port_log_close_file();
    remove_log_dir(dir);
}

/* a move that is refused (a scanner has the file) is tried again; one that cannot succeed (no such file) is not */
typedef struct { LogMove answer[4]; int tried, paused; } Moves;
static LogMove try_move(void *at)
{
    Moves *m = at;
    const int now = m->tried++;
    return m->answer[now < 3 ? now : 3];
}
static void pause_move(void *at) { ((Moves *)at)->paused++; }
static void test_move_retry(void)
{
    Moves missing = {{LOG_MOVE_HOPELESS, LOG_MOVE_HOPELESS, LOG_MOVE_HOPELESS, LOG_MOVE_HOPELESS}, 0, 0};
    CHECK_EQ_INT(log_move_retry(try_move, pause_move, &missing, 250), 0);
    CHECK(missing.tried == 1 && missing.paused == 0);
    Moves briefly = {{LOG_MOVE_REFUSED, LOG_MOVE_REFUSED, LOG_MOVE_DONE, LOG_MOVE_DONE}, 0, 0};
    CHECK_EQ_INT(log_move_retry(try_move, pause_move, &briefly, 250), 1);
    CHECK(briefly.tried == 3 && briefly.paused == 2);
    Moves always = {{LOG_MOVE_REFUSED, LOG_MOVE_REFUSED, LOG_MOVE_REFUSED, LOG_MOVE_REFUSED}, 0, 0};
    CHECK_EQ_INT(log_move_retry(try_move, pause_move, &always, 5), 0);
    CHECK(always.tried == 5 && always.paused == 4);
#ifdef _WIN32   /* the real moves: a start with no older runs does not wait for them */
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_quick_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220];
    numbered(dir, 0, path, sizeof path);
    put(path, FORMAT_LINE "exit: clean\n");
    const ULONGLONG from = GetTickCount64();
    CHECK_EQ_INT(port_log_open_file(path), 1);
    CHECK(GetTickCount64() - from < 400);
    port_log_close_file();
    remove_log_dir(dir);
#endif
}

/* two starts in the same second: the run before is not written over by the one after it, it gets "-2" */
static void test_same_second(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_same_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[260], text[512], names[8][PORT_LOG_RUN_NAME];
    numbered(dir, 0, path, sizeof path);
    put(path, FORMAT_LINE "started: 2026-12-03 07:14:22 (local time)\nlast\nexit: clean\n");
    snprintf(other, sizeof other, "%s/spirited-drive-20261203-071422.log", dir);
    put(other, "already here\n");
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log_exit();
    CHECK(strcmp(text_of(other, text, sizeof text), "already here\n") == 0);
    CHECK_EQ_INT(port_log_runs(path, names, 8), 2);
    snprintf(other, sizeof other, "%s/%s", dir, names[0]);
    CHECK(strstr(names[0], "-2.log") != NULL && strstr(text_of(other, text, sizeof text), "last\nexit: clean\n") != NULL);   /* the newer one is first */
    remove_log_dir(dir);
}

/* a run with no window (--install, --mods-list, --update-check) leaves the game's runs where they are */
static void test_command_run(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_command_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[260], text[512];
    numbered(dir, 0, path, sizeof path);
    put(path, FORMAT_LINE "a race, no end\n");
    port_log_set_verbose(0);
    port_log_set_command_run(1);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log("mods: none\n");
    port_log_exit();
    port_log_set_command_run(0);
    CHECK(strcmp(text_of(path, text, sizeof text), FORMAT_LINE "a race, no end\n") == 0);
    CHECK_EQ_INT(run_count(dir), 0);
    snprintf(other, sizeof other, "%s/spirited-drive-command.log", dir);
    CHECK(strcmp(text_of(other, text, sizeof text), FORMAT_LINE "mods: none\nexit: clean\n") == 0);
    remove_log_dir(dir);
}

/* the end is written and the file stays open: another thread can still be saying something when the program ends */
static void test_line_after_exit(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_late_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], text[256];
    numbered(dir, 0, path, sizeof path);
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log_exit();
    port_log("late\n");
    CHECK(strcmp(text_of(path, text, sizeof text), FORMAT_LINE "exit: clean\nlate\n") == 0);
    remove_log_dir(dir);
}

/* the scripted input's WAIT: a line containing the text, logged after the watch was armed, from any of the three, quiet or not */
/* port_log_marks counts the lines that start with "mark:" (the frame capture logs the first frame after one, for menu_walk.sh), whichever of the calls logs them */
static void test_marks(void)
{
    port_log_set_verbose(0);
    const unsigned before = port_log_marks();
    port_log("not a mark: mark:inside\n");
    CHECK_EQ_INT((int)(port_log_marks() - before), 0);
    port_log("mark:screen=%s\n", "central");
    CHECK_EQ_INT((int)(port_log_marks() - before), 1);
    port_log_detail("mark:list_row=%d\n", 2);   /* quiet: a detail goes nowhere, not to the file either */
    CHECK_EQ_INT((int)(port_log_marks() - before), 1);
    port_out("mark:out\n");
    CHECK_EQ_INT((int)(port_log_marks() - before), 2);
    port_log("capture: frame_00001.ppm\n");
    CHECK_EQ_INT((int)(port_log_marks() - before), 2);
}

static void test_watch(void)
{
    port_log_set_verbose(0);
    port_log("mark:before\n");
    port_log_watch("mark:before");
    CHECK_EQ_INT(port_log_watch_hit(), 0);                   /* lines logged before arming do not count */
    port_log("something else %d\n", 3);
    CHECK_EQ_INT(port_log_watch_hit(), 0);
    port_log("mark:before humans=2\n");
    CHECK_EQ_INT(port_log_watch_hit(), 1);                   /* a substring of a line, though the console is quiet */
    port_log_watch("mark:out");
    CHECK_EQ_INT(port_log_watch_hit(), 0);                   /* arming again clears it */
    port_out("mark:out\n");
    CHECK_EQ_INT(port_log_watch_hit(), 1);
    port_log_watch("mark:fatal");
    fflush(NULL);
    const int saved = dup(2);
    const int quiet = open("/dev/null", 1);
    dup2(quiet, 2);
    port_fatal("mark:fatal\n");
    dup2(saved, 2), close(saved), close(quiet);
    CHECK_EQ_INT(port_log_watch_hit(), 1);
    port_log_watch("");
    port_log("x\n");
    CHECK_EQ_INT(port_log_watch_hit(), 0);                   /* nothing watched */
}

/* the logs live in the player's folder's "logs" subfolder (port_log_open_in): the run's log opens there, the logs an older version left beside the player's files move in once and keep their
 * names, one that is already there is not written over, and the player's folder (not "logs") is what the file does not name */
static int exists(const char *path) { return size_of(path) >= 0; }

static void test_logs_folder(void)
{
    char none[8];
    port_log_close_file();
    CHECK_EQ_INT(port_log_dir(none, sizeof none), 0);   /* no log was opened through port_log_open_in: no folder to say */
    char dir[] = "/tmp/tnfs_port_log_logs_XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char logs[240], cur[260], one[260], unclean[260], old_cur[260], old_one[260], old_unclean[260], old_second[260], moved_second[260], text[1024];
    snprintf(logs, sizeof logs, "%s/logs", dir);
    snprintf(cur, sizeof cur, "%s/spirited-drive.log", logs);
    snprintf(unclean, sizeof unclean, "%s/spirited-drive-unclean.log", logs);
    snprintf(old_cur, sizeof old_cur, "%s/spirited-drive.log", dir);
    snprintf(old_one, sizeof old_one, "%s/spirited-drive-1.log", dir);
    snprintf(old_unclean, sizeof old_unclean, "%s/spirited-drive-unclean.log", dir);
    snprintf(old_second, sizeof old_second, "%s/spirited-drive-second.log", dir);
    snprintf(moved_second, sizeof moved_second, "%s/spirited-drive-second.log", logs);
    setenv("HOME", "/hm/pat", 1);
    unsetenv("USERPROFILE");
    unsetenv("TNFS_LOG_RAW");
    port_log_set_verbose(0);
    put(old_cur, "log: format 2\nlast run\nexit: clean\n");
    put(old_one, "log: format 2\nthe run before\nexit: clean\n");
    put(old_unclean, "log: format 2\na crash\n");
    put(old_second, "log: format 2\na second copy\nexit: clean\n");

    CHECK_EQ_INT(port_log_open_in(dir), 1);
    char where[300];
    CHECK_EQ_INT(port_log_dir(where, sizeof where), 1);   /* the folder the log really is in: logs/ */
    CHECK(strcmp(where, logs) == 0);
    port_log("under %s/mods\n", dir);
    port_log_exit();
    CHECK(exists(cur));                                          /* this run's log is in logs/ */
    CHECK(!exists(old_cur) && !exists(old_one) && !exists(old_unclean) && !exists(old_second));   /* nothing is left beside the player's files */
    CHECK(strstr(text_of(unclean, text, sizeof text), "a crash") != NULL);   /* the names are kept */
    CHECK(strstr(text_of(moved_second, text, sizeof text), "a second copy") != NULL);
    CHECK(strstr(text_of(latest_run(logs, one, sizeof one), text, sizeof text), "last run") != NULL);   /* the last run of the old place is the run before this one */
    text_of(cur, text, sizeof text);
    CHECK(strstr(text, "under <user>/mods\n") != NULL);           /* the player's folder is written <user>, not logs/'s parent only */
    CHECK(strstr(text, dir) == NULL);

    /* the second start moves nothing and writes nothing over a log that is there */
    put(old_cur, "log: format 2\nnot to be moved over\nexit: clean\n");   /* something put beside the player's files later */
    CHECK_EQ_INT(port_log_open_in(dir), 1);
    port_log_exit();
    CHECK(exists(old_cur));                                      /* only an older version's logs are moved, and only once: the folder was made already */
    CHECK(strstr(text_of(unclean, text, sizeof text), "a crash") != NULL);
    port_log_close_file();
    unlink(old_cur);
    remove_log_dir(logs);
    rmdir(dir);
}

/* another program's log in its own folder (Studio's): the same files, under its own name; the game's older logs beside it are not its business */
static void test_logs_folder_named(void)
{
    char dir[] = "/tmp/tnfs_port_log_named_XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char logs[240], cur[260], old_game[260], text[1024];
    snprintf(logs, sizeof logs, "%s/logs", dir);
    snprintf(cur, sizeof cur, "%s/studio.log", logs);
    snprintf(old_game, sizeof old_game, "%s/spirited-drive.log", dir);
    put(old_game, "log: format 2\nthe game's\nexit: clean\n");
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_named(dir, "studio.log"), 1);
    port_log("studio run\n");
    port_log_exit();
    CHECK(exists(old_game));
    CHECK(strstr(text_of(cur, text, sizeof text), "studio run\nexit: clean\n") != NULL);
    CHECK_EQ_INT(port_log_open_named(dir, "studio.log"), 1);   /* the next run keeps the one before under its time */
    port_log_exit();
    char names[8][PORT_LOG_RUN_NAME];
    CHECK_EQ_INT(port_log_runs(cur, names, 8), 1);
    CHECK(strncmp(names[0], "studio-", 7) == 0);
    port_log_close_file();
    remove_log_dir(logs);
    unlink(old_game);
    rmdir(dir);
}

/* the logs folder cannot be made or opened (a file named "logs" is in the way): the run does not lose its log, it is beside the player's files as before and says why */
static void test_logs_folder_unusable(void)
{
    char dir[] = "/tmp/tnfs_port_log_nologs_XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char blocker[260], cur[260], text[1024];
    snprintf(blocker, sizeof blocker, "%s/logs", dir);
    snprintf(cur, sizeof cur, "%s/spirited-drive.log", dir);
    put(blocker, "not a folder\n");
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_in(dir), 1);               /* the log opens, beside the player's files */
    char where[300];
    CHECK_EQ_INT(port_log_dir(where, sizeof where), 1);   /* and that is the folder Open the log folder shows, not an empty logs/ */
    CHECK(strcmp(where, dir) == 0);
    port_log("this run\n");
    port_log_exit();
    text_of(cur, text, sizeof text);
    CHECK(strstr(text, "this run\nexit: clean\n") != NULL);
    CHECK(strstr(text, "logs folder") != NULL);            /* and the log says why it is not in the logs folder */
    CHECK(strstr(text, dir) == NULL);                     /* with no path of the player's */
    port_log_close_file();
    unlink(blocker);
    remove_log_dir(dir);
}

/* a file of `mb` megabytes (plus `extra` bytes), sparse */
static void put_sized(const char *path, long mb, long extra)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) {
        fseek(f, mb * 1024 * 1024 + extra - 1, SEEK_SET);
        fputc('x', f);
        fclose(f);
    }
}

static void new_edge_dir(char *dir)
{
    strcpy(dir, "/tmp/tnfs_port_log_edge_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
}

/* the deletion boundaries: the oldest go first and a newer run is never deleted for an older one that is smaller (the sweep stops at the first that does not fit); a run of exactly what is
 * left (20 MB less the room of the new run) stays and one byte more goes; only a regular file named as a run is ever deleted */
static void test_sweep_boundaries(void)
{
    char dir[64];
    new_edge_dir(dir);
    char path[220], other[300], names[64][PORT_LOG_RUN_NAME];
    numbered(dir, 0, path, sizeof path);
    port_log_set_verbose(0);
    /* newest small, a large one, an older small one: the large does not fit, and so neither does what is older than it */
    snprintf(other, sizeof other, "%s/spirited-drive-20261103-000000.log", dir);
    put_sized(other, 1, 0);
    snprintf(other, sizeof other, "%s/spirited-drive-20261102-000000.log", dir);
    put_sized(other, 16, 0);
    snprintf(other, sizeof other, "%s/spirited-drive-20261101-000000.log", dir);
    put_sized(other, 1, 0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log_exit();
    CHECK_EQ_INT(port_log_runs(path, names, 64), 1);
    CHECK(strstr(names[0], "20261103") != NULL);
    remove_log_dir(dir);
    new_edge_dir(dir);   /* a new folder: mkdtemp fills a template once */
    numbered(dir, 0, path, sizeof path);
    /* exactly the room that is left: kept; one byte more: gone */
    snprintf(other, sizeof other, "%s/spirited-drive-20261101-000000.log", dir);
    put_sized(other, 16, 0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log_exit();
    CHECK_EQ_INT(run_count(dir), 1);
    remove_log_dir(dir);
    new_edge_dir(dir);
    numbered(dir, 0, path, sizeof path);
    snprintf(other, sizeof other, "%s/spirited-drive-20261101-000000.log", dir);
    put_sized(other, 16, 1);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log_exit();
    CHECK_EQ_INT(run_count(dir), 0);
    remove_log_dir(dir);
}

/* what is not a run is not touched by a sweep, however many runs there are: the logs apart, the lock, a file of the player's, a name that is nearly a run's, a folder, and a link named as a run
 * (whose target is not rewritten either) */
static void test_sweep_leaves_the_rest(void)
{
    char dir[] = "/tmp/tnfs_port_log_rest_XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[300], target[300], text[256];
    numbered(dir, 0, path, sizeof path);
    static const char *const keep[] = { "spirited-drive-unclean.log", "spirited-drive-second.log", "spirited-drive-command.log", "spirited-drive.log.lock", "spirited-drive-foo.log",
                                        "spirited-drive-2026.log", "spirited-drive-20261101-0000.log", "notes.txt", "spirited-drive-20261101-000000.log.bak" };
    for (size_t i = 0; i < sizeof keep / sizeof keep[0]; i++) {
        snprintf(other, sizeof other, "%s/%s", dir, keep[i]);
        put(other, "kept\n");
    }
    snprintf(other, sizeof other, "%s/spirited-drive-20200101-000000.log", dir);   /* an empty folder named as a run */
    CHECK(make_dir(other) == 0);
    snprintf(target, sizeof target, "%s/outside.txt", dir);
    put(target, "/hm/pat/outside\n");
#ifndef _WIN32
    snprintf(other, sizeof other, "%s/spirited-drive-20200102-000000.log", dir);
    CHECK(symlink("outside.txt", other) == 0);                                      /* a link named as a run */
#endif
    setenv("HOME", "/hm/pat", 1);
    unsetenv("TNFS_LOG_RAW");
    port_log_set_verbose(0);
    for (int run = 1; run <= 60; run++) {
        CHECK_EQ_INT(port_log_open_file(path), 1);
        port_log("run %d\n", run);
        port_log_exit();
    }
    port_log_close_file();   /* the last run's log and its lock are still open here, and Windows opens the lock file shared with nobody: the kept files are read once they are closed */
    for (size_t i = 0; i < sizeof keep / sizeof keep[0]; i++) {
        snprintf(other, sizeof other, "%s/%s", dir, keep[i]);
        CHECK(strcmp(text_of(other, text, sizeof text), "kept\n") == 0);
    }
    snprintf(other, sizeof other, "%s/spirited-drive-20200101-000000.log", dir);
    CHECK(rmdir(other) == 0);                                                       /* the folder is still there, empty */
    CHECK(strcmp(text_of(target, text, sizeof text), "/hm/pat/outside\n") == 0);   /* the link's target was not rewritten */
#ifndef _WIN32
    snprintf(other, sizeof other, "%s/spirited-drive-20200102-000000.log", dir);
    CHECK(unlink(other) == 0);                                                      /* nor the link deleted */
#endif
    remove_log_dir(dir);
}

/* an older version's numbered log that cannot be moved (here: the folder cannot be written to) is not deleted for it: it stays, and the next start puts it under its time */
static void test_old_log_stays_when_it_cannot_move(void)
{
#ifndef _WIN32
    if (geteuid() == 0) return;
    char dir[] = "/tmp/tnfs_port_log_stay_XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[260], names[8][PORT_LOG_RUN_NAME];
    numbered(dir, 0, path, sizeof path);
    snprintf(other, sizeof other, "%s/spirited-drive-3.log", dir);
    put(other, "old third\n");
    CHECK(chmod(dir, 0500) == 0);
    port_log_set_verbose(0);
    (void)port_log_open_file(path);   /* no room for a log either: it does not open; what matters is the file */
    CHECK(chmod(dir, 0700) == 0);
    CHECK(size_of(other) > 0);
    CHECK_EQ_INT(port_log_open_file(path), 1);   /* writable again: it is put under its time */
    port_log_exit();
    CHECK_EQ_INT((int)size_of(other), -1);
    CHECK_EQ_INT(port_log_runs(path, names, 8), 1);
    remove_log_dir(dir);
#endif
}
