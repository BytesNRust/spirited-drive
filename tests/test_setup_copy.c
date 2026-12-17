/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A first start through the Manager's Setup (launcher/setup_copy.h) over the real counting order (game/sys/first_run_flow.c): the counters and the CD
 * engine are stand-ins that write down what they were told. */
#include "game/sys/port_log.h"
#include "game/sys/port_settings.h"
#include "game/sys/port_usage.h"
#include "launcher/setup_copy.h"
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
void port_usage_where(const char *where, const char *track, const char *mode) { (void)where, (void)track, (void)mode; }
void port_usage_set_enabled(int on) { note(on ? "usage on;" : "usage off;"); }
void port_usage_start(void) {}
static int ends;
void port_usage_session_end(void) { ends++; }
void port_usage_wizard(const UsageWizard *w)
{
    char t[200];
    snprintf(t, sizeof t, "wizard %s %s r%d a%d s%d;", w->source != NULL ? w->source : "-", w->result, w->retries, w->use_anyway, w->seconds);
    note(t);
}
static int selected = -1;
bool port_profile_select(int p) { selected = p; return true; }
const char *port_profile_key(Profile p) { (void)p; return "other"; }
int data_reject_kind(const DataCheck *c) { (void)c; return DATA_REJECT_MISSING; }

/* the engine: each start answers with the next state of `answers` */
struct CdInstall { CdInstallState state; };
static struct CdInstall job;
static const CdInstallState *answers;
static int running;

CdInstall *cd_install_start(const char *source, const char *dest, const DataFile *files, int count)
{
    (void)source, (void)dest, (void)files, (void)count;
    job.state = *answers++;
    running++;
    return &job;
}
int cd_install_use_anyway(CdInstall *j) { j->state = CD_INSTALL_DONE; return 1; }
void cd_install_snapshot(CdInstall *j, CdInstallSnapshot *out) { memset(out, 0, sizeof *out); out->state = j->state; }
void cd_install_cancel(CdInstall *j) { j->state = CD_INSTALL_CANCELLED; }
void cd_install_free(CdInstall *j) { if (j != NULL) running--; }

static void seen(void) { note("first start;"); }
static void answered(int yes) { note(yes ? "answered yes;" : "answered no;"); }

static int fails;
static void expect(const char *what, const char *want)
{
    if (strcmp(told, want) != 0) printf("FAIL: %s:\n  want %s\n  got  %s\n", what, want, told), fails++;
    told[0] = '\0';
}
static void check(const char *what, int ok) { if (!ok) printf("FAIL: %s\n", what), fails++; }

int main(void)
{
    char want[256];

    /* the whole way: Setup shown (twice), a copy refused, a good one, the usage question */
    SetupCopy c = { .keep_profile = true, .profile = PROFILE_RESTORED };   /* a new install: the Manager's mode is to be saved */
    static const CdInstallState WAY[] = { CD_INSTALL_UNREADABLE, CD_INSTALL_DONE };
    answers = WAY;
    setup_copy_open(&c, seen);
    setup_copy_open(&c, seen);
    setup_copy_start(&c, "a.iso", "there", true);
    setup_copy_poll(&c);
    check("an unreadable image is refused", c.state == SETUP_COPY_REFUSED);
    setup_copy_start(&c, "folder", "there", false);
    setup_copy_poll(&c);
    setup_copy_poll(&c);
    check("a copy made asks about usage data", c.state == SETUP_COPY_ASK_USAGE);
    setup_copy_usage(&c, 1, answered, 7);
    check("answered: done", c.state == SETUP_COPY_DONE);
    check("the mode is saved for the game's own icon", selected == PROFILE_RESTORED);
    check("the Manager's session ends with the first start: the game started by Play finds no mark", ends == 1);
    setup_copy_close(&c, 9);
    expect("a first start through the Manager", "first start;usage on;answered yes;wizard folder done r1 a0 s7;");
    check("no engine job left", running == 0);

    /* closed without a copy offered: left, once */
    SetupCopy left = { 0 };
    setup_copy_open(&left, seen);
    setup_copy_close(&left, 2);
    setup_copy_close(&left, 3);
    snprintf(want, sizeof want, "first start;event %d;wizard - quit r0 a0 s2;", STATS_WIZARD_LEFT);
    expect("Setup left alone", want);

    /* refused and closed: why it was refused is counted */
    SetupCopy gave_up = { 0 };
    static const CdInstallState BAD[] = { CD_INSTALL_UNEXPECTED };
    answers = BAD;
    setup_copy_open(&gave_up, seen);
    setup_copy_start(&gave_up, "folder", "there", false);
    setup_copy_poll(&gave_up);
    setup_copy_close(&gave_up, 4);
    snprintf(want, sizeof want, "first start;event %d;wizard folder quit r0 a0 s4;", STATS_WIZARD_REJECTED_MISSING);
    expect("given up after a refusal", want);

    /* used as it is */
    SetupCopy anyway = { 0 };
    answers = BAD;
    setup_copy_open(&anyway, seen);
    setup_copy_start(&anyway, "folder", "there", false);
    setup_copy_poll(&anyway);
    setup_copy_use_anyway(&anyway);
    setup_copy_poll(&anyway);
    setup_copy_close(&anyway, 5);   /* the question left unanswered: the install still counts as done */
    expect("used anyway", "first start;wizard folder done r0 a1 s5;");

    /* an install that is not asked (not a new one): done, no answer counted */
    selected = -1, ends = 0;
    SetupCopy again = { .profile = PROFILE_RESTORED };
    static const CdInstallState ONCE[] = { CD_INSTALL_DONE };
    answers = ONCE;
    setup_copy_open(&again, seen);
    setup_copy_start(&again, "folder", "there", false);
    setup_copy_poll(&again);
    setup_copy_finish(&again, 6);
    check("finished without the question", again.state == SETUP_COPY_DONE);
    check("settings that are there keep their mode", selected == -1);
    check("and the session ends too", ends == 1);
    setup_copy_close(&again, 8);
    expect("installed again", "first start;wizard folder done r0 a0 s6;");

    /* never opened (the game is installed): nothing */
    SetupCopy none = { 0 };
    setup_copy_close(&none, 1);
    expect("no first start", "");

    check("no engine job left at the end", running == 0);
    if (fails != 0) return 1;
    printf("ok\n");
    return 0;
}
