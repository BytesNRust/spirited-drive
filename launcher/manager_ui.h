/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Spirited Drive Manager's window: the Play bar on top, the sidebar, and the page it chose (ImGui; main.c has the program around it). */
#ifndef TNFS_MANAGER_UI_H
#define TNFS_MANAGER_UI_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { PAGE_PLAY, PAGE_EDITIONS, PAGE_INSTALLED, PAGE_SETTINGS, PAGE_COUNT } ManagerPage;

typedef struct {
    ManagerPage page;
    const char *player_folder;   /* the game's player folder, "" when the system has none */
    const char *game;            /* the game's program, "" when none was found */
} Manager;

const char *manager_page_name(ManagerPage page);

/* one frame's widgets, between NewFrame and Render, over the whole window; the sidebar's rows are named page_play, page_editions, page_installed and page_settings (ui_probe.h) */
void manager_ui_frame(Manager *m);

#ifdef __cplusplus
}
#endif

#endif
