/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: starts Spirited Drive Manager for the game (game/sys/manager_start.h says when). */
#include "manager_open.h"

#include "game/sys/manager_start.h"
#include "platform/platform.h"

#include <SDL3/SDL.h>

#include <string.h>

/* how long a Manager that cannot open its window has to say so by ending with an error */
enum { MANAGER_FAILS_WITHIN_MS = 2000 };

static int is_file(const char *path, void *ctx)
{
    (void)ctx;
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

int manager_open(const char *user, int managed_updates, int first_play)
{
    const char *const display = SDL_getenv("SDL_VIDEO_DRIVER");
    if (display != NULL && strcmp(display, "dummy") == 0) return 0;   /* a headless run has nobody to show it to */
    char program[1200];
    if (!manager_start_find(SDL_GetBasePath(), is_file, NULL, program, sizeof program)) return 0;
    const char *args[6];
    int n = 0;
    args[n++] = program;
    if (user != NULL) args[n++] = "--user", args[n++] = user;
    if (managed_updates) args[n++] = "--managed-updates";
    if (first_play) args[n++] = "--first-play";
    args[n] = NULL;
    SDL_Process *const process = SDL_CreateProcess(args, false);
    if (process == NULL) return 0;
    int code = 0, ended = 0;
    for (const Uint64 until = SDL_GetTicks() + MANAGER_FAILS_WITHIN_MS; !ended && SDL_GetTicks() < until; SDL_Delay(20))
        ended = SDL_WaitProcess(process, false, &code);
    /* port: RecompLauncher (--managed-updates) takes the run for over when the program it started ends, and an AppImage (APPIMAGE) is unmounted then,
     * from under the Manager: in both the game stays as long as the Manager does */
    if (!ended && (managed_updates || SDL_getenv("APPIMAGE") != NULL)) {
        platform_data_folder_release();   /* port: the game only waits from here, and the Manager's move takes the data folder alone */
        SDL_WaitProcess(process, true, &code), code = 0;
    }
    SDL_DestroyProcess(process);   /* lets go of the handle only: a Manager not waited for goes on */
    return !ended || code == 0;
}
