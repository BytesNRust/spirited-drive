/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Catalogue page's work beside the window: the cached index read at the start (no network), the index fetched once, when the page is first
 * opened, the thumbnails and one install at a time, each on a thread. The page (catalogue_page.cpp) shows the fields and sets the _asked ones; main.c calls catalogue_run_step each frame. */
#ifndef TNFS_MANAGER_CATALOGUE_RUN_H
#define TNFS_MANAGER_CATALOGUE_RUN_H

#include <SDL3/SDL.h>

#include "catalogue_model.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    CatalogueSource source;
    char player[1024], base[256];
    uint8_t keys[CATALOGUE_KEYS][CATALOGUE_KEY_SIZE];

    int opened;                  /* the page was opened: the index is read, or being read */
    SDL_Thread *fetch, *thumbs, *install;
    SDL_AtomicInt fetch_done, install_done, thumbs_ready, stop, thumbs_done;
    Catalogue catalogue;         /* the cached one until the fetch has ended */
    Catalogue fetched;           /* the fetch thread's, taken into `catalogue` when it has ended */
    char status[8];              /* "ok", "offline" (the cached one) or "none" */
    char message[400];           /* why not "ok" */
    int thumbs_seen;             /* of thumbs_ready, the pictures loaded */
    SDL_Texture *pictures[CATALOGUE_ENTRIES_MAX];

    CatalogueFilter filter;
    int install_asked;           /* an entry's Install was clicked: its position, else -1 */
    int replace_yes;             /* the answer to the dialog was yes */
    int asks;                    /* the entry whose install waits for that answer, else -1 */
    int at;                      /* the entry being installed */
    int replace, cd_set;
    CatalogueInstall result;
    char why[300];
    char installed_message[400]; /* what the last install did, or why not */
} CatalogueRun;

void catalogue_run_init(CatalogueRun *r, const char *player);
/* the index kept from the last fetch, checked again; nothing is asked of the network */
void catalogue_run_cached(CatalogueRun *r);
/* one frame's work: the fetch started when `shown` first is, what was asked started, what has ended taken. 1 when a mod was installed or the catalogue changed. */
int catalogue_run_step(CatalogueRun *r, int shown);
/* a mod is being installed: nothing else is done to the mods, nor is the game started */
int catalogue_run_installing(const CatalogueRun *r);
/* something runs (the tests wait for it) */
int catalogue_run_busy(const CatalogueRun *r);
void catalogue_run_quit(CatalogueRun *r);

#ifdef __cplusplus
}
#endif

#endif
