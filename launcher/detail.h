/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's detail sheet, without its drawing: what the panel beside the Editions and Installed pages says of one car, track or tweak, and
 * its picture. The game's own cars and tracks have the card of the player's CD (Control Central's art), a mod its card.png. Reading it reads files:
 * only when the piece picked, the mods or the editions change. */
#ifndef TNFS_MANAGER_DETAIL_H
#define TNFS_MANAGER_DETAIL_H

#include <SDL3/SDL.h>

#include "formats/mod_ini.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char id[MOD_INI_ID_MAX + 1];   /* "" when there is no piece to show */
    char name[MOD_INI_NAME_MAX + 1];
    char by[MOD_INI_AUTHOR_MAX + MOD_INI_VERSION_MAX + 16]; /* "v1.2 - by Ann", or whose the game's piece is */
    char description[MOD_INI_DESCRIPTION_MAX + 1];
    int used;                      /* the editions that have it: the player's, and for the game's piece the standard one */
    int card_w, card_h;
    SDL_Texture *card;             /* NULL when it has no picture */
} DetailSheet;

/* the sheet of `id`: the game's piece, a mod installed or removed with a backup, else one not installed. `cd` is the CD's folder, "" when
 * there is none; `player` the player folder. The picture before it is destroyed */
void detail_load(DetailSheet *d, const char *id, const char *player, const char *cd);
void detail_clear(DetailSheet *d);

#ifdef __cplusplus
}
#endif

#endif
