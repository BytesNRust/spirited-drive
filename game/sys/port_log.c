/* port: see port_log.h. */
#include "game/sys/port_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "game/sys/game_name.h"
#include "game/sys/log_path.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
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

enum { COPY_CHUNK = 16384 };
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

/* An older run is kept under the time its log says it started ("started: 2026-12-03 07:14:22 (local time)", the line the game writes second), or else the time it was last written:
 * spirited-drive-20261203-071422.log. Two in the same second get "-2", "-3"... A name sorts by its time and then its number. */
enum { RUNS_MAX = 50, LOGS_MAX_BYTES = 20 * 1024 * 1024, RUN_NAME = 120, STAMP_SIZE = 16, RUNS_SCAN_MAX = 2000 };

typedef struct {
    char name[RUN_NAME];   /* the file's name, in its folder */
    char stamp[STAMP_SIZE]; /* "YYYYMMDD-HHMMSS"; empty for a numbered run of an older version (spirited-drive-1.log) */
    int n;                 /* 1, or the number after the stamp */
    long size;
} Run;

static void dir_of(const char *path, char *out, size_t cap)
{
    const char *slash = strrchr(path, '/'), *back = strrchr(path, '\\');
    if (back != NULL && (slash == NULL || back > slash)) slash = back;
    if (slash == NULL) snprintf(out, cap, ".");
    else if (slash == path) snprintf(out, cap, "%.1s", path);
    else snprintf(out, cap, "%.*s", (int)(slash - path), path);
}

/* "spirited-drive" of ".../spirited-drive.log" */
static void stem_of(const char *path, char *out, size_t cap)
{
    const char *const base = base_name(path);
    size_t len = strlen(base);
    if (len > 4 && strcmp(base + len - 4, ".log") == 0) len -= 4;
    snprintf(out, cap, "%.*s", (int)len, base);
}

static int digits(const char *text, size_t count)
{
    for (size_t i = 0; i < count; i++)
        if (text[i] < '0' || text[i] > '9') return 0;
    return 1;
}

/* `name` as an older run of the stem: <stem>-YYYYMMDD-HHMMSS[-N].log, or <stem>-N.log (an older version's). 0 when it is none */
static int parse_run(const char *stem, const char *name, Run *run)
{
    const size_t stem_len = strlen(stem), len = strlen(name);
    if (len <= stem_len + 5 || strncmp(name, stem, stem_len) != 0 || name[stem_len] != '-' || strcmp(name + len - 4, ".log") != 0 || len >= RUN_NAME) return 0;
    const char *rest = name + stem_len + 1;
    const size_t rest_len = len - stem_len - 1 - 4;
    run->stamp[0] = '\0';
    run->n = 1;
    if (rest_len >= 1 && rest_len <= 3 && digits(rest, rest_len)) return snprintf(run->name, sizeof run->name, "%s", name), 1;   /* spirited-drive-1.log */
    if (rest_len < 15 || !digits(rest, 8) || rest[8] != '-' || !digits(rest + 9, 6)) return 0;
    memcpy(run->stamp, rest, 15);
    run->stamp[15] = '\0';
    if (rest_len > 15) {
        if (rest[15] != '-' || rest_len < 17 || rest_len > 19 || !digits(rest + 16, rest_len - 16)) return 0;
        run->n = atoi(rest + 16);
    }
    snprintf(run->name, sizeof run->name, "%s", name);
    return 1;
}

static long size_at(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? (long)st.st_size : 0;
}

/* 1 when `path` is a regular file itself: not a folder, and not a link (whose target a run's name must not reach) */
static int regular_file(const char *path)
{
    struct stat st;
#ifdef _WIN32
    return stat(path, &st) == 0 && (st.st_mode & _S_IFMT) == _S_IFREG;
#else
    return lstat(path, &st) == 0 && S_ISREG(st.st_mode);
#endif
}

/* the older runs of the stem in `dir` (not sorted); `max` at most */
static int scan_runs(const char *dir, const char *stem, Run *runs, int max)
{
    int count = 0;
    char path[1300];
#ifdef _WIN32
    WIN32_FIND_DATAA found;
    snprintf(path, sizeof path, "%s\\*.log", dir);
    HANDLE const h = FindFirstFileA(path, &found);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (count < max && parse_run(stem, found.cFileName, &runs[count])) {
            snprintf(path, sizeof path, "%s/%s", dir, found.cFileName);
            if (!regular_file(path)) continue;
            runs[count].size = size_at(path);
            count++;
        }
    } while (FindNextFileA(h, &found));
    FindClose(h);
