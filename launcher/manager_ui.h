/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Spirited Drive Manager's window: the Play bar on top, the sidebar, and the page it chose (ImGui; main.c has the program around it). */
#ifndef TNFS_MANAGER_UI_H
#define TNFS_MANAGER_UI_H

#include "editions_model.h"
#include "play.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { PAGE_PLAY, PAGE_EDITIONS, PAGE_INSTALLED, PAGE_SETTINGS, PAGE_COUNT } ManagerPage;

enum { MANAGER_EDITIONS = 64, MANAGER_MESSAGE = 160 };

typedef struct {
    ManagerPage page;
    const char *player_folder;   /* the game's player folder, "" when the system has none */
    const char *game;            /* the game's program, "" when none was found */
    PlayChoice choice;           /* what Play starts; the edition is "" or one of `editions` */
    PlayEdition editions[MANAGER_EDITIONS];
    int edition_count;
    int running;                 /* the game Play started has not ended */
    int play_asked;              /* set by Play's button; the program starts the game */
    char message[MANAGER_MESSAGE]; /* what went wrong with the last run, "" when nothing did */
    EditionsModel *model;        /* the Editions page's, read each time the page is opened */
    ManagerPage shown;           /* the page of the last frame */
} Manager;

const char *manager_page_name(ManagerPage page);

/* one frame's widgets, between NewFrame and Render, over the whole window. Their names (ui_probe.h): the sidebar's rows page_play, page_editions,
 * page_installed and page_settings; the Play bar's mode_stock, mode_restored, mode_restomod, edition (its list: edition_original and edition_<id>)
 * and play */
void manager_ui_frame(Manager *m);

#ifdef __cplusplus
}
#endif

#endif
