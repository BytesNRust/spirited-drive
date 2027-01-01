/* The console log (port_log.h): quiet unless TNFS_VERBOSE is set or asked for, fatal errors always. */
#include "game/sys/port_log.h"
#include "test.h"
#include "test_tmp.h"

#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define make_dir(path) _mkdir(path)
#else
#include <sys/wait.h>
#define make_dir(path) mkdir(path, 0700)
#endif

/* the line a run opens with when the one before it did not end cleanly (the size of the file it makes is what the first test counts) */
#define FORMAT_LINE "log: format 2\n"   /* every log opens with it: a log without it is an older version's */
#define UNCLEAN_LINE "previous run: did not end cleanly (kept as spirited-drive-unclean.log)\n"

/* what `f` wrote to stderr / stdout, read back through a file */
static long written(void (*f)(void), int fd)
{
    char name[256]; test_tmp_template(name, sizeof name, "tnfs_port_log_XXXXXX");
    const int tmp = mkstemp(name);
    fflush(NULL);
    const int saved = dup(fd);
    dup2(tmp, fd);
    f();
    fflush(NULL);
    dup2(saved, fd);
    close(saved);
    const long n = (long)lseek(tmp, 0, SEEK_END);
    close(tmp);
    unlink(name);
    return n;
}
static void log_one(void) { port_log("log %d\n", 1); }
static void out_one(void) { port_out("out %d\n", 1); }
static void fatal_one(void) { port_fatal("fatal %d\n", 1); }

static long size_of(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return -1;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fclose(f);
    return n;
}

static void remove_log_dir(const char *dir);
static void put(const char *path, const char *text);

/* the older runs kept beside the log in `dir` (port_log_runs) */
static int run_count(const char *dir)
{
    char path[240], names[64][PORT_LOG_RUN_NAME];
    snprintf(path, sizeof path, "%s/spirited-drive.log", dir);
    return port_log_runs(path, names, 64);
}

/* the file of the run before this one: the newest of them; "" when there is none */
static char *latest_run(const char *dir, char *out, size_t cap)
{
    char path[240], names[64][PORT_LOG_RUN_NAME];
    snprintf(path, sizeof path, "%s/spirited-drive.log", dir);
    out[0] = '\0';
    if (port_log_runs(path, names, 64) > 0) snprintf(out, cap, "%s/%s", dir, names[0]);
    return out;
}

/* the bug-report file: every line goes into it, verbose or not; a new run keeps the last one beside it; it stops at its limit */
static void test_log_file(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_dir_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[200], old[260];
    snprintf(path, sizeof path, "%s/spirited-drive.log", dir);
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    CHECK_EQ_INT((int)written(log_one, 2), 0);   /* the console is as quiet as it was */
    port_log("log %d\n", 2);
    port_out("out %d\n", 3);
    port_fatal("fatal %d\n", 4);
    CHECK_EQ_INT((int)size_of(path), (int)strlen(FORMAT_LINE) + 6 + 6 + 6 + 8);   /* log_one's, then the three: all kept */
    CHECK_EQ_INT(run_count(dir), 0);
    CHECK_EQ_INT(port_log_open_file(path), 1);   /* the next run */
    CHECK_EQ_INT((int)size_of(latest_run(dir, old, sizeof old)), (int)strlen(FORMAT_LINE) + 26);   /* the last one kept, under its time */
    CHECK_EQ_INT((int)size_of(path), (int)strlen(FORMAT_LINE UNCLEAN_LINE));   /* its first line says it did not end cleanly (it was not closed) */
    for (long n = 0; n < PORT_LOG_FILE_MAX / 1000 + 50; n++)
        port_log("%0999d\n", 7);
    CHECK(size_of(path) < PORT_LOG_FILE_MAX + 2000);   /* the limit holds (at most a line over), with its own line */
    CHECK(size_of(path) >= PORT_LOG_FILE_MAX);
    port_log_close_file();
    port_log("after close\n");   /* no file: no crash */
    CHECK_EQ_INT(port_log_open_file("/no/such/dir/spirited-drive.log"), 0);   /* the game goes on without */
    remove_log_dir(dir);
}

