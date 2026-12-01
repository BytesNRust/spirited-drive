/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The update check over SDL3: a thread asks our API (api.bytesnrust.com; the question counts the start) through the system's curl (shipped with macOS, Windows 10+ and
 * nearly every Linux), so the game needs no TLS library. The command line is a constant: nothing from the network
 * or the player reaches the shell. Any failure (no curl, offline, rate limit) just ends as UPDATE_NONE. */
#if defined(_WIN32)
#define _CRT_RAND_S   /* rand_s, declared by stdlib.h */
#endif
#include "game/platform/update.h"

#include "core/update/update_check.h"
#include "update/usage.h"
#include "game/sys/port_log.h"

#include <SDL3/SDL.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/platform/sdl3/process_pipe.h"

#if defined(_WIN32)
#include <windows.h>
#endif

#define UPDATE_ANSWER_MAX 65536

static SDL_AtomicInt state;          /* an UpdateState */
static SDL_AtomicInt started;
static char current[32];
static char latest_found[32];        /* written by the thread before `state` turns UPDATE_NEWER */
static char outcome[128];            /* why the check ended as it did (for the bug-report log and `--update-check`); written before `state` leaves UPDATE_PENDING */

/* the check's outcome in a line: in the log, and for platform_update_check_why */
static void say(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(outcome, sizeof outcome, format, args);
    va_end(args);
    port_log("update check: %s\n", outcome);
}

/* NULL when this run may reach our API, else why not. Only a release build may (TNFS_RELEASE_BUILD: a development tree, whatever its version says, would count as a
 * player); TNFS_NO_SEND, set by the test suite and the CI's smoke runs, stops a release build too. */
static const char *send_refused(void)
{
#if defined(TNFS_RELEASE_BUILD)
    const char *const off = getenv("TNFS_NO_SEND");
    return off != NULL && off[0] != '\0' ? "off: TNFS_NO_SEND is set" : NULL;
#else
    return "off: not a release build";
#endif
}

#if !defined(__EMSCRIPTEN__)
/* the command started: on Windows curl is System32's own (never the exe's folder, the current one or an earlier PATH entry: CreateProcess searches them first) */
static ProcessPipe *open_command(const char *cmd)
{
#if defined(_WIN32)
    char dir[MAX_PATH], line[600];
    const UINT n = GetSystemDirectoryA(dir, sizeof dir);
    if (n == 0 || n >= sizeof dir || !update_windows_command(cmd, dir, line, sizeof line)) return NULL;
    return process_pipe_open(line);
#else
    return process_pipe_open(cmd);
#endif
}

/* 1 and `buf` filled when curl answered; else 0 and `outcome` says how it failed */
static int fetch_latest_json(char *buf, size_t cap)
{
    char cmd[512];
    int made;
#if defined(TNFS_UPDATE_TEST)
    /* the update test builds only (never a release: CMakeLists.txt): a server of the test's own, and http, so that the failures can be made to happen */
    const char *const base = getenv("TNFS_UPDATE_API_BASE");
    made = base != NULL && base[0] != '\0' ? update_api_command_at(cmd, sizeof cmd, base, 1, NULL, current) : update_api_command(cmd, sizeof cmd, NULL, current);
#else
    made = update_api_command(cmd, sizeof cmd, NULL, current);
#endif
    if (!made) return say("no command for version %s", current), 0;
    ProcessPipe *pipe = open_command(cmd);
    if (!pipe) return say("could not start curl"), 0;
    size_t n = 0, got;
    while (n + 1 < cap && (got = process_pipe_read(pipe, buf + n, cap - 1 - n)) > 0) n += got;
    buf[n] = '\0';
    /* a long answer (long release notes): keep only the start, where tag_name is, but read the rest so curl
     * ends normally instead of failing on a closed pipe */
    char drain[4096];
    while (process_pipe_read(pipe, drain, sizeof drain) > 0) {
    }
    int status = process_pipe_close(pipe);
    if (status != 0) {
        char why[112];
        update_curl_reason(status, why, sizeof why);
        return say("%s", why), 0;
    }
    if (n == 0) return say("curl answered nothing"), 0;
    return 1;
}

static int SDLCALL update_thread(void *unused)
{
    (void)unused;
    static char answer[UPDATE_ANSWER_MAX];
    char tag[32];
    int result = UPDATE_NONE;   /* offline, 503 {"latest":null} before the first release, HTML, garbage: no notice */
    if (fetch_latest_json(answer, sizeof answer)) {
        if (!update_parse_api_latest(answer, tag, sizeof tag)) {
            say("the answer has no usable latest version");
        } else if (update_version_compare(tag, current) > 0) {
            say("latest %s is newer than %s", tag, current);
            memcpy(latest_found, tag, sizeof latest_found);
            result = UPDATE_NEWER;
        } else {
            say("latest %s is not newer than %s", tag, current);
        }
    }
    SDL_SetAtomicInt(&state, result);
    return 0;
}
#endif

