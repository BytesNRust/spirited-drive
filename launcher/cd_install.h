/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's Setup: the CD's files (a folder, a disc or an .iso) checked and copied into the player's own folder on a thread of its own, with no window: the
 * page draws the snapshot. The same check and copy as the game's first-run wizard (game/sys/data_check.h, data_copy.h). One job at a time. */
#ifndef TNFS_CD_INSTALL_H
#define TNFS_CD_INSTALL_H

#include <stdbool.h>
#include <stdint.h>

#include "game/sys/data_check.h"

typedef enum {
    CD_INSTALL_CHECKING,     /* the files are being compared */
    CD_INSTALL_UNREADABLE,   /* an .iso that is not a CD image: `error` says why */
    CD_INSTALL_UNEXPECTED,   /* not the expected files: `check` says how; data_can_use_anyway(&check) says whether cd_install_use_anyway may follow */
    CD_INSTALL_COPYING,
    CD_INSTALL_DONE,
    CD_INSTALL_CANCELLED,
    CD_INSTALL_FAILED        /* `error` says what failed; nothing was kept */
} CdInstallState;

typedef struct {
    CdInstallState state;
    bool iso;                 /* the source is an image */
    int64_t done, total;      /* bytes copied, of all; total 0 until the copy starts */
    char file[256];           /* the file copied last */
    DataCheck check;          /* from CD_INSTALL_CHECKING's end on */
    char error[1400];
} CdInstallSnapshot;

typedef struct CdInstall CdInstall;

/* Starts the check of `source` against the manifest `files` (NULL: the PC SE's) and, when it is whole, the copy to `dest`. NULL when no thread could be started. */
CdInstall *cd_install_start(const char *source, const char *dest, const DataFile *files, int count);
/* From CD_INSTALL_UNEXPECTED only, and when data_can_use_anyway: copies it as it is and marks the copy accepted. 1 when the copy started. */
int cd_install_use_anyway(CdInstall *job);
void cd_install_snapshot(CdInstall *job, CdInstallSnapshot *out);
void cd_install_cancel(CdInstall *job);   /* returns at once; the state becomes CD_INSTALL_CANCELLED */
void cd_install_free(CdInstall *job);     /* cancels what still runs and waits for it; NULL is fine */
/* Whether `dest` holds a copy the game starts with. */
bool cd_install_installed(const char *dest);

#endif
