/* port: see port_log.h. */
#include "game/sys/port_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/sys/game_name.h"
#include "game/sys/log_path.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#ifndef __EMSCRIPTEN__
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#endif
#endif

static int verbose = -1;   /* -1: not read yet */
static FILE *file;
static long file_bytes;

enum { RUNS_KEPT = 5, COPY_CHUNK = 16384 };   /* this run and the four before it */
#define FORMAT_LINE "log: format 2\n"          /* every log opens with it: one without it is an older version's, with the folders as they were */
static int fatal_said;                        /* port_fatal ran in this run: its end is on purpose */
static int fatal_went_on;                     /* and the game went on after the last one */
static int hook_set;                          /* the atexit hook is set (once) */
static int command_run;                       /* port_log_set_command_run */
/* the folders the file does not name: the player's (where the log is), then the home folder and the profile's where they differ (Windows: HOME and USERPROFILE), the longer first; empty: none */
static char hide_user[1100], hide_home[1100], hide_profile[1100];
static char log_file_path[1300];   /* where port_log_open_in opened the log */
static char player_folder[1100];   /* the player's folder when the log is in its "logs" subfolder (port_log_open_in): what the file does not name; empty: the log's own folder */

/* "x.log" with a tag is "x-tag.log"; a name without ".log" gets ".tag" */
static void tagged(const char *path, const char *tag, char *out, size_t cap)
{
    const size_t len = strlen(path);
    if (len > 4 && strcmp(path + len - 4, ".log") == 0) snprintf(out, cap, "%.*s-%s.log", (int)(len - 4), path, tag);
    else snprintf(out, cap, "%s.%s", path, tag);
}

/* the file of the run `n` back (0 is `path` itself) */
static void numbered(const char *path, int n, char *out, size_t cap)
{
    char tag[16];
    snprintf(tag, sizeof tag, "%d", n);
    if (n == 0) snprintf(out, cap, "%s", path);
    else tagged(path, tag, out, cap);
}

static int there(const char *path)
{
#ifdef _WIN32
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
#else
    return access(path, F_OK) == 0;
#endif
}

/* 1 when the log at `path` has a line "exit: ..." (its last 4 KB are looked at: it is the last thing a run writes). `older` is set when it holds something but does not open with FORMAT_LINE */
static int log_has_end(const char *path, int *exists, int *older)
{
    FILE *f = fopen(path, "rb");
    *exists = f != NULL;
    *older = 0;
    if (f == NULL) return 0;
    char tail[4096 + 1];
    const size_t head = fread(tail, 1, strlen(FORMAT_LINE), f);
    *older = head != 0 && (head != strlen(FORMAT_LINE) || memcmp(tail, FORMAT_LINE, head) != 0);
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, size > 4096 ? size - 4096 : 0, SEEK_SET);
    const size_t n = fread(tail, 1, 4096, f);
    fclose(f);
    tail[n] = '\0';
    for (const char *line = tail; line != NULL; line = strchr(line, '\n'), line = line != NULL ? line + 1 : NULL)
        if (strncmp(line, "exit: ", 6) == 0) return 1;
    return 0;
}

static void copy_file(const char *from, const char *to)
{
    FILE *in = fopen(from, "rb");
    if (in == NULL) return;
    FILE *out = fopen(to, "wb");
    if (out != NULL) {
        char chunk[COPY_CHUNK];
        size_t n;
        while ((n = fread(chunk, 1, sizeof chunk, in)) > 0 && fwrite(chunk, 1, n, out) == n) {}
        fclose(out);
    }
    fclose(in);
}

static const char *base_name(const char *path)
{
    const char *slash = strrchr(path, '/'), *back = strrchr(path, '\\');
    if (back != NULL && (slash == NULL || back > slash)) slash = back;
    return slash != NULL ? slash + 1 : path;
}

