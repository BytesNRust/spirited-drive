/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: usage statistics v2 (core/update/usage.h): who consented, the random ID, the queue and the mark of a session that ended badly. Nothing is kept
 * or sent without the player's consent, which is off until the wizard's Yes or the player's own switch (Customize Game), and which a new install only is
 * asked for. In the player's folder: usage.cfg (share=1 and the id, made at the first send), usage_queue.cfg (one event a line), running.cfg (there while
 * a session runs) and, on a machine of ours, the file `internal`. The clock, the random bytes and the send are the ports below: the game's are the
 * platform's, the tests' are fakes, and without them nothing happens. Called from the main thread only. */
#ifndef TNFS_PORT_USAGE_H
#define TNFS_PORT_USAGE_H

#include "update/usage.h"

#include <stdint.h>

typedef struct {
    int64_t (*now)(void);                 /* seconds UTC */
    int (*random)(uint8_t out[16]);       /* 1 filled from the system's generator */
    void (*send)(const char *body);       /* starts the POST and returns at once */
    int (*answer)(void);                  /* the last send's: -1 not yet, else its HTTP status, 0 for none */
} UsagePorts;

void port_usage_set_ports(const UsagePorts *ports);
/* The version the events carry; default TNFS_VERSION, NULL back to it. A development or update test build keeps and sends nothing. */
void port_usage_set_version(const char *version);

/* 1 when the player's folder has no settings file of any version: only then is the question asked. Read at start, before anything writes one. */
int port_usage_new_install(void);

int port_usage_enabled(void);
/* Off deletes the ID, the queue (a crash's event that waits too) and the session's mark: nothing of before is sent after a later Yes */
void port_usage_set_enabled(int on);
/* 1 and `out` filled when this install has an ID (it gets one at its first send) */
int port_usage_id(char out[USAGE_ID_LEN + 1]);
/* The ID and what waits under it forgotten: the next send makes another */
void port_usage_new_id(void);

/* At the program's start: a mark left by the last session becomes a "crash" event, and this session gets its own (where "menu") */
void port_usage_start(void);
/* The session's zone, written only when it changes: "wizard" "menu" "race" "net"; `track` and `mode` for a race, else NULL */
void port_usage_where(const char *where, const char *track, const char *mode);

/* The events (nothing without consent). session_start once the menus are reached; session_end once, at a good exit, which also takes the mark away. */
void port_usage_session_start(const UsageSessionStart *s);
void port_usage_race_end(const UsageRaceEnd *r);   /* a network one gets its number on the link (net_seq) */
/* What the session counts, told in its end: a screen opened, a replay watched or saved, the update notice ("shown", then "opened" if it is) */
void port_usage_screen(UsageScreen screen);
void port_usage_replay_seen(void);
void port_usage_replay_saved(void);
void port_usage_update_notice(const char *what);
/* A link opened: its races are numbered from 1 */
void port_usage_link_opened(void);
/* "net_try", the first USAGE_NET_TRIES of the session */
void port_usage_net_try(const char *role, const char *result, const char *found);
void port_usage_wizard(const UsageWizard *w);
/* "settings": once, then only when the mode or the list changes */
void port_usage_settings(const char *mode, const char *const *keys, int count);
void port_usage_session_end(void);

/* Starts sending what waits, unless a send is still out */
void port_usage_send(void);
/* Takes the last send's answer, if it has come. A line leaves the queue only here, on the server's word (usage_reply_drops) */
void port_usage_poll(void);
int port_usage_sending(void);

/* the state forgotten, not the files (the tests: as a program's new start) */
void port_usage_reset_for_tests(void);

#endif
