#include "status_log.h"

#include <stdio.h>
#include <string.h>

enum { NESTED = 8 };

/* the work named in this turn: the open ones, and the one that took most of its own time */
static struct {
    const char *what[NESTED];
    double since;          /* when the innermost open one last started to count */
    double own[NESTED];    /* what each open one has taken itself */
    int depth;
    const char *longest;
    double longest_took;
} work;

static void add(StatusLog *log, const char *text, long long when)
{
    StatusEntry *e = &log->item[log->next];
    snprintf(e->text, sizeof e->text, "%s", text);
    e->when = when;
    log->next = (log->next + 1) % STATUS_LOG_KEPT;
    if (log->count < STATUS_LOG_KEPT) log->count++;
}

int status_log_status(StatusLog *log, const char *status, long long when)
{
    if (strncmp(log->seen, status, sizeof log->seen - 1) == 0) return 0;
    snprintf(log->seen, sizeof log->seen, "%s", status);
    if (log->seen[0] == '\0') return 0;
    add(log, log->seen, when);
    return 1;
}

const StatusEntry *status_log_at(const StatusLog *log, int i)
{
    if (i < 0 || i >= log->count) return NULL;
    return &log->item[(log->next - 1 - i + 2 * STATUS_LOG_KEPT) % STATUS_LOG_KEPT];
}

void status_work_begin(const char *what, double now)
{
    if (work.depth > 0 && work.depth <= NESTED) work.own[work.depth - 1] += now - work.since;
    if (work.depth < NESTED) work.what[work.depth] = what, work.own[work.depth] = 0;
    work.depth++;
    work.since = now;
}

void status_work_end(double now)
{
    if (work.depth <= 0) return;
    work.depth--;
    if (work.depth < NESTED) {
        const double took = work.own[work.depth] + (now - work.since);
        if (took > work.longest_took) work.longest_took = took, work.longest = work.what[work.depth];
    }
    work.since = now;
}

int status_log_turn(StatusLog *log, double seconds, long long when)
{
    const char *what = work.longest;
    const double took = work.longest_took;
    work.longest = NULL, work.longest_took = 0;
    if (seconds < STATUS_STALL) return 0;
    if (what != NULL && took >= seconds / 2) snprintf(log->slow, sizeof log->slow, "%s stopped the window for %.1f s", what, seconds);
    else snprintf(log->slow, sizeof log->slow, "The window stopped for %.1f s", seconds);
    add(log, log->slow, when);
    return 1;
}
