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

/* the bug-report file: every line goes into it, verbose or not; a new run keeps the last one beside it; it stops at its limit */
static void test_log_file(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_dir_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[200], old[210];
    snprintf(path, sizeof path, "%s/spirited-drive.log", dir);
    snprintf(old, sizeof old, "%s/spirited-drive-1.log", dir);
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    CHECK_EQ_INT((int)written(log_one, 2), 0);   /* the console is as quiet as it was */
    port_log("log %d\n", 2);
    port_out("out %d\n", 3);
    port_fatal("fatal %d\n", 4);
    CHECK_EQ_INT((int)size_of(path), (int)strlen(FORMAT_LINE) + 6 + 6 + 6 + 8);   /* log_one's, then the three: all kept */
    CHECK_EQ_INT((int)size_of(old), -1);
    CHECK_EQ_INT(port_log_open_file(path), 1);   /* the next run */
    CHECK_EQ_INT((int)size_of(old), (int)strlen(FORMAT_LINE) + 26);   /* the last one kept */
    CHECK_EQ_INT((int)size_of(path), (int)strlen(FORMAT_LINE UNCLEAN_LINE));   /* its first line says it did not end cleanly (it was not closed) */
    for (long n = 0; n < PORT_LOG_FILE_MAX / 1000 + 50; n++)
        port_log("%0999d\n", 7);
    CHECK(size_of(path) < PORT_LOG_FILE_MAX + 2000);   /* the limit holds (at most a line over), with its own line */
    CHECK(size_of(path) >= PORT_LOG_FILE_MAX);
    port_log_close_file();
    port_log("after close\n");   /* no file: no crash */
    CHECK_EQ_INT(port_log_open_file("/no/such/dir/spirited-drive.log"), 0);   /* the game goes on without */
    unlink(path);
    unlink(old);
    rmdir(dir);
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
    else if (n > 0) snprintf(out, cap, "%s/spirited-drive-%d.log", dir, n);
    else snprintf(out, cap, "%s/spirited-drive-unclean.log", dir);
}

/* five runs are kept: this one and the four before it, in files a bug report can attach (.log); a sixth run drops the oldest */
static void test_five_runs(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_five_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[220], text[256];
    numbered(dir, 0, path, sizeof path);
    port_log_set_verbose(0);
    for (int run = 1; run <= 6; run++) {
        CHECK_EQ_INT(port_log_open_file(path), 1);
        port_log("run %d\n", run);
        port_log_exit();
    }
    CHECK(strstr(text_of(path, text, sizeof text), "run 6\n") != NULL);
    for (int n = 1; n <= 4; n++) {
        numbered(dir, n, other, sizeof other);
        char want[16];
        snprintf(want, sizeof want, "run %d\n", 6 - n);
        CHECK(strstr(text_of(other, text, sizeof text), want) != NULL);
    }
    snprintf(other, sizeof other, "%s/spirited-drive-5.log", dir);
    CHECK_EQ_INT((int)size_of(other), -1);   /* only five: the first run is gone */
    for (int n = -1; n <= 5; n++) {
        numbered(dir, n, other, sizeof other);
        unlink(other);
    }
    rmdir(dir);
}

/* the marker: a run that says "exit: clean" ended; one that does not (a crash, a kill, a power cut) is said to have not, in the next run's first line, and its log is kept apart */
static void test_unclean_marker(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_unclean_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], one[220], unclean[220], text[512];
    numbered(dir, 0, path, sizeof path);
    numbered(dir, 1, one, sizeof one);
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
    CHECK(strstr(text_of(one, text, sizeof text), "run 2\n") != NULL);       /* and in its place in the five */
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
    for (int n = -1; n <= 4; n++) {
        numbered(dir, n, one, sizeof one);
        unlink(one);
    }
    rmdir(dir);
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
    for (int n = -1; n <= 4; n++) {
        numbered(dir, n, line, sizeof line);
        unlink(line);
    }
    rmdir(dir);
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
    numbered(dir, 1, other, sizeof other);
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
    CHECK(strcmp(text_of(other, text, sizeof text), "older\n") == 0);   /* nothing is shifted when the log cannot move */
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
    static const char *const names[] = {"spirited-drive.log", "spirited-drive-1.log", "spirited-drive-2.log", "spirited-drive-3.log", "spirited-drive-4.log",
                                        "spirited-drive-unclean.log", "spirited-drive.log.1", "spirited-drive.log.lock",
                                        "spirited-drive-second.log", "spirited-drive-command.log", "spirited-drive.log.moving"};
    char path[260];
    port_log_close_file();
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        unlink(path);
    }
    rmdir(dir);
}

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs(text, f), fclose(f);
}

