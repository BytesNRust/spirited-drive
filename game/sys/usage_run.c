/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see usage_run.h. */
#include "game/sys/usage_run.h"

#include "game/platform/platform.h"
#include "game/platform/update.h"
#include "game/sys/edition_file.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_usage.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { LAST_SEND_MS = 1500 };

static int set_up, in_menus;
static const char *run_data;   /* the menus' `data` word and language, kept for a session that starts later (Usage data turned on in the menus) */
static int run_german;

static int64_t now_seconds(void) { return (int64_t)time(NULL); }

static const UsagePorts OURS = { now_seconds, platform_usage_random, platform_usage_post, platform_usage_answer };

#ifdef TNFS_SOURCE_DIR
static void dry_send(const char *body) { port_log("usage: dry run, would send %s\n", body); }
static int dry_answer(void) { return 204; }
static const UsagePorts DRY = { now_seconds, platform_usage_random, dry_send, dry_answer };
#endif

/* "settings": the names of what the mode in use has other than its own values (never the values) */
static void tell_settings(void)
{
    static char now[PORT_CFG_TEXT_MAX], was[PORT_CFG_TEXT_MAX], extras_now[PORT_EXTRAS_TEXT_MAX], extras_was[PORT_EXTRAS_TEXT_MAX];
    static char out[PORT_CFG_TEXT_MAX + PORT_EXTRAS_TEXT_MAX];
    static const char *keys[USAGE_SETTINGS_KEYS];
    const PortSettings s = port_settings_load();
    const Profile p = (Profile)s.profile;
    const PortSettings base = port_mode_values(s.profile, s.psx_dir);
    const PortExtras extras = port_extras_load(), extras_base = port_profile_extras(p, port_extras_defaults());
    if (port_settings_format(&s, now, sizeof now) == 0 || port_settings_format(&base, was, sizeof was) == 0 ||
        port_extras_format(&extras, extras_now, sizeof extras_now) == 0 || port_extras_format(&extras_base, extras_was, sizeof extras_was) == 0) return;
    int dropped = 0, count = 0;
    const long a = port_profile_differences(p, was, now, NULL, out, sizeof out, &dropped);
    if (a < 0 || port_profile_differences(p, extras_was, extras_now, NULL, out + a, sizeof out - (size_t)a, &dropped) < 0) return;
    for (char *line = out; *line != '\0' && count < USAGE_SETTINGS_KEYS;) {   /* "key=value" lines: each cut at its '=' */
        char *const end = strchr(line, '\n'), *const eq = strchr(line, '=');
        if (end == NULL || eq == NULL || eq > end) break;
        *eq = '\0';
        keys[count++] = line;
        line = end + 1;
    }
    port_usage_settings(port_profile_key(p), keys, count);
}

static void finish_send(void)
{
    if (port_usage_sending()) platform_usage_wait(LAST_SEND_MS);
    port_usage_poll();
}

void usage_run_end(void)
{
    if (!set_up || port_log_fatal_ends()) return;
    set_up = 0;
    if (in_menus) tell_settings();
    port_usage_session_end();
    if (!in_menus) return;   /* a wizard given up: what it kept goes at the next start */
    finish_send();   /* the one of the start */
    port_usage_send();
    finish_send();
    port_usage_leaving();   /* a post still out when the program goes: one log line */
}

void usage_run_setup(void)
{
    const char *dry = NULL;
#ifdef TNFS_SOURCE_DIR
    dry = getenv("TNFS_STATS_DRYRUN");
#endif
    if (usage_run_keeps(getenv("TNFS_NO_SEND"), dry)) port_usage_set_ports(&OURS);
#ifdef TNFS_SOURCE_DIR
    if (dry != NULL && dry[0] != '\0') {
        port_usage_set_version(dry);
        port_usage_set_ports(&DRY);
    }
#endif
    set_up = 1;
    (void)atexit(usage_run_end);
}

/* the first device plugged in, else the keyboard */
static const char *input_in_use(void)
{
    if (platform_joy_count() <= 0) return "keyboard";
    RawPad pad;
    return platform_joy_raw(0, &pad) && !pad.gamepad ? "joystick" : "gamepad";
}

/* the session's start event, the zone and a send of what waits */
static void begin_session(void)
{
    const PortSettings s = port_settings_load();
    UsageSessionStart start = { .mode = port_profile_key((Profile)s.profile), .lang = run_german ? "de" : "en", .fullscreen = s.fullscreen, .data = run_data };
    if (!platform_desktop_size(&start.width, &start.height)) platform_framebuffer_size(&start.width, &start.height);
    start.input = input_in_use();
    Edition edition;
    const Edition *const own = edition_in_use(&edition);
    start.edition = own != NULL ? "own" : "standard";
    start.mods = own != NULL ? own->tweaks + own->cars + own->tracks : 0;
    port_usage_session_start(&start);
    port_usage_where("menu", NULL, NULL);
    port_usage_send();
}

void usage_run_menus(const char *data, int german)
{
    if (!set_up) return;
    in_menus = 1;
    run_data = data, run_german = german;
    begin_session();
}

void usage_run_consent_changed(void)
{
    if (!set_up || !in_menus || !port_usage_session_wanted()) return;   /* Usage data came on after the menus were reached: this run has no session yet */
    begin_session();
}
