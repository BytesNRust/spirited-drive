/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The folder the player picks for their data at the first install (the assistant's CHANGE). The mover (game/sys/data_folder.h) checks the place and takes the whole
 * data folder there; a folder that already holds the game's data is only pointed to. */
#ifndef TNFS_MANAGER_DATA_CHOICE_H
#define TNFS_MANAGER_DATA_CHOICE_H

#include <stddef.h>

/* `base` is where location.cfg lives, `current` the data folder now, `program` the Manager's own folder (NULL: none), `picked` the folder chosen. 1 with `target`
 * (the data folder, with its separator) and the Manager's hold moved to it, or 0 with `why` and nothing changed. */
int data_choice_apply(const char *base, const char *current, const char *program, const char *picked, char *target, size_t target_cap, char *why, size_t why_cap);

#endif
