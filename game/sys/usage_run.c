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

static int64_t now_seconds(void) { return (int64_t)time(NULL); }

static const UsagePorts OURS = { now_seconds, platform_usage_random, platform_usage_post, platform_usage_answer };

#ifdef TNFS_SOURCE_DIR
static void dry_send(const char *body) { port_log("usage: dry run, would send %s\n", body); }
static int dry_answer(void) { return 204; }
static const UsagePorts DRY = { now_seconds, platform_usage_random, dry_send, dry_answer };
#endif

static void finish_send(void)
{
    if (port_usage_sending()) platform_usage_wait(LAST_SEND_MS);
    port_usage_poll();
}

void usage_run_end(void)
{
    if (!set_up || port_log_fatal_said()) return;
    set_up = 0;
    port_usage_session_end();
    if (!in_menus) return;   /* a wizard given up: what it kept goes at the next start */
    finish_send();   /* the one of the start */
    port_usage_send();
    finish_send();
}

void usage_run_setup(void)
{
    port_usage_set_ports(&OURS);
#ifdef TNFS_SOURCE_DIR
    const char *const dry = getenv("TNFS_STATS_DRYRUN");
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

void usage_run_menus(const char *data, int german)
{
    if (!set_up) return;
    in_menus = 1;
    const PortSettings s = port_settings_load();
    UsageSessionStart start = { .mode = port_profile_key((Profile)s.profile), .lang = german ? "de" : "en", .fullscreen = s.fullscreen, .data = data };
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
