// SPDX-License-Identifier: GPL-3.0-or-later
#include "data_choice.h"

#include "game/sys/data_folder.h"
#include "platform/platform.h"

#include <SDL3/SDL.h>

#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <limits.h>
#endif

// a folder as one spelling, to compare: links followed where the system has them (macOS's /tmp is /private/tmp), Windows' two separators made one, one separator last
static void one_spelling(const char *path, char *out, size_t cap)
{
#ifdef _WIN32
    SDL_strlcpy(out, path, cap);
    for (char *c = out; *c != '\0'; ++c)
        if (*c == '\\') *c = '/';
#else
    char real[PATH_MAX];
    SDL_strlcpy(out, realpath(path, real) != NULL ? real : path, cap);
#endif
    for (size_t n = strlen(out); n > 1 && out[n - 1] == '/'; --n) out[n - 1] = '\0';
}

static int same(const char *a, const char *b)
{
    char x[DATA_FOLDER_PATH], y[DATA_FOLDER_PATH];
    one_spelling(a, x, sizeof x);
    one_spelling(b, y, sizeof y);
#ifdef _WIN32
    return SDL_strcasecmp(x, y) == 0;
#else
    return strcmp(x, y) == 0;
#endif
}

// the mover takes `current` alone, so this program's own hold is let go first. Events are pumped so the window is not taken for hung.
static int move_data(const char *base, const char *current, const char *target, char *why, size_t why_cap)
{
    DataMove *const move = data_folder_move_start(base, current, target, why, why_cap);
    if (move == NULL) return 0;
    DataMoveProgress progress;
    DataMoveState state;
    while ((state = data_folder_move_step(move, &progress)) == DATA_MOVE_RUNNING) SDL_PumpEvents();
    data_folder_move_free(move);
    if (state != DATA_MOVE_DONE) SDL_strlcpy(why, progress.why, why_cap);
    return state == DATA_MOVE_DONE;
}

int data_choice_apply(const char *base, const char *current, const char *program, const char *picked, char *target, size_t target_cap, char *why, size_t why_cap)
{
    why[0] = '\0';
    if (same(picked, current)) return SDL_strlcpy(target, current, target_cap), 1;
    char to[DATA_FOLDER_PATH];
    const DataDest kind = data_folder_check(current, picked, program, to, sizeof to, why, why_cap);
    if (kind == DATA_DEST_REFUSED) return 0;

    char held[DATA_FOLDER_PATH];
    platform_data_folder_release();
    int done;
    if (kind == DATA_DEST_HAS_DATA) {   // "use this folder": nothing is copied, and somebody moving it keeps us out
        platform_set_user_dir(to);
        done = platform_data_folder_hold(held, sizeof held) == PLATFORM_DATA_HELD;
        if (!done) SDL_strlcpy(why, "That folder is in use: close the other program first.", why_cap);
        else done = data_folder_point(base, to, why, why_cap);
    } else {
        done = move_data(base, current, to, why, why_cap);
    }
    platform_data_folder_release();
    platform_set_user_dir(done ? to : current);
    (void)platform_data_folder_hold(held, sizeof held);
    if (done) SDL_strlcpy(target, to, target_cap);
    return done;
}
