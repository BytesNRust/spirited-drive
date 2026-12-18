/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Setup tab's four steps, read from the files: nothing is remembered apart from them, so the tab is right on any start. */
#ifndef TNFS_MANAGER_SETUP_H
#define TNFS_MANAGER_SETUP_H

#ifdef __cplusplus
extern "C" {
#endif

enum { SETUP_STEPS = 4 };

typedef struct {
    int installed;           /* the game finds its data: its first-run wizard would not run */
    int done[SETUP_STEPS];   /* the CD given, its copy whole, a mode chosen, the game started; a step waits while the one before is not done */
} SetupState;

/* once installed: the folders the game lives in, and how much room the two that are the player's to remove take */
enum { SETUP_FOLDER_GAME, SETUP_FOLDER_DATA, SETUP_FOLDER_USER, SETUP_FOLDERS };

typedef struct {
    char folder[SETUP_FOLDERS][1200];   /* "" when there is none */
    char total[24];                     /* "1.4 GB": everything in the player folder, the copy of the CD too; "" when there is no player folder */
    char size[SETUP_FOLDERS][24];       /* "1.2 GB"; "" for the game's and for data given with --data, which we did not copy */
} SetupData;

/* `game` is the game's program ("" when none), `player` its player folder, `given` the --data folder (NULL when the game's data is the one it
 * finds). Reads the whole folders: not for each frame */
void setup_data(const char *game, const char *player, const char *given, SetupData *d);

/* `player` is the game's player folder (platform_set_user_dir has it); `data_given`: the data came with --data, so there is nothing to set up;
 * `mode_chosen`: a mode was picked in this window */
void setup_state(const char *player, int data_given, int mode_chosen, SetupState *s);

#ifdef __cplusplus
}
#endif

#endif