#if !defined(__EMSCRIPTEN__)
typedef struct {
    char event[24];
    char version[40];
} StatsPost;

static SDL_AtomicInt stats_unstarted;   /* events posted whose curl has not been started yet (platform_stats_flush) */

/* one anonymous event, on its own thread; the answer (204) is thrown away */
static int SDLCALL stats_thread(void *arg)
{
    StatsPost *post = arg;
    char cmd[512];
    ProcessPipe *const pipe = update_api_command(cmd, sizeof cmd, post->event, post->version) ? open_command(cmd) : NULL;
    (void)SDL_AddAtomicInt(&stats_unstarted, -1);   /* curl runs on its own from here, even if the game ends */
    if (pipe) {
        char drain[256];
        while (process_pipe_read(pipe, drain, sizeof drain) > 0) {
        }
        (void)process_pipe_close(pipe);
    }
    SDL_free(post);
    return 0;
}
#endif

void platform_stats_post(const char *event, const char *version)
{
#if !defined(__EMSCRIPTEN__)
    if (send_refused() != NULL) return;
    if (!event || !version || strlen(event) >= sizeof(((StatsPost *)0)->event) || strlen(version) >= sizeof(((StatsPost *)0)->version))
        return;
    StatsPost *post = SDL_calloc(1, sizeof *post);
    if (!post) return;
    memcpy(post->event, event, strlen(event) + 1);
    memcpy(post->version, version, strlen(version) + 1);
    (void)SDL_AddAtomicInt(&stats_unstarted, 1);
    SDL_Thread *thread = SDL_CreateThread(stats_thread, "stats-event", post);
    if (!thread) {
        (void)SDL_AddAtomicInt(&stats_unstarted, -1);
        SDL_free(post);
        return;
    }
    SDL_DetachThread(thread);
#else
    (void)event, (void)version;
#endif
}

void platform_stats_flush(unsigned max_ms)
{
#if !defined(__EMSCRIPTEN__)
    for (unsigned waited = 0; waited < max_ms && SDL_GetAtomicInt(&stats_unstarted) > 0; waited += 10) SDL_Delay(10);
#else
    (void)max_ms;
#endif
}

void platform_update_check_start(const char *current_version)
{
    if (!SDL_CompareAndSwapAtomicInt(&started, 0, 1)) return;
    if (!current_version || update_is_dev_build(current_version) || strlen(current_version) >= sizeof current) {
        snprintf(outcome, sizeof outcome, "off: a development build or no version");
        SDL_SetAtomicInt(&state, UPDATE_NONE);
        return;
    }
    if (send_refused() != NULL) {
        say("%s", send_refused());
        SDL_SetAtomicInt(&state, UPDATE_NONE);
        return;
    }
    memcpy(current, current_version, strlen(current_version) + 1);
#if defined(__EMSCRIPTEN__)
    SDL_SetAtomicInt(&state, UPDATE_NONE);     /* the web build is always the served one */
#else
    SDL_Thread *thread = SDL_CreateThread(update_thread, "update-check", NULL);
    if (!thread) {
        snprintf(outcome, sizeof outcome, "no thread for the check");
        SDL_SetAtomicInt(&state, UPDATE_NONE);
        return;
    }
    SDL_DetachThread(thread);
#endif
}

const char *platform_update_check_why(void)
{
    return SDL_GetAtomicInt(&state) == UPDATE_PENDING ? "" : outcome;
}

UpdateState platform_update_check_poll(char *latest, size_t cap)
{
    int s = SDL_GetAtomicInt(&state);
    if (s == UPDATE_NEWER && latest && cap > 0) {
        SDL_MemoryBarrierAcquire();
        size_t n = strlen(latest_found);
        if (n + 1 > cap) n = cap - 1;
        memcpy(latest, latest_found, n);
        latest[n] = '\0';
    }
    return (UpdateState)s;
}

int platform_open_releases_page(void)
{
    return SDL_OpenURL(UPDATE_RELEASES_PAGE) ? 1 : 0;
}

/* usage statistics v2 */

static SDL_AtomicInt usage_out;      /* 1 while a post's thread runs */
static SDL_AtomicInt usage_status;   /* the last post's HTTP status, 0 none */

