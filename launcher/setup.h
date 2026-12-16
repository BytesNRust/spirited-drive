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

/* `player` is the game's player folder (platform_set_user_dir has it); `data_given`: the data came with --data, so there is nothing to set up;
 * `mode_chosen`: a mode was picked in this window */
void setup_state(const char *player, int data_given, int mode_chosen, SetupState *s);

#ifdef __cplusplus
}
#endif

#endif
