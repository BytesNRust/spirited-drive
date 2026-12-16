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

void setup_state(const char *player, int data_given, int mode_chosen, SetupState *s)
{
    char cd[1200];
    s->installed = data_given || installed_cd_dir(cd, sizeof cd);
    s->done[0] = s->installed || there(player, "gamedata");
    s->done[1] = s->installed;
    s->done[2] = s->done[1] && (mode_chosen || there(player, "manager.ini") || there(player, "port.cfg"));
    s->done[3] = s->done[2] && there(player, "port.cfg");   /* the game writes it: it ran */
}
