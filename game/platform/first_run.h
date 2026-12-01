/* port (the first-run wizard): the player's CD folder chosen, checked and copied to the user's own folder, so --data is not needed afterwards. A window of the
 * platform's own dialogs (no game art is needed: there is none yet). */
#ifndef TNFS_FIRST_RUN_H
#define TNFS_FIRST_RUN_H

#include <stdbool.h>
#include <stddef.h>

/* The folder the wizard copies to (<user dir>/gamedata); false when the platform has no user folder. */
bool first_run_user_copy(char *out, size_t out_size);

/* Runs the wizard: explains, asks for the CD's folder or an .iso image of it, checks it (one that is not the PC SE's: another try, or use it anyway; a file that is not
 * a CD image: a box that says so), copies it to `dest` with a progress bar. Returns true with `dest` made, false when the player quit, the copy failed or there is no display (a headless run: the caller says to use --data).
 * `seen` (NULL: none) is called once the start box, which says what the game sends, has been shown and answered, whatever the answer; never when no box could be shown.
 * Development builds: TNFS_FIRST_RUN_BOX stands in for the message box (first_run_sdl3.c; the headless tests). */
/* `ask_usage`: a new install, so usage statistics v2's question is asked before the start box; `answered` (may be NULL) is told the answer, 1 Yes, once
 * both that box and the start box (which says what the anonymous counters send) have been shown. The wizard's own "wizard" event goes to port_usage.h (kept only after a Yes). */
bool first_run_setup(const char *dest, void (*seen)(void), bool ask_usage, void (*answered)(int yes));

/* A message box with one button (OK) for a fatal problem the player would otherwise meet as a window that vanishes; the text is wrapped. Nothing for a headless run (no display,
 * no stand-in: the console and the log say it). Development builds: TNFS_FIRST_RUN_BOX stands in for the box as for the wizard's. */
void first_run_tell(const char *title, const char *text);

#endif
