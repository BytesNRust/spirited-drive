/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Spirited Drive Manager's window: the art and the header, the text menu at the left, and the page it chose (ImGui; main.c has the program around it). */
#ifndef TNFS_MANAGER_UI_H
#define TNFS_MANAGER_UI_H

#include "game/sys/data_folder.h"
#include "game/sys/appimage_menu.h"
#include "setup_copy.h"
#include "catalogue_run.h"
#include "detail.h"
#include "editions_model.h"
#include "tournaments_model.h"
#include "installed.h"
#include "play.h"
#include "setup.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { PAGE_PLAY, PAGE_SETUP, PAGE_EDITIONS, PAGE_TOURNAMENTS, PAGE_INSTALLED, PAGE_CATALOGUE, PAGE_COUNT } ManagerPage;

enum { MANAGER_EDITIONS = 64, MANAGER_MESSAGE = 160 };

enum { RELOCATE_NONE, RELOCATE_ASK_MOVE, RELOCATE_ASK_USE, RELOCATE_RUNNING };

typedef struct {
    ManagerPage page;
    const char *player_folder;   /* the game's player folder, "" when the system has none */
    const char *data_missing;    /* the data folder that is not there (a drive unplugged), "" otherwise: SETUP says so */
    const char *game;            /* the game's program, "" when none was found */
    PlayChoice choice;           /* what Play starts; the edition is "" or one of `editions` */
    PlayEdition editions[MANAGER_EDITIONS];
    int edition_count;
    int running;                 /* the game Play started has not ended */
    int game_asked;              /* set by a Choose the game button; the program opens the system's file dialog */
    char picked_game[PLAY_GAME_MAX]; /* what was picked there; "" when nothing new was */
    int play_asked;              /* set by Play's button; the program starts the game */
    int report_asked;            /* the status block's links: a new Issue, the Discussions and the project's page, each opened in the browser */
    int feedback_asked;
    int star_asked;
    int folder_asked;            /* Setup's PLAYER DATA, OPEN; the program opens the player folder */
    char message[MANAGER_MESSAGE]; /* what went wrong with the last run, "" when nothing did */
    char notice[MANAGER_MESSAGE];  /* why the chosen edition cannot be played, "" when it can */
    char noticed[EDITION_ID_MAX + 1]; /* the edition `notice` was made for */
    int notice_stale;              /* set when mods or editions changed, to have the notice made again */
    SDL_Texture *background;     /* the art behind every page, header band included; NULL when it did not load */
    TournamentsModel *tournaments;   /* the Tournaments page's, the same */
    EditionsModel *model;        /* the Editions page's, read each time the page is opened */
    ManagerPage shown;           /* the page of the last frame */
    int data_given;              /* started with --data */
    SetupState setup;
    SetupData data;              /* read with `setup` while Setup is shown */
    int folder_wanted;           /* Setup's buttons: 1 + the folder of `data` the program opens, 0 none */            /* read at the start, after the game ends and when Setup is opened */
    SetupCopy copy;              /* Setup's copy of the CD, a first start */
    AppImageMenuResult menu;     /* an AppImage's applications-menu entries; NONE or INTEGRATED: Setup says nothing of them */
    int usage_on;                /* Setup's USAGE DATA: 1 shared, 0 not, -1 to be read again */
    int usage_can_turn_on;       /* the update check is on: without it nothing is shared, so TURN ON is shaded */
    int usage_asked;             /* Setup's TURN ON or TURN OFF; the program keeps the answer */
    int menu_asked;              /* Setup's ADD or REMOVE; the program switches them */
    int pick_cd_asked;           /* Setup's Choose: 1 the CD's folder, 2 an image; the program opens the system's dialog */
    char cd_source[INSTALL_PATH_MAX];   /* the folder or image chosen (or dropped), "" when none */
    int first_welcome;           /* the first opening after RecompLauncher's Easy Setup (--first-play): its own welcome, then the usage question; 0 once NEXT is pressed */
    int managed;                 /* --managed-updates: a launcher keeps this copy up to date */
    int launcher;                /* RecompLauncher keeps the player's files (RECOMPLAUNCHER=1, --managed-updates, or the recompdata folder beside the Manager): Setup says so and they are not moved from here */
    int assist_step;             /* the first-start assistant: 0 the welcome, 1 the CD, 2 where the data goes; then the copy */
    int assist_install;          /* its INSTALL: the program starts the copy */
    char free_space[32];         /* "12.3 GB free" on the data folder's drive, read when step 2 opens; "" when unknown */
    int free_stale;              /* set to have it read again */
    const char *data_base;       /* where location.cfg is; "" when the folder was named (--user) and so is not the player's to move */
    int data_pick_asked;         /* step 2's CHANGE; the program opens the system's folder dialog */
    char data_picked[INSTALL_PATH_MAX]; /* the folder picked there, "" when none */
    int relocate;                /* Setup's CHANGE: RELOCATE_*, what is asked or done about the folder picked */
    int relocate_answer;         /* 1: MOVE or USE IT, 2: CANCEL (the question's buttons and the progress screen's) */
    int relocate_fresh;          /* the question has just come up: CANCEL takes the focus */
    char relocate_target[INSTALL_PATH_MAX];
    DataMoveProgress relocate_progress;
    int use_anyway_asked, cancel_asked, usage_answer;   /* Setup's and the progress screen's buttons; usage_answer 1 yes, 2 no */
    int focus_play;              /* the next frame focuses PLAY: a first start's question has just been answered */
    SDL_Texture *gauge;          /* the progress screen's art */
    int mode_chosen;             /* a mode radio was clicked: Setup's third step */
    int quit_asked;              /* the menu's EXIT */
    int mode_kept;               /* the mode port.cfg holds (the game's own store): a pick that differs is written, while the game does not run */
    char edition_kept[48];       /* the same for the edition (restomod.cfg's) */
    int launched;                /* the game has just started: the window closes (a scripted run says so and stays) */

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
    int updates;                                   /* rows with an update, shown in the menu */
    char picked[MOD_INI_ID_MAX + 1];    /* the piece whose name was clicked, "" when none: the sheet's, while the page shown has it */
    DetailSheet detail;                 /* the panel beside the Editions and Mods pages */
    int detail_stale;                   /* set when mods or editions changed, to have the sheet read again */
    int cd_set;   /* a CD was found: entries that require it can be installed */
} Manager;