/* the whole text of `path`, "" when it is not there */
static char *text_of(const char *path, char *buf, size_t cap)
{
    buf[0] = '\0';
    FILE *f = fopen(path, "rb");
    if (f == NULL) return buf;
    const size_t n = fread(buf, 1, cap - 1, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

static void numbered(const char *dir, int n, char *out, size_t cap)
{
    if (n == 0) snprintf(out, cap, "%s/spirited-drive.log", dir);
    else snprintf(out, cap, "%s/spirited-drive-unclean.log", dir);
}

/* the runs kept are the newest 49 (and the current one: 50 in all), each under its time; a start in the same second as the one before gets "-2", "-3"... and the oldest is the one dropped */
static void test_runs_by_count(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_runs_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], text[256], names[64][PORT_LOG_RUN_NAME];
    numbered(dir, 0, path, sizeof path);
    port_log_set_verbose(0);
    for (int run = 1; run <= 60; run++) {
        CHECK_EQ_INT(port_log_open_file(path), 1);
        port_log("run %d\n", run);
        port_log_exit();
    }
    CHECK(strstr(text_of(path, text, sizeof text), "run 60\n") != NULL);
    const int count = port_log_runs(path, names, 64);
    CHECK_EQ_INT(count, 49);
    for (int i = 0; i < count && i < 49; i++) {
        char file[300], want[16];
        snprintf(file, sizeof file, "%s/%s", dir, names[i]);
        snprintf(want, sizeof want, "run %d\n", 59 - i);   /* newest first: 59, 58 ... 11 */
        CHECK(strstr(text_of(file, text, sizeof text), want) != NULL);
        CHECK(strncmp(names[i], "spirited-drive-", 15) == 0 && strlen(names[i]) >= 4 + 15 + 15);   /* spirited-drive-YYYYMMDD-HHMMSS... */
    }
    remove_log_dir(dir);
}

/* a run is named by the time its own "started:" line says, not the time of the next start; and the oldest of many is the first to go when the size does not fit: 20 MB for the runs,
 * the unclean, second and command logs, and a run's whole room for the one that begins */
static void test_runs_by_time_and_size(void)
{
    char dir[] = "/tmp/tnfs_port_log_size_XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[260], text[256], names[64][PORT_LOG_RUN_NAME];
    numbered(dir, 0, path, sizeof path);
    port_log_set_verbose(0);
    put(path, FORMAT_LINE "started: 2026-12-03 07:14:22 (local time)\nthe run\nexit: clean\n");
    CHECK_EQ_INT(port_log_open_file(path), 1);   /* it moves aside under its own start */
    snprintf(other, sizeof other, "%s/spirited-drive-20261203-071422.log", dir);
    CHECK(strstr(text_of(other, text, sizeof text), "the run\n") != NULL);
    port_log_exit();
    port_log_close_file();
    /* runs of 6 MB (sparse): with the 4 MB room of the new run and the 2 MB of the unclean log, the newest two fit; the oldest do not */
    static const char *const times[] = { "20261104-000000", "20261105-000000", "20261106-000000", "20261107-000000" };
    for (int i = 0; i < 4; i++) {
        snprintf(other, sizeof other, "%s/spirited-drive-%s.log", dir, times[i]);
        FILE *f = fopen(other, "wb");
        CHECK(f != NULL);
        if (f != NULL) {
            fseek(f, 6 * 1024 * 1024 - 1, SEEK_SET);
            fputc('x', f);
            fclose(f);
        }
    }
    snprintf(other, sizeof other, "%s/spirited-drive-unclean.log", dir);
    FILE *u = fopen(other, "wb");   /* the unclean log counts in the 20 MB and is never dropped */
    CHECK(u != NULL);
    if (u != NULL) {
        fseek(u, 2 * 1024 * 1024 - 1, SEEK_SET);
        fputc('x', u);
        fclose(u);
    }
    CHECK_EQ_INT(port_log_open_file(path), 1);   /* this start moves the run before it aside too, and sweeps */
    port_log_exit();
    const int count = port_log_runs(path, names, 64);
    long total = 2 * 1024 * 1024 + 4 * 1024 * 1024;   /* the unclean, and the room of the new run */
    for (int i = 0; i < count; i++) {
        snprintf(other, sizeof other, "%s/%s", dir, names[i]);
        total += size_of(other);
    }
    CHECK(total <= 20 * 1024 * 1024);
    CHECK(count >= 2);
    snprintf(other, sizeof other, "%s/spirited-drive-20261104-000000.log", dir);
    CHECK_EQ_INT((int)size_of(other), -1);                                     /* the oldest went first */
    snprintf(other, sizeof other, "%s/spirited-drive-20261107-000000.log", dir);
    CHECK(size_of(other) > 0);                                                 /* the newest stayed */
    snprintf(other, sizeof other, "%s/spirited-drive-unclean.log", dir);
    CHECK(size_of(other) > 0);                                                 /* the unclean one stays */
    remove_log_dir(dir);
}

/* the marker: a run that says "exit: clean" ended; one that does not (a crash, a kill, a power cut) is said to have not, in the next run's first line, and its log is kept apart */
static void test_unclean_marker(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_unclean_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], one[220], unclean[220], text[512];
    numbered(dir, 0, path, sizeof path);
    numbered(dir, -1, unclean, sizeof unclean);
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);   /* the first run ever: nothing before it to be unclean */
    CHECK_EQ_INT((int)size_of(path), (int)strlen(FORMAT_LINE));
    port_log("run 1\n");
    port_log_exit();
    CHECK(strstr(text_of(path, text, sizeof text), "run 1\nexit: clean\n") != NULL);
    CHECK_EQ_INT(port_log_open_file(path), 1);   /* after a clean end: no marker */
    CHECK_EQ_INT((int)size_of(path), (int)strlen(FORMAT_LINE));
    CHECK_EQ_INT((int)size_of(unclean), -1);
    port_log("run 2\n");                        /* run 2 is never closed */
    CHECK_EQ_INT(port_log_open_file(path), 1);
    CHECK(strcmp(text_of(path, text, sizeof text), FORMAT_LINE UNCLEAN_LINE) == 0);
    CHECK(strstr(text_of(unclean, text, sizeof text), "run 2\n") != NULL);   /* its log is kept apart */
    CHECK(strstr(text_of(latest_run(dir, one, sizeof one), text, sizeof text), "run 2\n") != NULL);   /* and with the older runs */
    port_log("run 3\n");
    port_fatal("fatal\n");                       /* a fatal error ends the run on purpose: it says so, and that counts as an end */
    CHECK_EQ_INT(port_log_fatal_ends(), 1);
    port_log_fatal_went_on();                    /* one the game goes on after (a replay it cannot play) */
    CHECK_EQ_INT(port_log_fatal_ends(), 0);
    port_fatal("fatal\n");
    CHECK_EQ_INT(port_log_fatal_ends(), 1);
    port_log_exit();
    CHECK(strstr(text_of(path, text, sizeof text), "exit: after a fatal error\n") != NULL);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    CHECK_EQ_INT((int)size_of(path), (int)strlen(FORMAT_LINE));
    CHECK(strstr(text_of(unclean, text, sizeof text), "run 2\n") != NULL);   /* the unclean one stays until another comes */
    port_log("run 4\n");
    CHECK_EQ_INT(port_log_open_file(path), 1);   /* run 4 was not closed */
    CHECK(strstr(text_of(unclean, text, sizeof text), "run 4\n") != NULL);   /* the next unclean one replaced it */
    CHECK(strstr(text_of(unclean, text, sizeof text), "run 2\n") == NULL);
    remove_log_dir(dir);
}

