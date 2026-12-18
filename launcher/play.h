/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What Drive does, with no window: the player's last choice of mode and edition (<player folder>/manager.ini), the editions there are, the game's
 * arguments for a choice, and the game run as its own process. */
#ifndef TNFS_MANAGER_PLAY_H
#define TNFS_MANAGER_PLAY_H

#include <SDL3/SDL.h>

#include <stddef.h>

#include "formats/edition_ini.h"

#ifdef __cplusplus
extern "C" {
#endif

/* the order of the game's modes (port_profile.h) */
enum { PLAY_STOCK, PLAY_RESTORED, PLAY_RESTOMOD, PLAY_MODES };

enum { PLAY_GAME_MAX = 1024 };

/* what --mode takes: "stock", "restored", "restomod" */
const char *play_mode_key(int mode);

typedef struct {
    int mode;
    char edition[EDITION_ID_MAX + 1]; /* Restomod's; "" the standard one */
    char game[PLAY_GAME_MAX];         /* the game's program the player chose; "" when none was */
} PlayChoice;

/* the last choice kept; when none was (or what was kept cannot be read), the mode port.cfg names, else Restored; and the standard edition */
void play_choice_load(const char *player, PlayChoice *c);
/* 1 when it was written (the player folder is made if it is not there): edition and game in manager.ini, the mode as port.cfg's profile= line (the one store the game reads too;
 * its other lines are kept). Not while the game runs: the caller checks */
int play_choice_save(const char *player, const PlayChoice *c);

typedef struct {
    char id[EDITION_ID_MAX + 1];
    char name[EDITION_NAME_MAX + 1];
} PlayEdition;

/* the editions of editions/ whose file reads, by id, at most `cap`; how many */
int play_editions(const char *player, PlayEdition *out, int cap);

enum { PLAY_ARGS_MAX = 12 };

/* the game's arguments (NULL at the end) for `c`; `user` is given to the game as --user and `data` as --data when not NULL. The strings are the caller's. */
void play_args(const char *game, const char *user, int managed_updates, const char *data, const PlayChoice *c, const char *args[PLAY_ARGS_MAX]);

typedef struct {
    SDL_Process *process; /* NULL when none runs */
    int exit_code;        /* of the last run that ended */
} PlayRun;

/* starts args[0]: 1, or 0 with `why`. Nothing is started while one runs. */
int play_start(PlayRun *run, const char *const *args, char *why, size_t why_cap);
/* 1 while the game runs; once it has ended, exit_code is its status */
int play_poll(PlayRun *run);
/* lets go of the process: a game that runs goes on */
void play_free(PlayRun *run);
/* the Manager is closing: under --managed-updates or in an AppImage waits for a game that still runs (whatever started the Manager
 * watches it, or its mount goes), then as play_free */
void play_leave(PlayRun *run, int managed_updates);

#ifdef __cplusplus
}
#endif

#endif