/* where it goes; NULL: nowhere */
static const char *usage_url(void)
{
#if defined(TNFS_USAGE_TEST)
    /* the send test's own build (never the game's): only a server on this machine, never our API */
    const char *const url = getenv("TNFS_USAGE_API_URL");
    return url != NULL && strncmp(url, "http://127.0.0.1:", 17) == 0 ? url : NULL;
#else
    return USAGE_API_URL;
#endif
}

#if !defined(__EMSCRIPTEN__)
/* curl run with `body` on its standard input; the HTTP status it printed, 0 when there was none */
static int usage_curl(const char *url, const char *body)
{
    char curl[600];
#if defined(_WIN32)
    char dir[MAX_PATH];
    const UINT n = GetSystemDirectoryA(dir, sizeof dir);
    if (n == 0 || n >= sizeof dir) return 0;
    snprintf(curl, sizeof curl, "%s\\%s", dir, UPDATE_CURL);
#else
    snprintf(curl, sizeof curl, "%s", UPDATE_CURL);
#endif
    /* -q first: no .curlrc of the player's; no redirect is followed */
    const char *const args[] = { curl, "-q", "-s", "--max-time", "5",
#if defined(TNFS_USAGE_TEST)
                                 "--proto", "=http", "--noproxy", "*",
#else
                                 "--proto", "=https",
#endif
                                 "-A", UPDATE_API_NAME, "-H", "Content-Type: application/json", "--data-binary", "@-",
                                 "-o", UPDATE_NULL_DEV, "-w", "%{http_code}", url, NULL };
    SDL_Process *const process = SDL_CreateProcess(args, true);
    if (process == NULL) return 0;
    SDL_IOStream *const in = SDL_GetProcessInput(process);
    const size_t length = strlen(body);
    /* the pipe may take the body in parts (non-blocking): go on while it does, a bounded time (curl gives up after 5 s) */
    size_t done = 0;
    for (int waits = 0; in != NULL && done < length && waits < 1000;) {
        const size_t n = SDL_WriteIO(in, body + done, length - done);
        done += n;
        if (n > 0) continue;
        if (SDL_GetIOStatus(in) != SDL_IO_STATUS_NOT_READY) break;
        SDL_Delay(5);
        waits++;
    }
    const bool written = done == length;
    if (in != NULL) SDL_CloseIO(in);
    size_t size = 0;
    int code = -1;
    char *const out = SDL_ReadProcess(process, &size, &code);
    const int status = written && out != NULL ? atoi(out) : 0;
    SDL_free(out);
    SDL_DestroyProcess(process);
    return status >= 100 && status < 600 ? status : 0;
}

static int SDLCALL usage_thread(void *arg)
{
    char *const body = arg;
    const char *const url = usage_url();
    SDL_SetAtomicInt(&usage_status, url != NULL ? usage_curl(url, body) : 0);
    SDL_SetAtomicInt(&usage_out, 0);
    SDL_free(body);
    return 0;
}
#endif

void platform_usage_post(const char *body)
{
    if (body == NULL || !SDL_CompareAndSwapAtomicInt(&usage_out, 0, 1)) return;
    SDL_SetAtomicInt(&usage_status, 0);
#if !defined(__EMSCRIPTEN__)
    if (send_refused() == NULL) {
        char *const copy = SDL_strdup(body);
        SDL_Thread *const thread = copy != NULL ? SDL_CreateThread(usage_thread, "usage-post", copy) : NULL;
        if (thread != NULL) {
            SDL_DetachThread(thread);
            return;
        }
        SDL_free(copy);
    }
#endif
    SDL_SetAtomicInt(&usage_out, 0);
}

int platform_usage_answer(void)
{
    return SDL_GetAtomicInt(&usage_out) ? -1 : SDL_GetAtomicInt(&usage_status);
}

void platform_usage_wait(unsigned max_ms)
{
    for (unsigned waited = 0; waited < max_ms && SDL_GetAtomicInt(&usage_out); waited += 10) SDL_Delay(10);
}

int platform_usage_random(uint8_t out[16])
{
#if defined(_WIN32)
    for (int i = 0; i < 16; i += 4) {
        unsigned int r = 0;
        if (rand_s(&r) != 0) return 0;
        memcpy(out + i, &r, 4);
    }
    return 1;
#elif defined(__EMSCRIPTEN__)
    (void)out;
    return 0;
#else
    FILE *const f = fopen("/dev/urandom", "rb");
    if (f == NULL) return 0;
    const int ok = fread(out, 1, 16, f) == 16;
    fclose(f);
    return ok;
#endif
}
