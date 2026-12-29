/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's Editions page without its drawing: the editions there are (the standard one first), the one shown, its Cars | Tracks |
 * Tweaks | Tournaments rows (game/sys/content_rows.h, the CONTENT screen's) and what the page's buttons do. Every change is saved at once
 * (game/sys/edition_store.h); one that would leave an edition without a car or a track is refused. Nothing here changes which edition
 * the game plays, except that deleting that one goes back to the standard edition. */
#ifndef TNFS_EDITIONS_MODEL_H
#define TNFS_EDITIONS_MODEL_H

#include "game/sys/content_rows.h"
#include "game/sys/mod_export.h"
#include "game/sys/mod_store.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { EDITIONS_MAX = 64, EDITIONS_MODS_MAX = 128, EDITIONS_WHY_MAX = 160, EDITIONS_TOURNAMENTS_MAX = 64 };

typedef struct {
    char id[EDITION_ID_MAX + 1];   /* "" for the standard edition */
    char name[EDITION_NAME_MAX + 16];
} EditionEntry;

typedef struct {
    EditionEntry list[EDITIONS_MAX];
    int count, selected, tab;
    int revision;               /* grows each time the list is read or an edition saved, so whoever lists the editions elsewhere reads them again */
    Edition edition;            /* the one shown, unless it is the standard one */
    ContentRows rows;
    char why[EDITIONS_WHY_MAX]; /* why the last action was refused; "" when it was not */
    /* what the rows are made from, read by editions_model_load */
    ModStoreEntry entries[EDITIONS_MODS_MAX];
    ModInfo installed[EDITIONS_MODS_MAX], removed[EDITIONS_MODS_MAX];
    int backups[EDITIONS_MODS_MAX];
    ContentTournament tournaments[EDITIONS_TOURNAMENTS_MAX];
    ContentMods mods;
    char made[MOD_EXPORT_PATH]; /* the zip the last Make a mod wrote, under the player folder; "" when it did not */
    int open_tab;   /* 1 + the tab the page is to open next (after an add), 0 none: its tab bar keeps its own otherwise */
} EditionsModel;

/* the editions and the mods of the player folder read (again); the edition shown is kept when it is still there */
void editions_model_load(EditionsModel *m);
void editions_model_select(EditionsModel *m, int index);
void editions_model_tab(EditionsModel *m, int tab);   /* a CONTENT_* tab */

/* each returns 1 when done, 0 with `why` set; the new or copied edition is the one shown after */
int editions_model_new(EditionsModel *m);
int editions_model_duplicate(EditionsModel *m);
int editions_model_rename(EditionsModel *m, const char *name);
int editions_model_delete(EditionsModel *m);
/* port (BYTES-685): the edition shown made into a mod (mod_export) of this id, version and author ("": none), its zip's path in `made` */
int editions_model_export(EditionsModel *m, const char *id, const char *version, const char *author);
/* row `row` of the tab switched, the All row taken, row `row` moved up (`step` -1) or down (1) */
int editions_model_switch(EditionsModel *m, int row);
int editions_model_switch_all(EditionsModel *m);
int editions_model_move(EditionsModel *m, int row, int step);
/* the mod `mod_id` switched on in the edition `edition_id` ("": a new one), which is the one shown after, on the mod's tab; one that has it
 * already is left as it is */
int editions_model_add(EditionsModel *m, const char *edition_id, const char *mod_id);

#ifdef __cplusplus
}
#endif

#endif
