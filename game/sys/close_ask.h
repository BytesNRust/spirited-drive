/* port: the window closed: the question a loop that polls the window itself (a race's) asks. See input.h's input_on_close_ask. */
#ifndef TNFS_CLOSE_ASK_H
#define TNFS_CLOSE_ASK_H

/* port: for a loop that polls the window itself (a race's): the window was closed (platform_close_asked) - ask now. 1 yes (the close is
 * confirmed, platform_poll_events ends), 0 no. One question at a time (0 while one is open). */
int input_close_ask_now(void);

/* port: a screen that holds edits a close would lose says so while it is up: fn(ctx) is nonzero when it does. NULL clears. The Exit question
 * then adds a line saying the changes will be lost. One screen at a time (the newest registration wins). */
/* port: a screen that composes on the back buffer instead of the screen picture (Customize's pages) says so, so the question is drawn over
 * what shows. 0 clears. */
void input_close_backdrop(int on);
int input_close_backdrop_now(void);
void input_close_unsaved(int (*fn)(const void *ctx), const void *ctx);
int input_close_unsaved_now(void);

/* port: a net race asks nothing (silent on): the close leaves at once as the race's own leave does (the game ends by its normal exit, the others are told
 * the player left or the host closed). 0 asks again. */
void input_close_silent(int on);

#endif