/* `text` as the file gets it, the folders in it written <user> and ~ (log_path.h); the caller frees it. NULL: no memory */
static char *hidden_text(const char *text)
{
    const size_t cap = strlen(text) * 6 + 1;   /* a name of one character can become "<user>": six times the room */
    char *first = malloc(cap), *both = malloc(cap);
    if (first != NULL && both != NULL) {
        log_text_for_report(text, hide_home, hide_user, first, cap);
        log_text_for_report(first, hide_profile, NULL, both, cap);
    } else {
        free(both);
        both = NULL;
    }
    free(first);
    return both;
}

static int hiding(void) { return hide_user[0] != '\0' || hide_home[0] != '\0' || hide_profile[0] != '\0'; }

/* an older version's log, rewritten with the folders hidden; one that cannot be is removed (it names the player) */
static void hide_in_file(const char *path)
{
    if (!hiding()) return;
    FILE *f = fopen(path, "rb");
    if (f == NULL) return;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *text = size >= 0 && size <= 2 * PORT_LOG_FILE_MAX ? malloc((size_t)size + 1) : NULL;
    const size_t n = text != NULL ? fread(text, 1, (size_t)size, f) : 0;
    fclose(f);
    if (text != NULL) text[n] = '\0';
    char *shown = text != NULL ? hidden_text(text) : NULL;
    FILE *out = shown != NULL ? fopen(path, "wb") : NULL;
    if (out != NULL) {
        fputs(shown, out);
        fclose(out);
    } else {
        remove(path);
    }
    free(shown);
    free(text);
}

/* On Windows MoveFileEx with MOVEFILE_REPLACE_EXISTING (the C library's rename does not replace); refused when another program has either file open for an instant (a scanner: Defender) */
typedef struct { const char *from, *to; } Move;

static LogMove try_move(void *ctx)
{
    const Move *const move = ctx;
#ifdef _WIN32
    if (MoveFileExA(move->from, move->to, MOVEFILE_REPLACE_EXISTING)) return LOG_MOVE_DONE;
    const DWORD why = GetLastError();
    return why == ERROR_SHARING_VIOLATION || why == ERROR_ACCESS_DENIED || why == ERROR_LOCK_VIOLATION ? LOG_MOVE_REFUSED : LOG_MOVE_HOPELESS;
#else
    return rename(move->from, move->to) == 0 ? LOG_MOVE_DONE : LOG_MOVE_HOPELESS;
#endif
}

static void pause_move(void *ctx)
{
    (void)ctx;
#ifdef _WIN32
    Sleep(2);
#endif
}

int log_move_retry(LogMove (*attempt)(void *), void (*pause)(void *), void *ctx, int tries)
{
    for (int i = 0; i < tries; i++) {
        const LogMove how = attempt(ctx);
        if (how == LOG_MOVE_DONE) return 1;
        if (how == LOG_MOVE_HOPELESS) return 0;
        if (i + 1 < tries) pause(ctx);
    }
    return 0;
}

/* `from` moved to `to`, which is replaced, tried for up to half a second when refused. 1 when it moved. */
static int move_over(const char *from, const char *to)
{
    Move move = { from, to };
    return log_move_retry(try_move, pause_move, &move, 250);
}

/* the second file the older version kept (`path`.1), hidden and put with the older runs */
static void retire_old_second(const char *path)
{
    char second[1100], one[1100], two[1100];
    snprintf(second, sizeof second, "%s.1", path);
    numbered(path, 1, one, sizeof one);
    if (strcmp(second, one) == 0 || !there(second)) return;   /* a name without ".log": ".1" is this version's own */
    numbered(path, 2, two, sizeof two);
    hide_in_file(second);
    if (there(two) || !move_over(second, two)) remove(second);
}

enum { ROTATED, ROTATED_UNCLEAN, HELD };   /* what became of the run that was `path`: moved aside (it ended or did not), or could not be moved */

/* the runs move up one place (the oldest goes). The current log moves out of the way first: when it cannot (a scanner, a viewer has it) nothing else is touched; and a run that cannot
 * move up stops the rest, so none is written over. HELD then: the new run follows the last one */
