/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: when the game opens Spirited Drive Manager instead of starting: the start as a player's icon gives it, with no CD data or an NFS_WIN.EXE it cannot use
 * (or with --manager). No SDL here: game/platform/sdl3/manager_open_sdl3.c starts it. */
#ifndef TNFS_MANAGER_START_H
#define TNFS_MANAGER_START_H

#include <stddef.h>

/* 1: nothing but --user DIR and --managed-updates on the command line (what a launcher or a package adds to an icon's start). Any other start is a
 * script's or a tool's, which wants the game and its exit code. */
int manager_start_normal(int argc, char *const *argv);

/* The Manager's program of the package the game is in, `base` the folder of the game's own data (the bundle's Resources on macOS, with a separator at
 * its end). 1 found, in `out`. */
int manager_start_find(const char *base, int (*is_file)(const char *path, void *ctx), void *ctx, char *out, size_t cap);

/* 1: `mode` (the environment's RECOMPLAUNCHER_MODE, a launcher's way to say how it runs the program) is "bigpicture": a TV or a Deck, so the game and the Manager
 * start full screen. Any other text or none decides nothing. */
int big_picture_requested(const char *mode);

#endif
