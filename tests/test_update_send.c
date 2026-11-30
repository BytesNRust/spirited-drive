/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Who may reach our API (game/platform/sdl3/update_sdl3.c, the real file; the program it would run is a fake that only keeps the command line): only a release build
 * (TNFS_RELEASE_BUILD), and not one with TNFS_NO_SEND set, as every test and every CI smoke run has. Built twice: test_update_send_dev without the define,
 * test_update_send_release with it. The version given is a release's bare one: the build decides, not the string. */
#include "game/platform/sdl3/process_pipe.h"
#include "game/platform/update.h"
#include "game/sys/port_log.h"
#include "test.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_AtomicInt run_count;

ProcessPipe *process_pipe_open(const char *command_line)
{
    (void)command_line;
    (void)SDL_AddAtomicInt(&run_count, 1);
    static int fake;
    return (ProcessPipe *)&fake;
}
size_t process_pipe_read(ProcessPipe *pipe, void *buf, size_t cap) { (void)pipe, (void)buf, (void)cap; return 0; }
int process_pipe_close(ProcessPipe *pipe) { (void)pipe; return 0; }
void port_log(const char *format, ...) { (void)format; }

/* TNFS_NO_SEND=1 or none, in the C library's own environment (what the game reads) */
static int set_off(int off)
{
#if defined(_WIN32)
    return _putenv_s("TNFS_NO_SEND", off ? "1" : "") == 0;
#else
    return (off ? setenv("TNFS_NO_SEND", "1", 1) : unsetenv("TNFS_NO_SEND")) == 0;
#endif
}

/* the programs started by one event and one update check */
static void send_both(int *events, int *checks, char *why, size_t why_size)
{
    platform_stats_post("first_start", "9.9.9");
    platform_stats_flush(5000);
    *events = SDL_GetAtomicInt(&run_count);
    platform_update_check_start("9.9.9");
    char latest[32];
    for (int i = 0; i < 500 && platform_update_check_poll(latest, sizeof latest) == UPDATE_PENDING; i++) SDL_Delay(10);
    CHECK(platform_update_check_poll(latest, sizeof latest) == UPDATE_NONE);
    *checks = SDL_GetAtomicInt(&run_count) - *events;
    snprintf(why, why_size, "%s", platform_update_check_why());
}

/* usage: test_update_send_* [off]   ("off": run with TNFS_NO_SEND=1) */
int main(int argc, char **argv)
{
    const int off = argc > 1 && strcmp(argv[1], "off") == 0;
    CHECK(set_off(off));
    int events = -1, checks = -1;
    char why[128];
    send_both(&events, &checks, why, sizeof why);
#if defined(TNFS_RELEASE_BUILD)
    CHECK_EQ_INT(events, off ? 0 : 1);
    CHECK_EQ_INT(checks, off ? 0 : 1);
    if (off) CHECK(strstr(why, "TNFS_NO_SEND") != NULL);
#else
    CHECK_EQ_INT(events, 0);
    CHECK_EQ_INT(checks, 0);
    CHECK(strstr(why, "not a release build") != NULL);
#endif
    return TEST_REPORT();
}