static int shift_runs(const char *path, const char *moving)
{
    char from[1100], to[1100];
    if (!move_over(path, moving)) return HELD;
    numbered(path, RUNS_KEPT - 1, to, sizeof to);
    remove(to);
    for (int n = RUNS_KEPT - 2; n >= 1; n--) {
        numbered(path, n, from, sizeof from);
        numbered(path, n + 1, to, sizeof to);
        if (there(from) && !move_over(from, to)) break;
    }
    numbered(path, 1, to, sizeof to);
    if (!there(to) && move_over(moving, to)) return ROTATED;
    move_over(moving, path);
    return HELD;
}

static int rotate(const char *path)
{
    int exists, older;
    const int ended = log_has_end(path, &exists, &older);
    if (!exists) {
        retire_old_second(path);
        return ROTATED;
    }
    char moving[1100], one[1100], kept[1100];
    snprintf(moving, sizeof moving, "%s.moving", path);
    if (shift_runs(path, moving) == HELD) return HELD;
    numbered(path, 1, one, sizeof one);
    if (older) hide_in_file(one);   /* an older version's: it wrote no end, so nothing can be said of one */
    retire_old_second(path);
    if (older || ended) return ROTATED;
    tagged(path, "unclean", kept, sizeof kept);
    remove(kept);
    copy_file(one, kept);   /* the log of the run that did not end stays beyond the five */
    return ROTATED_UNCLEAN;
}

/* One game at a time owns the runs: a lock held while its log is open, which the system drops with the process however it ends. 0 when another has it */
#ifdef _WIN32
static HANDLE lock = INVALID_HANDLE_VALUE;
#else
static int lock = -1;
#endif

static int take_lock(const char *path)
{
    char name[1100];
    snprintf(name, sizeof name, "%s.lock", path);
#ifdef _WIN32
    lock = CreateFileA(name, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);   /* shared with nobody */
    return lock != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION;
#elif !defined(__EMSCRIPTEN__)
    lock = open(name, O_RDWR | O_CREAT | O_CLOEXEC, 0600);   /* a program the game starts does not carry the lock on */
    if (lock < 0) return 1;                                  /* cannot tell: as the only one */
    if (flock(lock, LOCK_EX | LOCK_NB) == 0 || errno != EWOULDBLOCK) return 1;
    close(lock);
    lock = -1;
    return 0;
#else
    return 1;
#endif
}

static void drop_lock(void)
{
#ifdef _WIN32
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    lock = INVALID_HANDLE_VALUE;
#elif !defined(__EMSCRIPTEN__)
    if (lock >= 0) close(lock);
    lock = -1;
#endif
}

/* the player's name is not in the file: the folder the log is in and the home folder are written "<user>" and "~" (log_path.h). TNFS_LOG_RAW=1 keeps them (the tests' logs name their own
 * folders); the console is as it was */
static void set_hidden_folders(const char *path)
{
    hide_user[0] = hide_home[0] = hide_profile[0] = '\0';
    const char *const raw = getenv("TNFS_LOG_RAW");
    if (raw != NULL && raw[0] != '\0' && !(raw[0] == '0' && raw[1] == '\0')) return;
    const char *home = getenv("HOME"), *profile = getenv("USERPROFILE");
    if (home == NULL) home = "";
    if (profile == NULL || strcmp(profile, home) == 0) profile = "";
    const int swap = strlen(profile) > strlen(home);   /* the longer first: one may be inside the other */
    snprintf(hide_home, sizeof hide_home, "%s", swap ? profile : home);
    snprintf(hide_profile, sizeof hide_profile, "%s", swap ? home : profile);
    if (player_folder[0] != '\0') {
        snprintf(hide_user, sizeof hide_user, "%s", player_folder);
    } else {
        const char *slash = strrchr(path, '/'), *back = strrchr(path, '\\');
        if (back != NULL && (slash == NULL || back > slash)) slash = back;
        if (slash == NULL || slash == path) return;
        snprintf(hide_user, sizeof hide_user, "%.*s", (int)(slash - path), path);
    }
    if (strpbrk(hide_user, "/\\") == NULL) hide_user[0] = '\0';   /* "." and the like (--user .): not a name to look for in every line */
}

