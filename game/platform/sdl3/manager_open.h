/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TNFS_MANAGER_OPEN_H
#define TNFS_MANAGER_OPEN_H

/* Starts the package's Manager with the game's --user (NULL: none) and --managed-updates. 1 it is open: the game's run ends. 0 there is no Manager, the
 * run is headless, or the Manager ended with an error at once (no window): the game goes on as without one. With --managed-updates, or in an AppImage, it returns
 * only when the Manager has ended. */
int manager_open(const char *user, int managed_updates, int first_play);
/* `first_play`: --first-play, the first opening after a copy of the CD was made with no assistant (RecompLauncher's Easy Setup): the Manager's own welcome and the usage question. */

#endif
