// SPDX-License-Identifier: GPL-3.0-or-later
#include "launcher/setup_copy.h"

#include "game/sys/port_usage.h"

#include <stddef.h>

static void drop_job(SetupCopy *c)
{
    cd_install_free(c->job);
    c->job = NULL;
}

static void end(SetupCopy *c, FirstRunOutcome outcome, int seconds)
{
    first_run_flow_end(&c->flow, outcome, seconds);
    /* the Manager stays open and may start the game: its own session ends here, or the game would find the mark and count a crash (an
     * outcome other than done has ended it already) */
    if (outcome == FIRST_RUN_OUTCOME_DONE) port_usage_session_end();
    c->open = false;
}

void setup_copy_open(SetupCopy *c, void (*seen)(void))
{
    if (c->open || c->state == SETUP_COPY_DONE) return;
    first_run_flow_begin(&c->flow, seen);
    first_run_flow_shown(&c->flow);
    c->open = true;
}

void setup_copy_start(SetupCopy *c, const char *source, const char *dest, bool iso)
{
    if (!c->open || c->state == SETUP_COPY_RUNNING || c->state == SETUP_COPY_ASK_USAGE) return;
    drop_job(c);
    first_run_flow_source(&c->flow, iso);
    first_run_flow_pick(&c->flow);
    c->job = cd_install_start(source, dest, NULL, 0);
    c->state = c->job != NULL ? SETUP_COPY_RUNNING : SETUP_COPY_FAILED;
}

void setup_copy_poll(SetupCopy *c)
{
    if (c->state != SETUP_COPY_RUNNING) return;
    cd_install_snapshot(c->job, &c->snap);
    switch (c->snap.state) {
    case CD_INSTALL_CHECKING:
    case CD_INSTALL_COPYING: break;
    case CD_INSTALL_UNREADABLE:
        first_run_flow_unreadable_image(&c->flow);
        c->state = SETUP_COPY_REFUSED;
        break;
    case CD_INSTALL_UNEXPECTED:
        first_run_flow_rejected(&c->flow, &c->snap.check);
        c->state = SETUP_COPY_REFUSED;
        break;
    case CD_INSTALL_DONE:
        if (c->keep_profile) first_run_flow_profile(&c->flow, (Profile)c->profile);
        c->state = SETUP_COPY_ASK_USAGE;
        break;
    case CD_INSTALL_CANCELLED: c->state = SETUP_COPY_IDLE; break;
    case CD_INSTALL_FAILED: c->state = SETUP_COPY_FAILED; break;
    }
    if (c->state != SETUP_COPY_RUNNING && c->state != SETUP_COPY_REFUSED) drop_job(c);   // a refused copy may still be used as it is
}

void setup_copy_use_anyway(SetupCopy *c)
{
    if (c->state != SETUP_COPY_REFUSED || c->job == NULL || !cd_install_use_anyway(c->job)) return;
    first_run_flow_used_anyway(&c->flow);
    c->state = SETUP_COPY_RUNNING;
}

void setup_copy_cancel(SetupCopy *c)
{
    if (c->state == SETUP_COPY_RUNNING) cd_install_cancel(c->job);   // the next poll sees it stop
}

void setup_copy_usage(SetupCopy *c, int yes, void (*answered)(int yes), int seconds)
{
    if (c->state != SETUP_COPY_ASK_USAGE) return;
    first_run_flow_usage(&c->flow, yes, answered);
    end(c, FIRST_RUN_OUTCOME_DONE, seconds);
    c->state = SETUP_COPY_DONE;
}

void setup_copy_finish(SetupCopy *c, int seconds)
{
    if (c->state != SETUP_COPY_ASK_USAGE || !c->open) return;
    end(c, FIRST_RUN_OUTCOME_DONE, seconds);
    c->state = SETUP_COPY_DONE;
}

void setup_copy_close(SetupCopy *c, int seconds)
{
    drop_job(c);
    if (!c->open) return;
    if (c->state == SETUP_COPY_ASK_USAGE) {
        end(c, FIRST_RUN_OUTCOME_DONE, seconds);
        return;
    }
    first_run_flow_left(&c->flow);
    end(c, c->state == SETUP_COPY_FAILED ? FIRST_RUN_OUTCOME_COPY_FAILED : FIRST_RUN_OUTCOME_QUIT, seconds);
}
