/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Setup's copy of the CD as a first start: the engine (cd_install.h) with the counting the game's own wizard does (game/sys/first_run_flow.h), so a
 * player who installs through the Manager is counted like one who installs through the game. No window: the page draws `state` and `snap`. */
#ifndef TNFS_MANAGER_SETUP_COPY_H
#define TNFS_MANAGER_SETUP_COPY_H

#ifdef __cplusplus
extern "C" {   /* game headers: C */
#endif
#include "game/sys/first_run_flow.h"
#ifdef __cplusplus
}
#endif
#include "launcher/cd_install.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SETUP_COPY_IDLE,        /* nothing chosen yet, or the copy was cancelled */
    SETUP_COPY_RUNNING,     /* checking or copying */
    SETUP_COPY_REFUSED,     /* not taken: snap.state says whether unreadable or unexpected; another may be chosen */
    SETUP_COPY_FAILED,      /* snap.error */
    SETUP_COPY_ASK_USAGE,   /* copied: the usage data question is next */
    SETUP_COPY_DONE
} SetupCopyState;

typedef struct {
    FirstRunFlow flow;
    CdInstall *job;
    CdInstallSnapshot snap;
    SetupCopyState state;
    bool open;   /* a first start is being counted */
    bool keep_profile;   /* a new install: `profile` is saved in port.cfg once the copy is made, so the game's own icon starts in the Manager's mode */
    int profile;         /* a Profile (game/sys/port_profile.h) */
} SetupCopy;

/* The player sees Setup with nothing installed. Repeated calls count once. `seen` as in first_run_flow_begin. `c` starts zeroed. */
void setup_copy_open(SetupCopy *c, void (*seen)(void));
/* The CD's files chosen (`iso`: an image): checks them and copies to `dest`. */
void setup_copy_start(SetupCopy *c, const char *source, const char *dest, bool iso);
/* Once a frame while RUNNING. */
void setup_copy_poll(SetupCopy *c);
void setup_copy_use_anyway(SetupCopy *c);
void setup_copy_cancel(SetupCopy *c);
/* The usage data question's answer, from SETUP_COPY_ASK_USAGE. */
void setup_copy_usage(SetupCopy *c, int yes, void (*answered)(int yes), int seconds);
/* From SETUP_COPY_ASK_USAGE on an install that is not asked (it has settings already): done. */
void setup_copy_finish(SetupCopy *c, int seconds);
/* The Manager closes: the first start ends however far it got, and what runs is stopped. */
void setup_copy_close(SetupCopy *c, int seconds);

#ifdef __cplusplus
}
#endif

#endif