/* the player's name is not in the file: the folder the log is in is written <user> and the home folder ~, in any line; the console and the watch see the line as it was; TNFS_LOG_RAW=1 keeps it */
static const char *console_dir;
static void console_line(void) { port_log("%s/mods\n", console_dir); }
static void test_hidden_folders(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_hide_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], line[400], text[1024];
    numbered(dir, 0, path, sizeof path);
    setenv("HOME", "/hm/pat", 1);
    setenv("USERPROFILE", "/up/pat", 1);
    unsetenv("TNFS_LOG_RAW");
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log("profile %s and %s\n", "/up/pat/a", "\\up\\pat\\b");
    port_log("platform: cannot read %s/mods/a.zip: gone\n", dir);
    port_log("mods: restored a from /hm/pat/Downloads/a.zip\n");
    port_log("an ordinary line %d\n", 7);
    port_log_watch("/hm/pat/Downloads");
    port_log("seen %s\n", "/hm/pat/Downloads/x");
    CHECK_EQ_INT(port_log_watch_hit(), 1);                      /* the watch reads the line as it was */
    port_log_exit();
    text_of(path, text, sizeof text);
    CHECK(strstr(text, "platform: cannot read <user>/mods/a.zip: gone\n") != NULL);
    CHECK(strstr(text, "mods: restored a from ~/Downloads/a.zip\n") != NULL);
    CHECK(strstr(text, "an ordinary line 7\n") != NULL);
    CHECK(strstr(text, "seen ~/Downloads/x\n") != NULL);
    CHECK(strstr(text, "profile ~/a and ~\\b\n") != NULL);
    CHECK(strstr(text, dir) == NULL && strstr(text, "/hm/pat") == NULL);
    /* the console keeps the whole path */
    CHECK_EQ_INT(port_log_open_file(path), 1);
    console_dir = dir;
    port_log_set_verbose(1);
    CHECK_EQ_INT((int)written(console_line, 2), (int)strlen(dir) + 6);
    port_log_set_verbose(0);
    text_of(path, text, sizeof text);
    CHECK(strstr(text, "<user>/mods\n") != NULL);              /* and the file the short one */
    setenv("TNFS_LOG_RAW", "1", 1);
    CHECK_EQ_INT(port_log_open_file(path), 1);                  /* raw: the folders stay */
    port_log("raw %s/mods/a.zip /hm/pat/x\n", dir);
    port_log_exit();
    text_of(path, text, sizeof text);
    CHECK(strstr(text, dir) != NULL && strstr(text, "/hm/pat/x") != NULL);
    unsetenv("TNFS_LOG_RAW");
    (void)line;
    remove_log_dir(dir);
}

