/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: usage statistics v2 in the running game: port_usage.h joined to the platform and to the settings in use. Called only by a run that plays the
 * game (menus or its wizard); in any other run there are no ports and nothing of port_usage.h happens. */
#ifndef TNFS_USAGE_RUN_H
#define TNFS_USAGE_RUN_H

/* The ports and the end at exit (a window closed ends the program from inside the game). A development build with TNFS_STATS_DRYRUN=<version> counts
 * as that version and only writes each body to the log. */
void usage_run_setup(void);
/* The menus are reached: "session_start", and what waits goes out. `data` "gamedata" "data" "original" */
void usage_run_menus(const char *data, int german);
/* Customize Spirited Drive saved: when Usage data has just been turned on in a run whose menus were reached without it, the run starts its session now (it would have none:
 * no session_start and no session_end), exactly as at the menus. Nothing otherwise. */
void usage_run_consent_changed(void);
/* A good end: "settings" if they changed, "session_end", and a last send waited for a moment. Nothing after a fatal error: that session ended badly. */
void usage_run_end(void);

#endif
