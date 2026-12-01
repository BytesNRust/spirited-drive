/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The update check: one background question to GitHub at start ("which is the latest release?"), never blocking a
 * frame. Pure parsing and version order are in core/update/update_check.h.
 *
 * Use from the game:
 *   platform_update_check_start(TNFS_VERSION);       once, after the user's "Check for updates" setting says On
 *   ...each frame or menu draw:
 *   char latest[32];
 *   if (platform_update_check_poll(latest, sizeof latest) == UPDATE_NEWER) show "Update available: v<latest>"
 *   ...when the player picks it:
 *   platform_open_releases_page();
 */
#ifndef TNFS_PLATFORM_UPDATE_H
#define TNFS_PLATFORM_UPDATE_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    UPDATE_PENDING = 0,   /* not started, or the answer has not come yet */
    UPDATE_NEWER = 1,     /* a newer release exists: `latest` holds its version */
    UPDATE_NONE = -1      /* up to date, a dev build, offline, or the answer could not be read */
} UpdateState;

/* Starts the check in the background (once; later calls do nothing): one GET to our API, which also counts the start. Only a release build checks (and not with TNFS_NO_SEND set); dev builds (x.y.z-dev...) never do. */
void platform_update_check_start(const char *current_version);

/* The check's state; with UPDATE_NEWER, `latest` (cap >= 32) receives the newer version, e.g. "0.9.1". */
UpdateState platform_update_check_poll(char *latest, size_t cap);

/* Why the check ended as it did, in a line ("latest 0.9.1 is newer than 0.9.0", "curl failed, exit 22: ..."); "" while it is pending. Also in the log. */
const char *platform_update_check_why(void);

/* Sends one anonymous event ("first_start", "data_ready" or "first_race") to our API on its own thread, never
 * blocking. port_stats.h decides whether and when; this sends, in a release build only and never with TNFS_NO_SEND set. */
void platform_stats_post(const char *event, const char *version);

/* Waits, `max_ms` at the most, until every event posted has its sending program started: a run that ends right after a post (Quit at the wizard) would otherwise
 * take the thread with it before anything went out. Returns at once with nothing posted. */
void platform_stats_flush(unsigned max_ms);

/* Usage statistics v2 (game/sys/port_usage.h decides what and when). Starts one POST of `body` (the JSON) to our API on its own thread and returns:
 * the system's curl, no shell, the body on its standard input; in a release build only and never with TNFS_NO_SEND set (then the answer is 0 at once).
 * One at a time: nothing happens while one is out. */
void platform_usage_post(const char *body);

/* The last post's answer: -1 while it is out, else the HTTP status, 0 when there was none (no network, refused, nothing posted). */
int platform_usage_answer(void);

/* Waits, `max_ms` at the most, for that answer. */
void platform_usage_wait(unsigned max_ms);

/* 16 bytes of the system's random generator (the usage ID); 0 when it has none. */
int platform_usage_random(uint8_t out[16]);

/* Opens the latest release's download page in the player's browser; 0 when it could not. */
int platform_open_releases_page(void);

#endif
