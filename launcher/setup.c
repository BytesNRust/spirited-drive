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

void setup_data(const char *given, SetupData *d)
{
    d->size[0] = '\0';
    if (given != NULL) {
        SDL_snprintf(d->folder, sizeof d->folder, "%s", given);
        return;
    }
    if (!installed_cd_dir(d->folder, sizeof d->folder)) return;
    Uint64 bytes = 0;
    int count = 0;
    char **const names = SDL_GlobDirectory(d->folder, NULL, 0, &count);   /* every file and folder under it */
    for (int i = 0; names != NULL && i < count; i++) {
        char path[2300];
        SDL_PathInfo info;
        SDL_snprintf(path, sizeof path, "%s/%s", d->folder, names[i]);
        if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE) bytes += info.size;
    }
    SDL_free(names);
    size_text(bytes, d->size, sizeof d->size);
}

void setup_state(const char *player, int data_given, int mode_chosen, SetupState *s)
{
    char cd[1200];
    s->installed = data_given || installed_cd_dir(cd, sizeof cd);
    s->done[0] = s->installed || there(player, "gamedata");
    s->done[1] = s->installed;
    s->done[2] = s->done[1] && (mode_chosen || there(player, "manager.ini") || there(player, "port.cfg"));
    s->done[3] = s->done[2] && there(player, "port.cfg");   /* the game writes it: it ran */
}
