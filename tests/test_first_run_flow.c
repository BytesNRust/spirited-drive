/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The first start's counting (game/sys/first_run_flow.h), shared by the game's wizard and the Manager's Setup: which events go out, in which order, for
 * each way a first start can end. The counters and the usage data are stand-ins that write down what they were told. */
#include "game/sys/data_check.h"
#include "game/sys/first_run_flow.h"
#include "game/sys/port_log.h"
#include "game/sys/port_settings.h"
#include "game/sys/port_usage.h"
#include <stdio.h>
#include <string.h>

static char told[1024];

static void note(const char *text) { strncat(told, text, sizeof told - strlen(told) - 1); }

void port_log(const char *format, ...) { (void)format; }
void port_stats_event(StatsEvent e)
{
    char t[32];
    snprintf(t, sizeof t, "event %d;", (int)e);
    note(t);
}
void port_usage_where(const char *where, const char *track, const char *mode) { (void)track, (void)mode, note("where "), note(where), note(";"); }
void port_usage_set_enabled(int on) { note(on ? "usage on;" : "usage off;"); }
void port_usage_start(void) { note("usage start;"); }
void port_usage_session_end(void) { note("session end;"); }
void port_usage_wizard(const UsageWizard *w)
{
    char t[200];
    snprintf(t, sizeof t, "wizard %s %s %s r%d a%d s%d;", w->source != NULL ? w->source : "-", w->result, w->mode != NULL ? w->mode : "-", w->retries, w->use_anyway, w->seconds);
    note(t);
}
bool port_profile_select(int p)
{
    char t[32];
    snprintf(t, sizeof t, "profile %d;", p);
    note(t);
    return true;
}
const char *port_profile_key(Profile p) { return p == PROFILE_STOCK ? "stock" : "other"; }
int data_reject_kind(const DataCheck *c) { return c->first_different ? DATA_REJECT_EXE : DATA_REJECT_MISSING; }

static void seen(void) { note("seen;"); }
static void answered(int yes) { note(yes ? "answered yes;" : "answered no;"); }

static int fails;
static void expect(const char *what, const char *want)
{
    if (strcmp(told, want) != 0) printf("FAIL: %s:\n  want %s\n  got  %s\n", what, want, told), fails++;
    told[0] = '\0';
}

int main(void)
{
    FirstRunFlow f;
    char want[512];

    first_run_flow_begin(&f, seen);
    first_run_flow_shown(&f);
    first_run_flow_left(&f);
    first_run_flow_end(&f, FIRST_RUN_OUTCOME_QUIT, 3);
    snprintf(want, sizeof want, "where wizard;seen;event %d;wizard - quit - r0 a0 s3;session end;", STATS_WIZARD_LEFT);
    expect("closed at the start box", want);

    first_run_flow_begin(&f, seen);
    first_run_flow_shown(&f);
    first_run_flow_source(&f, 1);
    DataCheck c = { 0 };
    first_run_flow_pick(&f);
    first_run_flow_unreadable_image(&f);
    first_run_flow_pick(&f);
    first_run_flow_rejected(&f, &c);
    first_run_flow_left(&f);   /* after a copy was offered: the refusal counts, not the leaving */
    first_run_flow_end(&f, FIRST_RUN_OUTCOME_QUIT, 7);
    snprintf(want, sizeof want, "where wizard;seen;event %d;wizard iso quit - r1 a0 s7;session end;", STATS_WIZARD_REJECTED_MISSING);
    expect("a refused copy and then quit", want);

    first_run_flow_begin(&f, seen);
    first_run_flow_shown(&f);
    first_run_flow_source(&f, 0);
    first_run_flow_pick(&f);
    first_run_flow_rejected(&f, &c);
    first_run_flow_used_anyway(&f);
    first_run_flow_profile(&f, PROFILE_STOCK);
    first_run_flow_usage(&f, 1, answered);
    first_run_flow_end(&f, FIRST_RUN_OUTCOME_DONE, 9);
    expect("use anyway, done, yes", "where wizard;seen;profile 0;usage on;usage start;answered yes;wizard folder done stock r0 a1 s9;");

    first_run_flow_begin(&f, NULL);   /* a tool's run: nothing counted by it */
    first_run_flow_source(&f, 0);
    first_run_flow_pick(&f);
    first_run_flow_rejected(&f, &c);
    first_run_flow_end(&f, FIRST_RUN_OUTCOME_QUIT, 1);
    expect("a run that does not count", "where wizard;wizard folder quit - r0 a0 s1;session end;");

    first_run_flow_begin(&f, seen);
    first_run_flow_source(&f, 0);
    first_run_flow_pick(&f);
    first_run_flow_usage(&f, 0, NULL);
    first_run_flow_end(&f, FIRST_RUN_OUTCOME_COPY_FAILED, 2);
    expect("copy failed, no", "where wizard;usage off;wizard folder copy_failed - r0 a0 s2;session end;");

    printf("%s\n", fails ? "FAILED" : "ok");
    return fails ? 1 : 0;
}
