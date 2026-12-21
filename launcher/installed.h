/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's Mods page with no window: its rows, from the game's mod store (game/sys/mod_store.h) in the player's folder
 * (platform_set_user_dir), and an install that runs beside the window. */
#ifndef TNFS_MANAGER_INSTALLED_H
#define TNFS_MANAGER_INSTALLED_H

#include <SDL3/SDL.h>

#include <stddef.h>

#include "formats/mod_ini.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { INSTALLED_MAX = 256, INSTALL_PATH_MAX = 1024, INSTALL_MESSAGE_MAX = 400, INSTALLED_EDITIONS_MAX = 256, INSTALLED_EDITIONS_TEXT = 512 };

enum {
    INSTALLED_OK,
    INSTALLED_UNREADABLE, /* a folder of mods/ the game leaves out: `why` */
    INSTALLED_REMOVED,    /* not installed, with a backup Previous version brings back */
    INSTALLED_STATES
};

typedef struct {
    char id[MOD_INI_ID_MAX + 1];
    char name[MOD_INI_NAME_MAX + 1];
    char version[MOD_INI_VERSION_MAX + 1]; /* "" when unreadable, as name and author */
    char author[MOD_INI_AUTHOR_MAX + 1];
    char licence[MOD_INI_LICENCE_MAX + 1]; /* the card's licence=; "" when not given */
    char why[160];
    int state;   /* INSTALLED_* */
    int used;    /* editions that name it */
    char editions[INSTALLED_EDITIONS_TEXT]; /* their names, "Alpha, Beta"; "" when none */
    int backups; /* versions Previous version can bring back */
} InstalledRow;

/* "ok", "unreadable" or "removed" */
const char *installed_state_key(int state);

/* the installed mods and the unreadable folders, by id, then the removed ones; how many (at most `cap`) */
int installed_list(InstalledRow *out, int cap);

typedef struct {
    SDL_Thread *thread; /* NULL when none runs */
    SDL_AtomicInt done;
    char path[INSTALL_PATH_MAX];
    char message[INSTALL_MESSAGE_MAX]; /* what it did, or why not, once it has ended */
    char id[MOD_INI_ID_MAX + 1];       /* the mod it installed, "" when it did not */
} InstallJob;

/* the CD a format 2 mod takes files from, looked up and given to mod_store: 1 when there is one */
int installed_find_cd(void);

/* the CD's folder into `out` ("" when there is none), nothing else changed: 1 when one was found */
int installed_cd_dir(char *out, size_t cap);

/* installs the zip at `path` on a thread; 1, or 0 with `message` set. Nothing is started while one runs. */
int install_start(InstallJob *job, const char *path);
/* 1 while it runs; once it has ended, `message` says how */
int install_poll(InstallJob *job);
/* waits for one that runs to end */
void install_wait(InstallJob *job);

#ifdef __cplusplus
}
#endif

#endif
