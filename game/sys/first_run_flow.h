/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A first start's counting, without its windows: the game's wizard (game/platform/sdl3/first_run_sdl3.c) and the Manager's Setup both call this, so the
 * same steps give the same events. The order is: begin, shown, source, then per copy offered pick and what was wrong with it, profile, usage, end. */
#ifndef TNFS_FIRST_RUN_FLOW_H
#define TNFS_FIRST_RUN_FLOW_H

#include "core/update/usage.h"
#include "game/sys/data_check.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_stats.h"

typedef enum { FIRST_RUN_OUTCOME_DONE, FIRST_RUN_OUTCOME_COPY_FAILED, FIRST_RUN_OUTCOME_QUIT } FirstRunOutcome;

typedef struct {
    void (*seen)(void);    /* NULL: this run counts nothing by itself (a tool) */
    StatsEvent refused;    /* why the last copy offered was not taken */
    int picks;
    UsageWizard told;      /* the "wizard" event */
} FirstRunFlow;

void first_run_flow_begin(FirstRunFlow *f, void (*seen)(void));
void first_run_flow_shown(FirstRunFlow *f);                  /* the player has seen the first window, which says what is counted */
void first_run_flow_source(FirstRunFlow *f, int iso);        /* 1 an ISO image, 0 a CD or folder */
void first_run_flow_pick(FirstRunFlow *f);                   /* a copy chosen */
void first_run_flow_left(FirstRunFlow *f);                   /* the start box or the chooser closed: counted only when no copy was offered */
void first_run_flow_unreadable_image(FirstRunFlow *f);
void first_run_flow_rejected(FirstRunFlow *f, const DataCheck *c);
void first_run_flow_used_anyway(FirstRunFlow *f);
void first_run_flow_profile(FirstRunFlow *f, Profile p);     /* chosen: kept in port.cfg */
void first_run_flow_usage(FirstRunFlow *f, int yes, void (*answered)(int yes));   /* the usage data question's answer */
void first_run_flow_end(FirstRunFlow *f, FirstRunOutcome outcome, int seconds);

#endif