/* a log that cannot be moved aside (another copy of the game, a scanner, has it): the new run follows it instead of truncating it, and it is not called unclean (a running game has no end yet).
 * Where it is held: on Windows the other copy's open file (a file open for writing cannot be moved there); elsewhere a folder that cannot be written to, which no move survives (a file in it
 * can still be opened; skipped as root, which ignores that) */
static void remove_log_dir(const char *dir);
static void put(const char *path, const char *text);
static void test_log_held(void)
{
#ifndef _WIN32
    if (geteuid() == 0) return;
#endif
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_held_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[260], text[512];
    numbered(dir, 0, path, sizeof path);
    FILE *last = fopen(path, "wb");   /* the other copy's log, with no end yet */
    CHECK(last != NULL);
    if (last != NULL) fputs("other run\n", last), fflush(last);
    snprintf(other, sizeof other, "%s/spirited-drive-20200101-000000.log", dir);
    put(other, "older\n");
#ifdef _WIN32
    FILE *holding = last;   /* still open while this run starts */
#else
    if (last != NULL) fclose(last);
    CHECK(chmod(dir, 0500) == 0);
#endif
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log("this run\n");
    port_log_exit();
#ifdef _WIN32
    if (holding != NULL) fclose(holding);
#else
    CHECK(chmod(dir, 0700) == 0);
#endif
    CHECK(strcmp(text_of(other, text, sizeof text), "older\n") == 0);   /* nothing is swept when the log cannot move */
    text_of(path, text, sizeof text);
    CHECK(strncmp(text, "other run\n", 10) == 0);                   /* what was there is still there */
    CHECK(strstr(text, "could not be moved aside") != NULL);        /* and the log says so */
    CHECK(strstr(text, "this run\nexit: clean\n") != NULL);          /* this run follows it */
    CHECK(strstr(text, "did not end cleanly") == NULL);              /* not called a crash */
    snprintf(other, sizeof other, "%s/spirited-drive-unclean.log", dir);
    CHECK_EQ_INT((int)size_of(other), -1);
    remove_log_dir(dir);
}

/* a log that stopped at the size limit still gets its end */
static void test_exit_after_limit(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_limit_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], text[8];
    numbered(dir, 0, path, sizeof path);
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    for (long n = 0; n < PORT_LOG_FILE_MAX / 1000 + 50; n++)
        port_log("%0999d\n", 7);
    port_log_exit();
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL);
    char tail[32] = "";
    fseek(f, -12, SEEK_END);
    CHECK(fread(tail, 1, 12, f) == 12);
    fclose(f);
    CHECK(strstr(tail, "exit: clean") != NULL);
    (void)text;
    unlink(path);
    rmdir(dir);
}

