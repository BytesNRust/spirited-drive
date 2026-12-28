/* port: what the game writes to the console. A release build says nothing but its fatal errors (the ones that end the
 * process or leave the game unusable: no data, no window, no fonts); everything else -- the race's results, a missing
 * shape, a file that could not be read or saved -- is written only with TNFS_VERBOSE=1 in the environment or --verbose
 * on the command line. The explicit modes' own results (--view, --track, --movie, TNFS_TRACE_PLAYER) are their output
 * and stay as they are. The tools that read the logs (golden_frames.sh, link_loopback.sh, sweep_asan.sh) set
 * TNFS_VERBOSE=1. */
#ifndef TNFS_PORT_LOG_H
#define TNFS_PORT_LOG_H

#include <stddef.h>

#if defined(__GNUC__) || defined(__clang__)
#define PORT_LOG_FORMAT(a, b) __attribute__((format(printf, a, b)))
#else
#define PORT_LOG_FORMAT(a, b)
#endif

/* A log file for the player to attach to a bug report: `path` (the user directory's logs/spirited-drive.log) is opened afresh each run, the earlier ones' kept beside it, and every
 * line port_log, port_out and port_fatal say goes into it too, verbose or not (the console stays as it was). It stops at PORT_LOG_FILE_MAX bytes with a line saying so.
 * 1 when it is open, 0 when it could not be (the game goes on without). While it is open "`path`.lock" is held: a second copy of the game moves nothing and writes
 * "-second.log"; a run with no window (port_log_set_command_run) writes "-command.log". A log opens with the line "log: format 2": one without it is an older version's, which
 * is kept (with its "`path`.1") with the folders hidden and is not called unclean. */
enum { PORT_LOG_FILE_MAX = 4 * 1024 * 1024 };
int port_log_open_file(const char *path);
/* The game's own call: the log in the player's folder's "logs" subfolder (made here), as port_log_open_file opens it there. The logs an older version left beside the player's files
 * (spirited-drive.log, its numbered runs, -unclean, -second and -command) move in on the way, with their names, once: one that is in logs/ already is not written over, and one that
 * cannot be moved stays. The player's folder, not logs/, is what the file does not name (<user>). 1 when it is open. */
int port_log_open_in(const char *player_dir);
/* the same files under another name, for a program with its own folder and log (Studio: "studio.log"); the game's older logs beside the player's files are moved for its own name only */
int port_log_open_named(const char *player_dir, const char *file_name);
enum { PORT_LOG_RUN_NAME = 120 };
/* the names (not paths) of the older runs kept beside `path`, newest first: `names` holds `max` of them. How many are there. */
int port_log_runs(const char *path, char names[][PORT_LOG_RUN_NAME], int max);
const char *port_log_file_path(void);   /* the file it opened ("" before) */
/* The folder this run's log is really in (logs/, or the player's folder after a fallback), written to `out`: 1; 0 when no log was opened by port_log_open_in. For Open the log folder. */
int port_log_dir(char *out, size_t cap);
void port_log_close_file(void);
/* The older runs are kept beside the log in files a bug report can attach: `path` with the time the run started in place of ".log" ("spirited-drive-20261203-071422.log": the "started:" line
 * the game writes, or else when the file was last written; "-2", "-3"... when two fall in the same second), as many as fit in 20 MB (the unclean, second and command logs count in it, and
 * the size a run may grow to is left free for the one that begins) and in 50 runs counting the current one, the oldest dropped first. The numbered runs an older version left
 * (spirited-drive-1.log...) and its "`path`.1" are put under their times the same way. A run ends with the line "exit: clean" (port_log_exit, which an atexit hook calls once a file is
 * open; "exit: after a fatal error" when port_fatal was said), even after the size limit. A run whose log has no "exit:" line did not end (a crash, a kill, a power cut): the next run
 * opens with the line "previous run: did not end cleanly (kept as ...-unclean.log)" and keeps that log in "-unclean.log" too, which no sweep drops (the next unclean one replaces it). */
void port_log_exit(void);
/* 1 once port_fatal has run: the run is ending badly */
int port_log_fatal_said(void);
/* a port_fatal the game goes on after (a replay it cannot play): said by its caller, so that port_log_fatal_ends() is not told by it */
void port_log_fatal_went_on(void);
int port_log_fatal_ends(void);

/* how one try at moving a log went: done; refused, so worth trying again (a scanner holds the file); or hopeless (no such file) */
typedef enum { LOG_MOVE_DONE, LOG_MOVE_REFUSED, LOG_MOVE_HOPELESS } LogMove;
/* `attempt` until it is done or hopeless, at most `tries` times with a `pause` between them. 1 when it moved. */
int log_move_retry(LogMove (*attempt)(void *), void (*pause)(void *), void *ctx, int tries);

/* A run with no window (--install, --uninstall, --mods-list, --update-check): set before the log opens. */
void port_log_set_command_run(int on);

/* port (test harness): the scripted input (TNFS_INPUT_SCRIPT's WAIT, platform_sdl3.c) waits for a line the game logs. port_log_watch arms a watch for `text` (at most 63 bytes);
 * port_log_watch_hit is 1 once a line containing it has gone through port_log, port_out or port_fatal since, whether or not the console shows it. Lines logged before the watch was
 * armed do not count. */
void port_log_watch(const char *text);
int port_log_watch_hit(void);
/* port (test harness): how many lines starting with "mark:" (the format's own start) have gone through port_log, port_log_detail, port_out or port_fatal. The frame capture
 * (TNFS_CAPTURE_DIR) logs the first frame it writes after a new one, so tools/menu_walk.sh knows which frames came after a screen's mark. */
unsigned port_log_marks(void);
/* port (test harness): every line that goes through port_log, port_log_detail, port_out or port_fatal is given to `f` too, formatted (at most 511 bytes), as
 * the log file would get it before its names are hidden; NULL stops it. The link sim (tests/support/link_sim.c) keeps each machine's marks so */
void port_log_tap(void (*f)(const char *line));

/* 1 when TNFS_VERBOSE is set to anything but "" or "0" (read once), or port_log_set_verbose(1) was called */
int port_log_verbose(void);
void port_log_set_verbose(int on);

/* stderr, with TNFS_VERBOSE only */
void port_log(const char *format, ...) PORT_LOG_FORMAT(1, 2);
/* a developer's detail (each mask file, each car's paint and lamp counts): the file and stderr with TNFS_VERBOSE only. The log a player
 * sends keeps what serves them or a bug report (port_log): the version, the system, the race, what a mod or a dev override changed, the errors. */
void port_log_detail(const char *format, ...) PORT_LOG_FORMAT(1, 2);
/* stdout, with TNFS_VERBOSE only (the race's results) */
void port_out(const char *format, ...) PORT_LOG_FORMAT(1, 2);
/* stderr, always: the errors that end the process or make the game unusable */
void port_fatal(const char *format, ...) PORT_LOG_FORMAT(1, 2);

#endif
