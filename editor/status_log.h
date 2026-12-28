/* What the status bar keeps: the messages said so far (the window's `status`, and each time the window stopped answering), and the names of what the UI thread was doing, so that a
 * stall is named. No SDL, no ImGui and no clock of its own: the caller gives the time. */
#ifndef TNFS_TRACK_EDITOR_STATUS_LOG_H
#define TNFS_TRACK_EDITOR_STATUS_LOG_H

#ifdef __cplusplus
extern "C" {
#endif

#define STATUS_LOG_KEPT 50
#define STATUS_LOG_TEXT 512
#define STATUS_STALL 0.25   /* seconds of one turn of the main loop from which the window counts as having stopped answering */

typedef struct {
    char text[STATUS_LOG_TEXT];
    long long when;   /* the caller's wall clock, seconds: shown as the time of day */
} StatusEntry;

typedef struct {
    StatusEntry item[STATUS_LOG_KEPT];
    int count, next;                 /* kept, and where the next one goes */
    char seen[STATUS_LOG_TEXT];      /* the last `status` looked at */
    char slow[STATUS_LOG_TEXT];      /* the last stall, "" for none */
} StatusLog;

/* a new message when `status` is not the one seen last and is not empty: 1 then */
int status_log_status(StatusLog *log, const char *status, long long when);
/* the i-th message from the newest (0), or a null pointer */
const StatusEntry *status_log_at(const StatusLog *log, int i);

/* the UI thread is about to do `what` (a string literal: only the pointer is kept), and has done it. They nest: the inner name counts for its own time. `now` in seconds. */
void status_work_begin(const char *what, double now);
void status_work_end(double now);

/* A turn of the main loop ended that took `seconds`: when that is STATUS_STALL or more it is kept in `slow` and in the messages, named by the work that took most of it. The work
 * named since the last call is forgotten either way. 1 when it was a stall. */
int status_log_turn(StatusLog *log, double seconds, long long when);

#ifdef __cplusplus
}
#endif

#endif
