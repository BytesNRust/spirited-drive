/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Spirited Drive Manager's window: the Play bar on top, the sidebar, and the page it chose (ImGui; main.c has the program around it). */
#ifndef TNFS_MANAGER_UI_H
#define TNFS_MANAGER_UI_H

#include "catalogue_run.h"
#include "detail.h"
#include "editions_model.h"
#include "installed.h"
#include "play.h"
#include "setup.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { PAGE_PLAY, PAGE_SETUP, PAGE_EDITIONS, PAGE_INSTALLED, PAGE_CATALOGUE, PAGE_SETTINGS, PAGE_COUNT } ManagerPage;

enum { MANAGER_EDITIONS = 64, MANAGER_MESSAGE = 160 };

typedef struct {
    ManagerPage page;
    const char *player_folder;   /* the game's player folder, "" when the system has none */
    const char *game;            /* the game's program, "" when none was found */
    PlayChoice choice;           /* what Play starts; the edition is "" or one of `editions` */
    PlayEdition editions[MANAGER_EDITIONS];
    int edition_count;
    int running;                 /* the game Play started has not ended */
    int game_asked;              /* set by a Choose the game button; the program opens the system's file dialog */
    char picked_game[PLAY_GAME_MAX]; /* what was picked there; "" when nothing new was */
    int play_asked;              /* set by Play's button; the program starts the game */
    int feedback_asked;          /* the Play page's Discussions link; the program opens it in the browser */
    int star_asked;              /* the Play page's star button; the program opens the project's page in the browser */
    int folder_asked;            /* Settings' button; the program opens the player folder */
    char message[MANAGER_MESSAGE]; /* what went wrong with the last run, "" when nothing did */
    char notice[MANAGER_MESSAGE];  /* why the chosen edition cannot be played, "" when it can */
    char noticed[EDITION_ID_MAX + 1]; /* the edition `notice` was made for */
    int notice_stale;              /* set when mods or editions changed, to have the notice made again */
    SDL_Texture *icon;           /* the Manager's icon, the Play page's header; NULL when it did not load */
    SDL_Texture *logo;           /* the game's logo, the picture frame's placeholder; NULL when it did not load */
    EditionsModel *model;        /* the Editions page's, read each time the page is opened */
    ManagerPage shown;           /* the page of the last frame */
    int data_given;              /* started with --data */
    SetupState setup;
    SetupData data;              /* read with `setup` while Setup is shown */
    int folder_wanted;           /* Setup's buttons: 1 + the folder of `data` the program opens, 0 none */            /* read at the start, after the game ends and when Setup is opened */
    int setup_asked;             /* Setup's Choose; the program starts the game, whose first-run wizard runs */
    int mode_chosen;             /* a mode radio was clicked: Setup's third step */

    InstalledRow rows[INSTALLED_MAX];
    SDL_Texture *cards[INSTALLED_MAX];  /* each row's card.png, NULL when it has none */
    int row_count;
    int rows_stale;                     /* set to have the rows read again */
    int installing;                     /* an install runs: nothing else is done to the mods, nor is the game started */
    int pick_asked;                     /* Install's button; the program opens the system's file dialog */
    char zip[INSTALL_PATH_MAX];         /* a zip to install: dropped on the window or picked; "" when none */
    char remove_id[MOD_INI_ID_MAX + 1]; /* the mod Remove was confirmed for, "" when none */
    char aside_id[MOD_INI_ID_MAX + 1];  /* the folder that cannot be read whose Remove was confirmed */
    char previous_id[MOD_INI_ID_MAX + 1]; /* the one Previous version was asked for */
    char installed_message[INSTALL_MESSAGE_MAX]; /* what the last of these did, or why not */
    char fresh_id[MOD_INI_ID_MAX + 1];  /* the mod just installed, offered to an edition while none uses it; "" when none */
    int add_asked;                      /* Add to edition was chosen: add_id goes to add_to */
    char add_id[MOD_INI_ID_MAX + 1];
    char add_to[EDITION_ID_MAX + 1];    /* "": a new edition */

    CatalogueRun *catalogue;
    /* what the catalogue says of each row, read with the rows */
    int row_update[INSTALLED_MAX];                 /* the entry that would update it, -1: none */
    const char *row_withdrawn[INSTALLED_MAX];      /* why it was withdrawn, NULL: it was not; the catalogue's string */
    int updates;                                   /* rows with an update, shown on the sidebar */
    char picked[MOD_INI_ID_MAX + 1];    /* the piece whose name was clicked, "" when none: the sheet's, while the page shown has it */
    DetailSheet detail;                 /* the panel beside the Editions and Mods pages */
    int detail_stale;                   /* set when mods or editions changed, to have the sheet read again */
    int cd_set;   /* a CD was found: entries that require it can be installed */
} Manager;

const char *manager_page_name(ManagerPage page);
const char *manager_game_state(const Manager *m);   /* Settings' line under the game's path: found and the version, or what to do */
#define MANAGER_PLAY_HELP "To add cars or tracks, install them on Mods, then switch them on in an edition on Editions."
/* what the Play button says */
#define MANAGER_PLAY_LABEL(m) ((m)->running ? "Running" : (m)->setup.installed ? "Play" : "Set up first")
#define MANAGER_MODS_NOTE "Mods are used in Restomod's editions; Stock and Restored load none."

/* what the Catalogue page says of an entry */
enum { CATALOGUE_ENTRY_INSTALL, CATALOGUE_ENTRY_INSTALLED, CATALOGUE_ENTRY_NEWER_GAME, CATALOGUE_ENTRY_CD, CATALOGUE_ENTRY_UPDATE };
int catalogue_entry_state(const Manager *m, const CatalogueEntry *e);

/* one frame's widgets, between NewFrame and Render, over the whole window. Their names (ui_probe.h): the sidebar's rows page_play, page_setup, page_editions,
 * page_installed, page_catalogue (TNFS_CATALOGUE_PAGE builds) and page_settings; the Play bar's mode_stock, mode_restored, mode_restomod, edition (its list: edition_original and edition_<id>)
 * play and, with no game, choose_game; Setup's setup_choose, setup_open_game, setup_open_data and setup_open_user; Settings' settings_choose_game; the Mods page's install and, per mod, remove_<id> (then remove_yes or remove_no), previous_<id> and update_<id> (the Catalogue page's too), use_<id> (Add to edition on the row of a mod no edition uses, then add_new or add_in_<edition>), and after an install add_to_edition (then add_new or add_in_<edition>), show_<id> (its name: the panel says it) and the Editions page's pick<row> (its row's name) */
void manager_ui_frame(Manager *m);

#ifdef __cplusplus
}
#endif

#endif