void port_log_set_command_run(int on) { command_run = on != 0; }

static int open_at(const char *path)
{
    port_log_close_file();
    if (path == NULL || path[0] == '\0') return 0;
    set_hidden_folders(path);
    char own[1100];   /* a run with no window, or a second copy of the game: a file of its own, the runs stay as they are */
    const char *opened = path;
    int rotated = ROTATED;
    if (command_run) {
        tagged(path, "command", own, sizeof own);
        opened = own;
    } else if (!take_lock(path)) {
        tagged(path, "second", own, sizeof own);
        opened = own;
    } else {
        rotated = rotate(path);
    }
    file = fopen(opened, rotated == HELD ? "ab" : "wb");   /* binary: the same bytes, and the limit counts the same, on every system */
    if (file == NULL) {
        drop_lock();
        return 0;
    }
    setvbuf(file, NULL, _IOLBF, 0);   /* a crash keeps what was said */
    fseek(file, 0, SEEK_END);
    file_bytes = ftell(file);
    if (file_bytes <= 0) file_bytes = fputs(FORMAT_LINE, file) >= 0 ? (long)strlen(FORMAT_LINE) : 0;
    fflush(file);
    fatal_said = 0;
    if (!hook_set) hook_set = atexit(port_log_exit) == 0;
    if (rotated == HELD) port_log("log: the last run's log could not be moved aside (it is open elsewhere?): this run follows it\n");
    if (rotated == ROTATED_UNCLEAN) {
        char kept[1100];
        tagged(path, "unclean", kept, sizeof kept);
        port_log("previous run: did not end cleanly (kept as %s)\n", base_name(kept));
    }
    return 1;
}

int port_log_open_file(const char *path)
{
    player_folder[0] = '\0';
    return open_at(path);
}

/* the logs an older version left beside the player's files, and the names they had (this version's own, the numbered runs, the unclean, second and command logs) */
static const char *const OLD_PLACE[] = { GAME_LOG_FILE, "spirited-drive-1.log", "spirited-drive-2.log", "spirited-drive-3.log", "spirited-drive-4.log", "spirited-drive-unclean.log",
                                         "spirited-drive-second.log", "spirited-drive-command.log", "spirited-drive.log.1" };

/* each of them moved into `logs`, once: with the same name, and never over a file that is there already; one that cannot be moved (open elsewhere) stays and the start goes on */
static void move_old_logs(const char *player, const char *logs)
{
    for (size_t i = 0; i < sizeof OLD_PLACE / sizeof OLD_PLACE[0]; i++) {
        char from[1300], to[1300];
        snprintf(from, sizeof from, "%s/%s", player, OLD_PLACE[i]);
        snprintf(to, sizeof to, "%s/%s", logs, OLD_PLACE[i]);
        if (there(from) && !there(to)) (void)move_over(from, to);
    }
}

int port_log_open_in(const char *player_dir)
{
    if (player_dir == NULL || player_dir[0] == '\0') return 0;
    char player[1100], logs[1200], path[1300];
    snprintf(player, sizeof player, "%s", player_dir);
    size_t n = strlen(player);
    while (n > 1 && (player[n - 1] == '/' || player[n - 1] == '\\')) player[--n] = '\0';
    snprintf(logs, sizeof logs, "%s/logs", player);
#ifdef _WIN32
    (void)_mkdir(logs);
#else
    (void)mkdir(logs, 0700);
#endif
    snprintf(player_folder, sizeof player_folder, "%s", player);
    /* the folder cannot be made (a file of that name, no room, no right) or the log cannot be opened in it: the run keeps its log, beside the player's files as it was before, and says why */
    const char *why = NULL;
    if (!there(logs)) {
        why = "the logs folder could not be made";
    } else {
        move_old_logs(player, logs);
        snprintf(path, sizeof path, "%s/%s", logs, GAME_LOG_FILE);
        snprintf(log_file_path, sizeof log_file_path, "%s", path);
        if (open_at(path)) return 1;
        why = "the log could not be opened in the logs folder";
    }
    snprintf(path, sizeof path, "%s/%s", player, GAME_LOG_FILE);
    snprintf(log_file_path, sizeof log_file_path, "%s", path);
    if (!open_at(path)) return 0;
    port_log("log: %s: this run's log is beside the player's files\n", why);
    return 1;
}