/* why the last copy of the CD was not taken or failed, "" when neither */
void manager_copy_why(const SetupCopy *c, char *out, size_t cap);
const char *manager_page_name(ManagerPage page);
/* the Play page as drawn last: 2 while the profile and what it is sit side by side, 1 when the window is too narrow and the explanation goes under the profile */
int manager_play_columns(void);
/* for a scripted run: where the Drive page's boxes and DRIVE's letters ended, and the edition's name as shown */
void manager_play_print(void);
float manager_menu_factor(void);   /* the menu's width as a share of its design: 1, down to 0.8 in the smallest window */
/* for a scripted run: the menu's column width, where its longest name ends, EXIT's bottom and the status block's top */
void manager_menu_print(void);
/* where the Play page's status box starts (pixels in the window): the menu's shade stops there */
float manager_footer_top(void);
const char *manager_game_state(const Manager *m);   /* Setup's line for the game program: found and the version, or what to do */
const char *manager_menu_state(const Manager *m);     /* Setup's word for the applications-menu entries, NULL when it says nothing */
#define MANAGER_MODS_NOTE "Mods are used in Restomod's editions; Stock and Restored load none."

/* the line that heads what the chosen profile is (manager_play_page.cpp) */
const char *manager_profile_about(const Manager *m);

/* the status block's values: CD data, game version, profile and edition; a missing one is a dash */
enum { MANAGER_STATUS_VALUES = 4 };
void manager_status_values(const Manager *m, const char *value[MANAGER_STATUS_VALUES]);

/* what the Catalogue page says of an entry */
enum { CATALOGUE_ENTRY_INSTALL, CATALOGUE_ENTRY_INSTALLED, CATALOGUE_ENTRY_NEWER_GAME, CATALOGUE_ENTRY_CD, CATALOGUE_ENTRY_UPDATE };
int catalogue_entry_state(const Manager *m, const CatalogueEntry *e);

/* one frame's widgets, between NewFrame and Render, over the whole window. Their names (ui_probe.h): the menu's rows page_play, page_setup, page_editions,
 * page_installed, page_catalogue (TNFS_CATALOGUE_PAGE builds); the Play page's and the status block's (manager_play_page.h);
 * the first-start assistant's assist_back, assist_next and assist_change (shaded when --user named the folder); Setup's setup_choose (then setup_choose_folder, setup_choose_iso or setup_choose_cancel), setup_choose_game, setup_open_game, setup_use_anyway, setup_usage_yes, setup_usage_no, setup_open_user, setup_change_user and setup_usage (the USAGE DATA row's TURN ON or TURN OFF) (move_yes and move_no after a folder is picked there); the progress screen's gauge_cancel; the Mods page's install and, per mod, remove_<id> (then remove_yes or remove_no), previous_<id> and update_<id> (the Catalogue page's too), use_<id> (Add to edition on the row of a mod no edition uses, then add_new or add_in_<edition>), and after an install add_to_edition (then add_new or add_in_<edition>), show_<id> (its name: the panel says it) and the Editions page's pick<row> (its row's name) */
void manager_ui_frame(Manager *m);

#ifdef __cplusplus
}
#endif

#endif
