/* The window's status bar (GIMP-like): the last message, what is being worked on (with a spinner), the last time the window stopped answering and what it was doing, and the list
 * of the messages so far. A job that runs beside the window shows the spinner while it runs; work the window itself does cannot be drawn while it lasts, so its stall is named
 * as soon as it is over (status_log.h). */
#ifndef TNFS_TRACK_EDITOR_STATUS_BAR_H
#define TNFS_TRACK_EDITOR_STATUS_BAR_H

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "app.h"

/* around what the UI thread is about to do (a string literal) */
void status_bar_work_begin(const char *what);
void status_bar_work_end(void);
/* a turn of the main loop ended after `seconds` of work (its pause not counted) */
void status_bar_turn(const App *a, double seconds);
/* draws the bar along the window's bottom: before the dock spaces, which take what it leaves */
void status_bar_draw(const App *a);
/* the messages so far, newest first, drawn where the caller is (the Messages list and the Log panel) */
void status_bar_messages_draw(void);
/* for --steps print-bar and print-messages: the bar as last drawn, and the messages, newest first */
void status_bar_print(FILE *out);
void status_bar_messages_print(FILE *out);

#ifdef __cplusplus
}

// the work named for as long as the block lasts
struct StatusWork {
    explicit StatusWork(const char *what) { status_bar_work_begin(what); }
    ~StatusWork() { status_bar_work_end(); }
    StatusWork(const StatusWork &) = delete;
    StatusWork &operator=(const StatusWork &) = delete;
};
#endif

#endif