const char *port_log_file_path(void) { return log_file_path; }

void port_log_close_file(void)
{
    if (file != NULL) fclose(file);
    file = NULL;
    drop_lock();
}

/* the file stays open (the system closes it): a thread may still be saying something (the update check's) */
void port_log_exit(void)
{
    if (file == NULL) return;
    fputs(fatal_said ? "exit: after a fatal error\n" : "exit: clean\n", file);   /* past the size limit too: it is how the next run knows this one ended */
    fflush(file);
}

static char watch_text[64];
static int watch_found;

void port_log_watch(const char *text)
{
    snprintf(watch_text, sizeof watch_text, "%s", text != NULL ? text : "");
    watch_found = 0;
}

int port_log_watch_hit(void) { return watch_found; }

static void scan(const char *format, va_list args)
{
    char line[512];
    if (watch_text[0] == '\0' || watch_found) return;
    vsnprintf(line, sizeof line, format, args);
    if (strstr(line, watch_text) != NULL) watch_found = 1;
}

static void to_file(const char *format, va_list args)
{
    va_list again;
    va_copy(again, args);
    scan(format, again);
    va_end(again);
    if (file == NULL) return;
    if (file_bytes >= PORT_LOG_FILE_MAX) return;
    int n;
    if (!hiding()) {
        n = vfprintf(file, format, args);
    } else {
        va_list size_args;
        va_copy(size_args, args);
        const int need = vsnprintf(NULL, 0, format, size_args);
        va_end(size_args);
        char *line = need >= 0 ? malloc((size_t)need + 1) : NULL;
        if (line != NULL) vsnprintf(line, (size_t)need + 1, format, args);
        char *shown = line != NULL ? hidden_text(line) : NULL;
        n = shown != NULL && fputs(shown, file) >= 0 ? (int)strlen(shown) : 0;
        free(shown);
        free(line);
    }
    if (n > 0) file_bytes += n;
    if (file_bytes >= PORT_LOG_FILE_MAX) fputs("log: stopped at the size limit\n", file);
    fflush(file);   /* Windows' C library does not line-buffer: a crash would keep nothing */
}

int port_log_verbose(void)
{
    if (verbose < 0) {
        const char *const v = getenv("TNFS_VERBOSE");
        verbose = v != NULL && v[0] != '\0' && !(v[0] == '0' && v[1] == '\0');
    }
    return verbose;
}

void port_log_set_verbose(int on) { verbose = on != 0; }

void port_log(const char *format, ...)
{
    va_list args, copy;
    va_start(args, format);
    va_copy(copy, args);
    to_file(format, copy);
    va_end(copy);
    if (port_log_verbose()) vfprintf(stderr, format, args);
    va_end(args);
}

void port_log_detail(const char *format, ...)
{
    if (!port_log_verbose()) return;
    va_list args, copy;
    va_start(args, format);
    va_copy(copy, args);
    to_file(format, copy);
    va_end(copy);
    vfprintf(stderr, format, args);
    va_end(args);
}

void port_out(const char *format, ...)
{
    va_list args, copy;
    va_start(args, format);
    va_copy(copy, args);
    to_file(format, copy);
    va_end(copy);
    if (port_log_verbose()) vprintf(format, args);
    va_end(args);
}

int port_log_fatal_said(void) { return fatal_said; }
void port_log_fatal_went_on(void) { fatal_went_on = 1; }
int port_log_fatal_ends(void) { return fatal_said && !fatal_went_on; }

void port_fatal(const char *format, ...)
{
    fatal_said = 1;
    fatal_went_on = 0;
    va_list args, copy;
    va_start(args, format);
    va_copy(copy, args);
    to_file(format, copy);
    va_end(copy);
    vfprintf(stderr, format, args);
    va_end(args);
}