/* the first run after an upgrade: the older version's two logs (no format line, folders as they were) are not a crash's, and are kept with the folders hidden */
static void test_upgrade(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_upgrade_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], other[260], text[512];
    numbered(dir, 0, path, sizeof path);
    put(path, "old last: /hm/pat/Games/a\n");
    snprintf(other, sizeof other, "%s.1", path);
    put(other, "old before: /hm/pat/Games/b\n");
    setenv("HOME", "/hm/pat", 1);
    unsetenv("TNFS_LOG_RAW");
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log_exit();
    CHECK(strcmp(text_of(path, text, sizeof text), FORMAT_LINE "exit: clean\n") == 0);   /* nothing said of a crash */
    CHECK_EQ_INT((int)size_of(other), -1);                                               /* the older second file is gone */
    numbered(dir, -1, other, sizeof other);
    CHECK_EQ_INT((int)size_of(other), -1);
    numbered(dir, 1, other, sizeof other);
    CHECK(strcmp(text_of(other, text, sizeof text), "old last: ~/Games/a\n") == 0);
    numbered(dir, 2, other, sizeof other);
    CHECK(strcmp(text_of(other, text, sizeof text), "old before: ~/Games/b\n") == 0);
    remove_log_dir(dir);
}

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
    numbered(dir, 1, other, sizeof other);
    CHECK_EQ_INT((int)size_of(other), -1);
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

/* an older run that cannot move up is not written over by the one after it */
static void test_shift_blocked(void)
{
    char dir[256]; test_tmp_template(dir, sizeof dir, "tnfs_port_log_blocked_XXXXXX");
    CHECK(mkdtemp(dir) != NULL);
    char path[220], one[220], other[260], text[512];
    numbered(dir, 0, path, sizeof path);
    numbered(dir, 1, one, sizeof one);
    put(path, FORMAT_LINE "last\nexit: clean\n");
    put(one, "older\n");
    for (int n = 2; n <= 4; n++) {   /* folders with something in them: nothing replaces them */
        numbered(dir, n, other, sizeof other);
        CHECK(make_dir(other) == 0);
        strcat(other, "/x");
        put(other, "x");
    }
    port_log_set_verbose(0);
    CHECK_EQ_INT(port_log_open_file(path), 1);
    port_log_exit();
    CHECK(strcmp(text_of(one, text, sizeof text), "older\n") == 0);
    CHECK(strstr(text_of(path, text, sizeof text), "last\nexit: clean\n") != NULL);   /* this run follows the last one */
    for (int n = 2; n <= 4; n++) {
        numbered(dir, n, other, sizeof other);
        strcat(other, "/x");
        unlink(other);
        numbered(dir, n, other, sizeof other);
        rmdir(other);
    }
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
    numbered(dir, 1, other, sizeof other);
    CHECK_EQ_INT((int)size_of(other), -1);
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
    char dir[] = "/tmp/tnfs_port_log_logs_XXXXXX";
    CHECK(mkdtemp(dir) != NULL);
    char logs[240], cur[260], one[260], unclean[260], old_cur[260], old_one[260], old_unclean[260], old_second[260], moved_second[260], text[1024];
    snprintf(logs, sizeof logs, "%s/logs", dir);
    snprintf(cur, sizeof cur, "%s/spirited-drive.log", logs);
    snprintf(one, sizeof one, "%s/spirited-drive-1.log", logs);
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
    port_log("under %s/mods\n", dir);
    port_log_exit();
    CHECK(exists(cur));                                          /* this run's log is in logs/ */
    CHECK(!exists(old_cur) && !exists(old_one) && !exists(old_unclean) && !exists(old_second));   /* nothing is left beside the player's files */
    CHECK(strstr(text_of(unclean, text, sizeof text), "a crash") != NULL);   /* the names are kept */
    CHECK(strstr(text_of(moved_second, text, sizeof text), "a second copy") != NULL);
    CHECK(strstr(text_of(one, text, sizeof text), "last run") != NULL);      /* the last run of the old place is the run before this one */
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
    for (int n = 1; n <= 4; n++) {
        snprintf(text, sizeof text, "%s/spirited-drive-%d.log", logs, n);
        unlink(text);
    }
    unlink(cur), unlink(unclean), unlink(moved_second);
    snprintf(text, sizeof text, "%s/spirited-drive.log.lock", logs);
    unlink(text);
    rmdir(logs);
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

int main(void)
{
    test_logs_folder_unusable();
    test_logs_folder();
    test_detail();
    test_five_runs();
    test_unclean_marker();
    test_exit_after_limit();
    test_log_held();
    test_hidden_folders();
    test_upgrade();
    test_second_copy();
    test_move_retry();
    test_shift_blocked();
    test_command_run();
    test_line_after_exit();
    test_watch();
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
