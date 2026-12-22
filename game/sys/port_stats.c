/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see port_stats.h. */
#include "game/sys/port_stats.h"

#include "core/update/update_check.h"
#include "game/platform/platform.h"
#include "game/sys/port_extras.h"
#include "tnfs_version.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STATS_FILE "stats.cfg"

static StatsSender sender;
static const char *version_override;

const char *stats_event_name(StatsEvent e)
{
    static const char *const NAMES[STATS_EVENT_COUNT] = { "first_start", "data_ready", "first_race", "usage_yes", "usage_no", "wizard_left",
                                                         "wizard_rejected_exe", "wizard_rejected_missing", "wizard_rejected_different", "wizard_rejected_image",
                                                         "catalogue_install", "catalogue_race" };
    return (unsigned)e < STATS_EVENT_COUNT ? NAMES[e] : "";
}

void port_stats_set_sender(StatsSender s) { sender = s; }
void port_stats_set_version(const char *version) { version_override = version; }

static const char *current_version(void) { return version_override != NULL ? version_override : TNFS_VERSION; }

/* the file's lines "<event>=1" */
static int flag_set(const char *text, const char *name)
{
    char line[48];
    snprintf(line, sizeof line, "%s=1", name);
    for (const char *p = text; (p = strstr(p, line)) != NULL; p += strlen(line))
        if ((p == text || p[-1] == '\n') && (p[strlen(line)] == '\n' || p[strlen(line)] == '\0' || p[strlen(line)] == '\r')) return 1;
    return 0;
}

/* text of stats.cfg with "<name>=1" added; 1 when the name was not there and the file is written */
static int take_flag(const char *name)
{
    size_t size = 0;
    uint8_t *old = platform_read_user_file(STATS_FILE, &size);
    char text[512];
    size_t have = old != NULL && size < sizeof text - 32 ? size : 0;
    if (have > 0) memcpy(text, old, have);
    text[have] = '\0';
    if (old != NULL) platform_free_file(old);
    if (flag_set(text, name)) return 0;
    if (have > 0 && text[have - 1] != '\n') text[have++] = '\n';
    const int added = snprintf(text + have, sizeof text - have, "%s=1\n", name);
    if (added <= 0 || (size_t)added >= sizeof text - have) return 0;
    return platform_write_user_file(STATS_FILE, (const uint8_t *)text, have + (size_t)added) ? 1 : 0;
}

int port_stats_first_race_end(void) { return take_flag("race_end"); }

int port_stats_first_play_pending(void)
{
    size_t size = 0;
    uint8_t *const old = platform_read_user_file(STATS_FILE, &size);
    if (old == NULL) return 0;
    char text[512];
    const size_t have = size < sizeof text ? size : sizeof text - 1;
    memcpy(text, old, have);
    text[have] = '\0';
    platform_free_file(old);
    return flag_set(text, "first_play_pending");
}

void port_stats_first_play_mark_pending(void) { (void)take_flag("first_play_pending"); }

int port_stats_usage_was_asked(void)
{
    size_t size = 0;
    uint8_t *const old = platform_read_user_file(STATS_FILE, &size);
    if (old == NULL) return 0;
    char text[512];
    const size_t have = size < sizeof text ? size : sizeof text - 1;
    memcpy(text, old, have);
    text[have] = '\0';
    platform_free_file(old);
    return flag_set(text, "usage_asked");
}

void port_stats_usage_mark_asked(void) { (void)take_flag("usage_asked"); }

/* the version to send, when anything may be sent at all: the switch On, a build that players have */
static int sendable(char *version, size_t cap)
{
    if (sender == NULL || !port_extras_load().update_check) return 0;
    const char *const raw = current_version();
    /* "-updatetest": the update test builds (CMakeLists.txt's TNFS_UPDATE_TEST_VERSION), a release configuration that no player has */
    return !(update_is_dev_build(raw) || strstr(raw, "-updatetest") != NULL || !update_api_version(raw, version, cap));
}

void port_stats_start_counted(void)
{
    char version[40];
    if (sendable(version, sizeof version)) sender("start", version);
}

void port_stats_event(StatsEvent e)
{
    char version[40];
    if ((unsigned)e >= STATS_EVENT_COUNT || !sendable(version, sizeof version)) return;

    const char *const name = stats_event_name(e);
    /* the flag first: a crash after it loses the event, it never sends it twice */
    if (!take_flag(name)) return;
    sender(name, version);
}

const char *stats_command_for_tests(StatsEvent e, const char *version)
{
    static char command[512];
    if ((unsigned)e >= STATS_EVENT_COUNT) return NULL;
    return update_api_command(command, sizeof command, stats_event_name(e), version) ? command : NULL;
}
