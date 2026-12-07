/* A long TNFS_INPUT_SCRIPT is taken whole: a walk of more than 64 steps (content_menus' own part, its way in cut short with ELSE) lost
 * its last ones without a word, its closing WAIT among them, and the game ran on until the test's timeout. 99 mouse moves, then a Down:
 * the Down is pressed. A script past the limits (steps or bytes) says so in the log as a bad item, which the walks fail on.
 * Usage: test_script_many [steps | bytes] (none: the long script is taken). */
#include "platform/platform.h"
#include "sys/port_log.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MOVES = 99, FRAME_MS = 20, RUN_MS = 3000, TOO_MANY = 300, TOO_LONG = 9000 };

static char script[2 * TOO_LONG];

/* `moves` mouse moves (each at least `pad` bytes long), then a Down */
static void build(int moves, int pad)
{
    size_t at = 0;
    for (int i = 0; i < moves; i++) at += (size_t)snprintf(script + at, sizeof script - at, "%0*d:MOUSE:%d:%d,", pad, 0, 10 + i % 600, 20 + i % 400);
    snprintf(script + at, sizeof script - at, "0:DOWN");
}

static int log_has(const char *path, const char *text)
{
    static char buf[1 << 16];
    FILE *const f = fopen(path, "rb");
    if (f == NULL) return 0;
    const size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = '\0';
    return strstr(buf, text) != NULL;
}

int main(int argc, char **argv)
{
    const char *const mode = argc > 1 ? argv[1] : "";
    const int steps = strcmp(mode, "steps") == 0, bytes = strcmp(mode, "bytes") == 0;
    if (steps) build(TOO_MANY, 1);
    else if (bytes) build(TOO_LONG / 18, 5);   /* 500 moves of 20 bytes and more */
    else build(MOVES, 1);
    CHECK(strlen(script) > (bytes ? (size_t)TOO_LONG : 1000));
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("TNFS_INPUT_SCRIPT", script, 1);
    char pref[64], log_path[256];
    snprintf(pref, sizeof pref, "script_many_%s", argc > 1 ? mode : "whole");
    setenv("TNFS_PREF_DIR", pref, 1);   /* the platform's log in a folder of the test's own, not the player's */

    const PlatformConfig config = { 640, 480, "test", 0, 0, 0 };
    CHECK(platform_init(&config));
    snprintf(log_path, sizeof log_path, "%s", port_log_file_path());
    if (steps || bytes) {
        port_log_close_file();
        CHECK(log_has(log_path, "bad TNFS_INPUT_SCRIPT item"));
        CHECK(log_has(log_path, steps ? "more than 256 steps" : "longer than 8192 bytes"));
        platform_shutdown();
        return TEST_REPORT();
    }
    const int down = platform_script_key("DOWN");
    int pressed = 0;
    const uint32_t start = platform_ticks_ms();
    while (platform_ticks_ms() - start < RUN_MS && !pressed) {
        CHECK(platform_poll_events());
        pressed = platform_key_down(down);
        platform_sleep_ms(FRAME_MS);
    }
    CHECK(pressed);   /* the 100th step was taken */
    port_log_close_file();
    CHECK(!log_has(log_path, "bad TNFS_INPUT_SCRIPT item"));

    platform_shutdown();
    return TEST_REPORT();
}
