/* SPDX-License-Identifier: GPL-3.0-or-later */
/* RecompLauncher's Easy Setup step (`--setup-cd` with `--cd-from=PATH`): the CD (a folder, a disc or an .iso) checked and copied into the player's folder with no window, by the same
 * engine as the Manager's Setup (cd_install.h). It says what it does in lines on `out`, as RecompLauncher's `prepare` step reads them:
 *   progress <0-1> <text>            as it goes
 *   wrong-input game <reason>        the CD is not the PC Special Edition's (and nothing is copied); the exit code is not 0
 * and the reason of any other failure is the last line. It asks nothing and counts nothing: the first start and the usage question are the game's own, at its first start. */
#ifndef TNFS_SETUP_CD_H
#define TNFS_SETUP_CD_H

#include <stdio.h>

#include "game/sys/data_check.h"

enum { SETUP_CD_OK = 0, SETUP_CD_FAILED = 1, SETUP_CD_WRONG_INPUT = 2 };

/* Copies `source` to `dest` (the player's gamedata folder) against `files` (NULL: the PC SE's manifest, `count` ignored). Returns SETUP_CD_*. */
int setup_cd_run(const char *source, const char *dest, const DataFile *files, int count, FILE *out);

#endif