#else
    DIR *const d = opendir(dir);
    if (d == NULL) return 0;
    for (const struct dirent *e = readdir(d); e != NULL; e = readdir(d)) {
        if (count >= max || !parse_run(stem, e->d_name, &runs[count])) continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (!regular_file(path)) continue;
        runs[count].size = size_at(path);
        count++;
    }
    closedir(d);
#endif
    return count;
}

/* newest first: by the time, then the number; the numbered runs of an older version (no time) last */
static int newer_first(const void *a, const void *b)
{
    const Run *const x = a, *const y = b;
    const int c = strcmp(y->stamp, x->stamp);
    return c != 0 ? c : y->n - x->n;
}

int port_log_runs(const char *path, char names[][PORT_LOG_RUN_NAME], int max)
{
    static Run runs[RUNS_SCAN_MAX];
    char dir[1100], stem[200];
    dir_of(path, dir, sizeof dir);
    stem_of(path, stem, sizeof stem);
    const int count = scan_runs(dir, stem, runs, RUNS_SCAN_MAX);
    qsort(runs, (size_t)count, sizeof runs[0], newer_first);
    int out = 0;
    for (int i = 0; i < count && out < max; i++) snprintf(names[out++], PORT_LOG_RUN_NAME, "%s", runs[i].name);
    return out;
}

/* the start of the run the log at `path` holds, as "YYYYMMDD-HHMMSS": its own "started:" line, or else when the file was last written */
static void stamp_of(const char *path, char *out)
{
    out[0] = '\0';
    FILE *const f = fopen(path, "rb");
    if (f != NULL) {
        char head[2049];
        const size_t n = fread(head, 1, 2048, f);
        fclose(f);
        head[n] = '\0';
        const char *const at = strstr(head, "\nstarted: ");
        if (at != NULL && strlen(at) >= 10 + 19 && digits(at + 10, 4) && at[14] == '-' && digits(at + 15, 2) && at[17] == '-' && digits(at + 18, 2) && at[20] == ' ' &&
            digits(at + 21, 2) && at[23] == ':' && digits(at + 24, 2) && at[26] == ':' && digits(at + 27, 2)) {
            snprintf(out, STAMP_SIZE, "%.4s%.2s%.2s-%.2s%.2s%.2s", at + 10, at + 15, at + 18, at + 21, at + 24, at + 27);
            return;
        }
    }
    struct stat st;
    time_t when = stat(path, &st) == 0 ? st.st_mtime : time(NULL);
    const struct tm *const local = localtime(&when);
    if (local == NULL || strftime(out, STAMP_SIZE, "%Y%m%d-%H%M%S", local) == 0) snprintf(out, STAMP_SIZE, "00000000-000000");
}

static const char *out_base(const char *dir, const char *stem, const char *stamp, char *out, size_t cap)
{
    snprintf(out, cap, "%s/%s-%s.log", dir, stem, stamp);
    return out;
}

/* the name an older run gets: its time, and "-2"... when that is taken */
static void run_name_for(const char *dir, const char *stem, const char *stamp, char *out, size_t cap)
{
    static Run runs[RUNS_SCAN_MAX];
    const int count = scan_runs(dir, stem, runs, RUNS_SCAN_MAX);
    int taken = 0;   /* the highest number of this second's: a start after the sweep dropped the first of them must not take its name and look the oldest */
    for (int i = 0; i < count; i++)
        if (strcmp(runs[i].stamp, stamp) == 0 && runs[i].n > taken) taken = runs[i].n;
    if (taken == 0 && !there(out_base(dir, stem, stamp, out, cap))) return;
    snprintf(out, cap, "%s/%s-%s-%d.log", dir, stem, stamp, taken + 1);
}

/* an older version's file (the "-N.log" runs, the ".1" second) put under a time's name, with the player's folders hidden */
static void retime(const char *dir, const char *stem, const char *from)
{
    char stamp[STAMP_SIZE], to[1300];
    stamp_of(from, stamp);
    hide_in_file(from);
    run_name_for(dir, stem, stamp, to, sizeof to);
    (void)move_over(from, to);   /* one that cannot be moved now stays as it is, and the next start tries again: a log is never deleted for a move that failed */
}

/* the older runs kept: as many as fit in LOGS_MAX_BYTES (what the unclean, second and command logs hold counts, and a whole run of room for the one that begins) and RUNS_MAX, the newest first; the rest go */
static void sweep(const char *dir, const char *stem)
{
    static Run runs[RUNS_SCAN_MAX];
    char path[1300];
    static const char *const apart[] = { "unclean", "second", "command" };
    long used = PORT_LOG_FILE_MAX;
    for (size_t i = 0; i < sizeof apart / sizeof apart[0]; i++) {
        snprintf(path, sizeof path, "%s/%s-%s.log", dir, stem, apart[i]);
        used += size_at(path);
    }
    const int count = scan_runs(dir, stem, runs, RUNS_SCAN_MAX);
    qsort(runs, (size_t)count, sizeof runs[0], newer_first);
    int kept = 0, dropping = 0;   /* the first that does not fit goes, and every run older than it: a newer run is never dropped for an older one that is smaller */
    for (int i = 0; i < count; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, runs[i].name);
        if (!dropping && kept < RUNS_MAX - 1 && used + runs[i].size <= LOGS_MAX_BYTES) {
            kept++;
            used += runs[i].size;
        } else {
            dropping = 1;
            remove(path);
        }
    }
}

