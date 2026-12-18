/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "setup.h"

#include "installed.h"

#include <SDL3/SDL.h>

static int there(const char *player, const char *name)
{
    char path[1100];
    if (player[0] == '\0' || SDL_snprintf(path, sizeof path, "%s/%s", player, name) >= (int)sizeof path) return 0;
    return SDL_GetPathInfo(path, NULL);
}

static void size_text(Uint64 bytes, char *out, size_t cap)
{
    static const char *const UNIT[] = { "KB", "MB", "GB" };
    double n = (double)bytes / 1024.0;
    int u = 0;
    for (; n >= 1000.0 && u < 2; u++) n /= 1024.0;
    SDL_snprintf(out, cap, u == 0 ? "%.0f %s" : "%.1f %s", n, UNIT[u]);
}

/* the room the files under `folder` take, but not those of its `skip` folder */
static void folder_size(const char *folder, const char *skip, char *out, size_t cap)
{
    Uint64 bytes = 0;
    int count = 0;
    char **const names = SDL_GlobDirectory(folder, NULL, 0, &count);   /* every file and folder under it */
    const size_t skipped = skip != NULL ? SDL_strlen(skip) : 0;
    for (int i = 0; names != NULL && i < count; i++) {
        if (skip != NULL && SDL_strncmp(names[i], skip, skipped) == 0 && (names[i][skipped] == '/' || names[i][skipped] == '\\')) continue;
        char path[2300];
        SDL_PathInfo info;
        SDL_snprintf(path, sizeof path, "%s/%s", folder, names[i]);
        if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE) bytes += info.size;
    }
    SDL_free(names);
    size_text(bytes, out, cap);
}

/* a folder's name without the separator at its end */
static void trim(char *folder)
{
    size_t n = SDL_strlen(folder);
    while (n > 1 && (folder[n - 1] == '/' || folder[n - 1] == '\\')) folder[--n] = '\0';
}

void setup_data(const char *game, const char *player, const char *given, SetupData *d)
{
    SDL_zerop(d);
    SDL_strlcpy(d->folder[SETUP_FOLDER_GAME], game, sizeof d->folder[0]);
    char *const last = SDL_max(SDL_strrchr(d->folder[SETUP_FOLDER_GAME], '/'), SDL_strrchr(d->folder[SETUP_FOLDER_GAME], '\\'));
    if (last != NULL) *last = '\0';
    else d->folder[SETUP_FOLDER_GAME][0] = '\0';
    SDL_strlcpy(d->folder[SETUP_FOLDER_USER], player, sizeof d->folder[0]);
    trim(d->folder[SETUP_FOLDER_USER]);
    if (player[0] != '\0') folder_size(d->folder[SETUP_FOLDER_USER], "gamedata", d->size[SETUP_FOLDER_USER], sizeof d->size[0]);
    if (player[0] != '\0') folder_size(d->folder[SETUP_FOLDER_USER], NULL, d->total, sizeof d->total);
    if (given != NULL) {
        SDL_strlcpy(d->folder[SETUP_FOLDER_DATA], given, sizeof d->folder[0]);
        return;
    }
    if (!installed_cd_dir(d->folder[SETUP_FOLDER_DATA], sizeof d->folder[0])) return;
    folder_size(d->folder[SETUP_FOLDER_DATA], NULL, d->size[SETUP_FOLDER_DATA], sizeof d->size[0]);
}

void setup_state(const char *player, int data_given, int mode_chosen, SetupState *s)
{
    char cd[1200];
    s->installed = data_given || installed_cd_dir(cd, sizeof cd);
    s->done[0] = s->installed || there(player, "gamedata");
    s->done[1] = s->installed;
    s->done[2] = s->done[1] && (mode_chosen || there(player, "manager.ini") || there(player, "port.cfg"));
    s->done[3] = s->done[2] && there(player, "port.cfg");   /* the game writes it when it runs; a new install through the Manager does too (setup_copy.h) */
}
