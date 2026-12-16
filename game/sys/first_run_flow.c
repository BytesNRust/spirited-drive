// SPDX-License-Identifier: GPL-3.0-or-later
#include "first_run_flow.h"

#include "game/sys/port_log.h"
#include "game/sys/port_settings.h"
#include "game/sys/port_usage.h"

#include <stddef.h>

/* port (anonymous counters): a drop-out, counted once per install and only by a run that counts */
static void dropped_out(const FirstRunFlow *f, StatsEvent e)
{
    if (f->seen != NULL) port_stats_event(e);
}

void first_run_flow_begin(FirstRunFlow *f, void (*seen)(void))
{
    *f = (FirstRunFlow){ .seen = seen, .refused = STATS_EVENT_COUNT };
    port_usage_where("wizard", NULL, NULL);   /* an install that shares already and runs the wizard again */
}

void first_run_flow_shown(FirstRunFlow *f)
{
    if (f->seen != NULL) f->seen();
}

void first_run_flow_source(FirstRunFlow *f, int iso) { f->told.source = iso ? "iso" : "folder"; }

void first_run_flow_pick(FirstRunFlow *f) { f->told.retries = f->picks++; }

void first_run_flow_left(FirstRunFlow *f)
{
    if (f->picks == 0) dropped_out(f, STATS_WIZARD_LEFT);
}

void first_run_flow_unreadable_image(FirstRunFlow *f) { f->refused = STATS_WIZARD_REJECTED_IMAGE; }

void first_run_flow_rejected(FirstRunFlow *f, const DataCheck *c)
{
    switch (data_reject_kind(c)) {
    case DATA_REJECT_EXE: f->refused = STATS_WIZARD_REJECTED_EXE; break;
    case DATA_REJECT_DIFFERENT: f->refused = STATS_WIZARD_REJECTED_DIFFERENT; break;
    default: f->refused = STATS_WIZARD_REJECTED_MISSING; break;
    }
}

void first_run_flow_used_anyway(FirstRunFlow *f) { f->told.use_anyway = 1; }

void first_run_flow_profile(FirstRunFlow *f, Profile p)
{
    if (!port_profile_select(p)) port_log("first_run: could not keep the profile %s\n", port_profile_key(p));
    f->told.mode = port_profile_key(p);
}

void first_run_flow_usage(FirstRunFlow *f, int yes, void (*answered)(int yes))
{
    (void)f;
    port_usage_set_enabled(yes);
    if (yes) port_usage_start();   /* the session's mark, from here on */
    if (answered != NULL) answered(yes);
}

/* the "wizard" event (kept only with consent: until the question is answered what it tells is in memory alone), and a wizard given up is a good end
 * of its session. A refused copy counts only when the run ends with none: a later pick or "Use anyway" that worked counts nothing. */
void first_run_flow_end(FirstRunFlow *f, FirstRunOutcome outcome, int seconds)
{
    static const char *const RESULTS[] = { "done", "copy_failed", "quit" };
    if (outcome == FIRST_RUN_OUTCOME_QUIT && f->refused != STATS_EVENT_COUNT) dropped_out(f, f->refused);
    f->told.result = RESULTS[outcome];
    f->told.seconds = seconds;
    port_usage_wizard(&f->told);
    if (outcome != FIRST_RUN_OUTCOME_DONE) port_usage_session_end();
}
