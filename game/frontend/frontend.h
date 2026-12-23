/* Front end: boot screens and the menu loop (NFS_WIN.EXE 0043xxxx-0046xxxx). */
#ifndef TNFS_FRONTEND_H
#define TNFS_FRONTEND_H

/* 00524df0: the player's name (up to 8 characters), loaded
 * from config.dat (config_load). */
extern char frontend_player_name[42];

/* show_screen modes, the second argument of 00466f68. */
enum {
    SCREEN_WAIT = 0,     /* fade in, wait 5 s (3 s with music) or a key, fade out */
    SCREEN_HOLD = 1,     /* fade in and return; the caller decides when to leave */
    SCREEN_INSTANT = 3   /* draw without clearing or fading */
};

/* 00466f68: shows an art QFS ("!pal" + "bgnd"). Returns 1 if a key skipped it. */
int show_screen(const char *name, int mode, int music);

void frontend_run(void);       /* 004373c4 */

/* port: a --drive that keeps its settings (TNFS_DRIVE_SAVE): the window closed saves config.dat, as closing a game started from the menus does. */
void frontend_keep_on_close(void);

#endif
