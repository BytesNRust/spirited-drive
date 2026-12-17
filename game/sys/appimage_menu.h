// SPDX-License-Identifier: GPL-3.0-or-later
/* port: the applications-menu entries an AppImage with Spirited Drive Manager makes for itself at start, one for the
 * game and one for the Manager, under the player's data folder. No SDL. */
#ifndef TNFS_GAME_SYS_APPIMAGE_MENU_H
#define TNFS_GAME_SYS_APPIMAGE_MENU_H

typedef struct {
    const char *appimage;    /* $APPIMAGE: the file the player runs */
    const char *appdir;      /* $APPDIR: where it is mounted */
    const char *data_home;   /* $XDG_DATA_HOME, else $HOME/.local/share */
} AppImageMenu;

typedef enum {
    APPIMAGE_MENU_NONE,         /* not an AppImage, or one with no Manager: nothing is touched */
    APPIMAGE_MENU_PRESENT,      /* both entries are there and name this AppImage */
    APPIMAGE_MENU_INTEGRATED,   /* another tool (Gear Lever, AppImageLauncher) has an entry for it: ours are gone */
    APPIMAGE_MENU_OFF,          /* the player removed them */
    APPIMAGE_MENU_FAILED        /* a file could not be written */
} AppImageMenuResult;

/* Makes the entries, or rewrites them when the AppImage has moved. */
AppImageMenuResult appimage_menu_sync(const AppImageMenu *menu);
/* The Setup switch: off removes the entries and keeps them removed; on makes them again. */
AppImageMenuResult appimage_menu_set(const AppImageMenu *menu, int on);
/* The program's own start: appimage_menu_sync with what the environment says. Nothing is made when a launcher runs the program (`managed`: --managed-updates,
 * or RECOMPLAUNCHER=1 in the environment): the launcher has its own entries. */
AppImageMenuResult appimage_menu_start(int managed);
/* The Manager's switch: appimage_menu_set with what the environment says. */
AppImageMenuResult appimage_menu_switch(int on);

#endif