/* what an older version left: its numbered runs (-1.log...) and its second file (`path`.1) are put under their times */
static void retire_older_files(const char *path, const char *dir, const char *stem)
{
    static Run runs[RUNS_SCAN_MAX];
    char second[1300], from[1300];
    snprintf(second, sizeof second, "%s.1", path);
    if (there(second)) retime(dir, stem, second);
    const int count = scan_runs(dir, stem, runs, RUNS_SCAN_MAX);
    for (int i = 0; i < count; i++) {
        if (runs[i].stamp[0] != '\0') continue;
        snprintf(from, sizeof from, "%s/%s", dir, runs[i].name);
        retime(dir, stem, from);
    }
}

enum { ROTATED, ROTATED_UNCLEAN, HELD };   /* what became of the run that was `path`: moved aside (it ended or did not), or could not be moved */

/* the last run's log moves to its time's name (it cannot: a scanner, a viewer has it, and nothing else is touched: HELD, the new run follows it), then the older runs are
 * seen to: the files of older versions renamed, and what does not fit the limits deleted, the oldest first */
static int rotate(const char *path)
{
    char dir[1100], stem[200];
    dir_of(path, dir, sizeof dir);
    stem_of(path, stem, sizeof stem);
    int exists, older;
    retire_older_files(path, dir, stem);   /* first: what an older version left is older than the last run, and gets the earlier of two names in one second */
    const int ended = log_has_end(path, &exists, &older);
    if (!exists) {
        sweep(dir, stem);
        return ROTATED;
    }
    char stamp[STAMP_SIZE], moved[1300], kept[1100];
    stamp_of(path, stamp);
    run_name_for(dir, stem, stamp, moved, sizeof moved);
    if (!move_over(path, moved)) return HELD;
    if (older) hide_in_file(moved);   /* an older version's: it wrote no end, so nothing can be said of one */
    if (!older && !ended) {
        tagged(path, "unclean", kept, sizeof kept);
        remove(kept);
        copy_file(moved, kept);   /* the log of the run that did not end stays apart from the runs kept */
    }
    sweep(dir, stem);
    return older || ended ? ROTATED : ROTATED_UNCLEAN;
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
    log_file_path[0] = '\0';   /* port_log_dir speaks of port_log_open_in's log only */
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

int port_log_open_in(const char *player_dir) { return port_log_open_named(player_dir, GAME_LOG_FILE); }

int port_log_open_named(const char *player_dir, const char *file_name)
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
        if (strcmp(file_name, GAME_LOG_FILE) == 0) move_old_logs(player, logs);
        snprintf(path, sizeof path, "%s/%s", logs, file_name);
        if (open_at(path)) {
            snprintf(log_file_path, sizeof log_file_path, "%s", path);
            return 1;
        }
        why = "the log could not be opened in the logs folder";
    }
    snprintf(path, sizeof path, "%s/%s", player, file_name);
    if (!open_at(path)) return 0;
    snprintf(log_file_path, sizeof log_file_path, "%s", path);
    port_log("log: %s: this run's log is beside the player's files\n", why);
    return 1;
}

const char *port_log_file_path(void) { return log_file_path; }

int port_log_dir(char *out, size_t cap)
{
    if (log_file_path[0] == '\0' || cap == 0) return 0;
    dir_of(log_file_path, out, cap);
    return 1;
}

void port_log_close_file(void)
{
    log_file_path[0] = '\0';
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

static void (*tap)(const char *line);

void port_log_tap(void (*f)(const char *line)) { tap = f; }

static void scan(const char *format, va_list args)
{
    char line[512];
    const int watching = watch_text[0] != '\0' && !watch_found;
    if (!watching && tap == NULL) return;
    vsnprintf(line, sizeof line, format, args);
    if (tap != NULL) tap(line);
    if (watching && strstr(line, watch_text) != NULL) watch_found = 1;
}

static unsigned marks_logged;

unsigned port_log_marks(void) { return marks_logged; }

static void to_file(const char *format, va_list args)
{
    if (strncmp(format, "mark:", 5) == 0) marks_logged++;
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
