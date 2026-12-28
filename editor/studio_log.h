/* Studio's log, for a bug report: logs/studio.log in Studio's settings folder, kept as the game keeps its own (port_log.h: a file per run, its limits, "-unclean", "-second", the
 * home folder written "~"). It holds what the window was told and asked for: the places it found, every status message, each action and its result, a refused one with its
 * reason. Names of files and folders, never what is in them. Every line is flushed, so a crash keeps the last action; with no log open each call does nothing. */
#ifndef TNFS_TRACK_EDITOR_STUDIO_LOG_H
#define TNFS_TRACK_EDITOR_STUDIO_LOG_H

#ifdef __cplusplus
extern "C" {
#endif

#define STUDIO_LOG_FILE "studio.log"

/* opens the log under `settings_dir` and writes its head; `commit` and `system` may be "". 1 when it is open */
int studio_log_open(const char *settings_dir, const char *version, const char *commit, const char *system);
/* "<name>: <path> (found)" or "(not found)"; "none" for no path */
void studio_log_place(const char *name, const char *path, int found);
/* "action: <name> <path>" (the path may be null or "") */
void studio_log_action(const char *name, const char *path);
/* "result: <name>: done: <said>" or "result: <name>: refused: <said>"; 0 or 1 as `ok`, which it returns */
int studio_log_result(const char *name, int ok, const char *said);
/* "message: <text>": what the status bar showed */
void studio_log_message(const char *text);

#ifdef __cplusplus
}
#endif

#endif