/* the details (port_log_detail): a line for a developer, not for the player or a bug report: in the file only with TNFS_VERBOSE, and on the console then too */
static void detail_one(void) { port_log_detail("detail %d\n", 1); }
static void test_detail(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_detail_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[200], old[210];
    snprintf(path, sizeof path, "%s/spirited-drive.log", dir);
    snprintf(old, sizeof old, "%s/spirited-drive-1.log", dir);
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    CHECK_EQ_INT((int)written(detail_one, 2), 0);   /* quiet on the console */
    CHECK_EQ_INT((int)size_of(path), (int)strlen(FORMAT_LINE));   /* and not in the file */
    port_log_set_verbose(1);
    CHECK(written(detail_one, 2) > 0);              /* verbose: on the console */
    CHECK_EQ_INT((int)size_of(path), (int)strlen(FORMAT_LINE) + 9);   /* and in the file */
    port_log_set_verbose(0);
    port_log_close_file();
    unlink(path);
    unlink(old);
    rmdir(dir);
}

/* every file a test can have left in its folder */
static void remove_log_dir(const char *dir)
{
    char path[600];
    port_log_close_file();
    DIR *const d = opendir(dir);   /* every file in it, the logs' own and the runs' */
    if (d != NULL) {
        for (const struct dirent *e = readdir(d); e != NULL; e = readdir(d)) {
            if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            unlink(path);
        }
        closedir(d);
    }
    rmdir(dir);
}

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(text, f), fclose(f);
}

/* the first run after an upgrade: the older version's logs (no format line, folders as they were; its second file, "spirited-drive.log.1", and its numbered runs) are not a crash's, and are
 * kept under their times with the folders hidden */
static void test_upgrade(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_upgrade_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[260], text[512], names[8][PORT_LOG_RUN_NAME];
    numbered(dir, 0, path, sizeof path);
    put(path, "old last: /hm/pat/Games/a\n");
    snprintf(other, sizeof other, "%s.1", path);
    put(other, "old before: /hm/pat/Games/b\n");
    snprintf(other, sizeof other, "%s/spirited-drive-3.log", dir);
    put(other, "old third: /hm/pat/Games/c\n");
    setenv("HOME", "/hm/pat", 1);
    unsetenv("TNFS_LOG_RAW");
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log_exit();
    CHECK(strcmp(text_of(path, text, sizeof text), FORMAT_LINE "exit: clean\n") == 0);   /* nothing said of a crash */
    snprintf(other, sizeof other, "%s.1", path);
    CHECK_EQ_INT((int)size_of(other), -1);                                               /* the older second file is gone */
    snprintf(other, sizeof other, "%s/spirited-drive-3.log", dir);
    CHECK_EQ_INT((int)size_of(other), -1);                                               /* and so is the numbered one: all three are under a time */
    numbered(dir, -1, other, sizeof other);
    CHECK_EQ_INT((int)size_of(other), -1);
    const int count = port_log_runs(path, names, 8);
    CHECK_EQ_INT(count, 3);
    int found = 0;
    for (int i = 0; i < count; i++) {
        snprintf(other, sizeof other, "%s/%s", dir, names[i]);
        text_of(other, text, sizeof text);
        found += strcmp(text, "old last: ~/Games/a\n") == 0 || strcmp(text, "old before: ~/Games/b\n") == 0 || strcmp(text, "old third: ~/Games/c\n") == 0;
    }
    CHECK_EQ_INT(found, 3);
    remove_log_dir(dir);
}

#include "port_log_runs.h"

int main(void)
{
    test_sweep_boundaries();
    test_sweep_leaves_the_rest();
    test_old_log_stays_when_it_cannot_move();
    test_logs_folder_unusable();
    test_logs_folder();
    test_logs_folder_named();
    test_detail();
    test_runs_by_count();
    test_runs_by_time_and_size();
    test_unclean_marker();
    test_exit_after_limit();
    test_log_held();
    test_hidden_folders();
    test_upgrade();
    test_second_copy();
    test_move_retry();
    test_same_second();
    test_command_run();
    test_line_after_exit();
    test_watch();
    test_marks();
    unsetenv("TNFS_VERBOSE");
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_verbose(), 0);
    CHECK_EQ_INT((int)written(log_one, 2), 0);   /* quiet */
    CHECK_EQ_INT((int)written(out_one, 1), 0);
    CHECK(written(fatal_one, 2) > 0);            /* but a fatal error is said */
    port_log_set_verbose(1);
    CHECK_EQ_INT(port_log_verbose(), 1);
    CHECK_EQ_INT((int)written(log_one, 2), 6);
    CHECK_EQ_INT((int)written(out_one, 1), 6);
    CHECK_EQ_INT((int)written(fatal_one, 2), 8);
    test_log_file();
    return TEST_REPORT();
}
