/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The folder the player picks for their data at the first install (the assistant's CHANGE): where the data really goes, what the Manager had written goes along,
 * and location.cfg names it (game/sys/data_folder.h). Nothing else is moved: there is nothing else yet. */
#ifndef TNFS_MANAGER_DATA_CHOICE_H
#define TNFS_MANAGER_DATA_CHOICE_H

#include <stddef.h>

/* `base` is where location.cfg lives, `current` the data folder now, `program` the Manager's own folder (NULL: none), `picked` the folder chosen. An empty folder
 * and one with the game's data are taken as they are; one with other files gets "Spirited Drive" inside. 1 with `target` (the new data folder, with its
 * separator), or 0 with `why`: inside the current folder or the program's, or not writable. */
int data_choice_apply(const char *base, const char *current, const char *program, const char *picked, char *target, size_t target_cap, char *why, size_t why_cap);

#endif
