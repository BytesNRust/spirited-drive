/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What Play does, with no window: the player's last choice of mode and edition (<player folder>/manager.ini), the editions there are, the game's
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
/* what the Play page says of a mode, one wording everywhere: A the tag line, B one sentence, C the fine print */
const char *play_mode_tag(int mode);
const char *play_mode_body(int mode);
const char *play_mode_fine(int mode);
/* the grey line in the picture frame saying why there is no picture */
const char *play_picture_reason(void);
/* the line about the edition played: `name` is the edition's, "" for the standard one (a fact, nothing else) */
void play_edition_line(int mode, const char *name, char *out, size_t cap);

typedef struct {
    int mode;
    char edition[EDITION_ID_MAX + 1]; /* Restomod's; "" the standard one */
    char game[PLAY_GAME_MAX];         /* the game's program the player chose; "" when none was */
} PlayChoice;

/* the last choice kept; Restored and the standard edition when none was (or what was kept cannot be read) */
void play_choice_load(const char *player, PlayChoice *c);
/* 1 when it was written (the player folder is made if it is not there) */
int play_choice_save(const char *player, const PlayChoice *c);

typedef struct {
    char id[EDITION_ID_MAX + 1];
    char name[EDITION_NAME_MAX + 1];
} PlayEdition;

/* the editions of editions/ whose file reads, by id, at most `cap`; how many */
int play_editions(const char *player, PlayEdition *out, int cap);

enum { PLAY_ARGS_MAX = 12 };

/* the game's arguments (NULL at the end) for `c`; `user` is given to the game as --user and `data` as --data when not NULL. The strings are the caller's. */
void play_args(const char *game, const char *user, const char *data, const PlayChoice *c, const char *args[PLAY_ARGS_MAX]);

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

#ifdef __cplusplus
}
#endif

#endif
