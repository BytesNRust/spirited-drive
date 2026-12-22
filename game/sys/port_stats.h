/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: anonymous one-shot counters, sent to our API (core/update/update_check.h) and only when the one switch
 * (the mode's file's update_check, "Updates and statistics") is On: the first start, the data ready after the first-run
 * copy, the first finished race, the first mod installed from the catalogue and the first race finished with one, and the wizard's drop-outs. Nothing but the event's name and the version goes out. Each event is sent once per
 * install: its flag is written to <user dir>/stats.cfg (the player's folder, --user DIR; a mods folder, --mods, is never written) BEFORE it is sent, so a crash can only lose an event, never
 * repeat one. A development build ("-dev") and an update test build ("-updatetest") send nothing, and the sender itself (update.h) sends only from a release build. */
#ifndef TNFS_PORT_STATS_H
#define TNFS_PORT_STATS_H

/* the wizard's drop-outs (an install that never got its copy ready): left with no copy chosen, or a copy chosen and not accepted, by reason (data_check.h's
 * DATA_REJECT_*; image: an ISO that cannot be read). A v1 counter carries no code, so one name each. */
typedef enum { STATS_FIRST_START, STATS_DATA_READY, STATS_FIRST_RACE, STATS_USAGE_YES, STATS_USAGE_NO,
               STATS_WIZARD_LEFT, STATS_WIZARD_REJECTED_EXE, STATS_WIZARD_REJECTED_MISSING, STATS_WIZARD_REJECTED_DIFFERENT, STATS_WIZARD_REJECTED_IMAGE,
               STATS_CATALOGUE_INSTALL, STATS_CATALOGUE_RACE,
               STATS_EVENT_COUNT } StatsEvent;

/* "first_start", "data_ready", "first_race", "usage_yes", "usage_no" (the wizard's usage data question answered: no ID, as the others), "wizard_left",
 * "wizard_rejected_exe", "wizard_rejected_missing", "wizard_rejected_different", "wizard_rejected_image", "catalogue_install", "catalogue_race" */
const char *stats_event_name(StatsEvent e);

/* The send is a seam: the game sets the platform's (platform_stats_post), the tests a fake; none set sends nothing.
 * `version` is the API's form (no "+build"). */
typedef void (*StatsSender)(const char *event, const char *version);
void port_stats_set_sender(StatsSender sender);

/* The version the events carry; default TNFS_VERSION. NULL back to the default. */
void port_stats_set_version(const char *version);

/* Sends the event once per install, unless the switch is Off, this is a development or update test build, the flag is already
 * written, or it cannot be written. */
void port_stats_event(StatsEvent e);

/* port (--managed-updates): a start counted with no question about the newest version (POST /v1/start), for a copy that a launcher or a package keeps
 * up to date. Behind the same switch and the same dev-build rule as the events; every start counts, so no flag file. */
void port_stats_start_counted(void);

/* 1 the first time it is asked on an install, then 0: race_end's "first" (the install's first race). Its flag lives in stats.cfg beside the events'; nothing is sent here.
 * 0 when the flag cannot be written (a race is never marked first twice). */
int port_stats_first_race_end(void);
/* the usage question of a first start that had no wizard (Easy Setup): `was_asked` 1 once `mark_asked` has been called; kept in stats.cfg whatever the answer (a No keeps no usage file) */
int port_stats_usage_was_asked(void);
/* a first start with a copy made before it (Easy Setup) began and the question is not asked yet: kept in stats.cfg, so a later start (after a settings file was written) is still that first start */
int port_stats_first_play_pending(void);
void port_stats_first_play_mark_pending(void);
void port_stats_usage_mark_asked(void);

/* The curl command a send would run (for the tests), NULL when the version is not one the API takes */
const char *stats_command_for_tests(StatsEvent e, const char *version);

#endif
