/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see port_usage.h. */
#include "game/sys/port_usage.h"
#include "game/sys/port_log.h"
#include "game/sys/port_settings.h"
#include "game/sys/port_extras.h"

#include "game/platform/platform.h"
#include "tnfs_version.h"
#include "update/update_check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CONSENT_FILE "usage.cfg"
#define QUEUE_FILE "usage_queue.cfg"
#define RUNNING_FILE "running.cfg"
#define INTERNAL_FILE "internal"

static const UsagePorts *ports;
static const char *version_override;
static int sending;          /* the queue's lines out with the last send, 0 none */
static int64_t started_at;   /* session_start's time, 0 before it and after session_end */
static int races, link_races, net_tries;
static char mark[160];       /* running.cfg as last written */

void port_usage_set_ports(const UsagePorts *p) { ports = p; }
void port_usage_set_version(const char *version) { version_override = version; }
void port_usage_reset_for_tests(void)
{
    ports = NULL, version_override = NULL, sending = 0, started_at = 0, races = 0, mark[0] = '\0';
    link_races = net_tries = 0;
    usage_counts_reset();
}

/* 1 and the version in the API's form when this build is one whose events count */
static int api_version(char *out, size_t cap)
{
    const char *const raw = version_override != NULL ? version_override : TNFS_VERSION;
    return !update_is_dev_build(raw) && strstr(raw, "-updatetest") == NULL && update_api_version(raw, out, cap);
}

/* a user file's text into `out` ("" without it or when it does not fit) */
static void read_text(const char *name, char *out, size_t cap)
{
    size_t size = 0;
    uint8_t *const data = platform_read_user_file(name, &size);
    const size_t n = data != NULL && size < cap ? size : 0;
    if (n > 0) memcpy(out, data, n);
    out[n] = '\0';
    if (data != NULL) platform_free_file(data);
}

static void write_text(const char *name, const char *text)
{
    (void)platform_write_user_file(name, (const uint8_t *)text, strlen(text));
}

/* 1 and `out` filled with the value of the line "<key>=..." of `text` */
static int value_of(const char *text, const char *key, char *out, size_t cap)
{
    const size_t k = strlen(key);
    for (const char *line = text; *line != '\0';) {
        const size_t n = strcspn(line, "\n");
        if (n > k && strncmp(line, key, k) == 0 && line[k] == '=') {
            const size_t v = strcspn(line + k + 1, "\r\n");
            if (v >= cap) return 0;
            memcpy(out, line + k + 1, v);
            out[v] = '\0';
            return 1;
        }
        line += n + (line[n] == '\n');
    }
    return 0;
}

/* usage.cfg: the consent, the ID once there is one and what the last "settings" told (`told` 0: nothing) */
static void write_consent(const char *id, uint32_t told)
{
    char text[96], settings[24] = "";
    if (told != 0) snprintf(settings, sizeof settings, "settings=%08x\n", (unsigned)told);
    snprintf(text, sizeof text, "share=1\n%s%s%s%s", id ? "id=" : "", id ? id : "", id ? "\n" : "", settings);
    write_text(CONSENT_FILE, text);
}

static uint32_t settings_told(void)
{
    char text[128], value[12];
    read_text(CONSENT_FILE, text, sizeof text);
    return value_of(text, "settings", value, sizeof value) ? (uint32_t)strtoul(value, NULL, 16) : 0;
}

int port_usage_new_install(void)
{
    static const char *const SETTINGS[] = { "port.cfg", "stock.cfg", "restored.cfg", "restomod.cfg", "extras.cfg", "config.dat", NULL };
    for (const char *const *name = SETTINGS; *name != NULL; name++)
        if (platform_user_file_exists(*name)) return 0;
    return 1;
}

/* usage.cfg's own word */
static int consented(void)
{
    char text[128], value[8];
    read_text(CONSENT_FILE, text, sizeof text);
    return value_of(text, "share", value, sizeof value) && strcmp(value, "1") == 0;
}

/* and not with update_check off: the one control writes both, so they differ only in files changed by hand, and Off wins */
int port_usage_enabled(void) { return consented() && port_extras_load().update_check; }

int port_usage_id(char out[USAGE_ID_LEN + 1])
{
    char text[128];
    read_text(CONSENT_FILE, text, sizeof text);
    if (value_of(text, "id", out, USAGE_ID_LEN + 1) && usage_id_ok(out)) return 1;
    out[0] = '\0';
    return 0;
}

/* a file gone: emptied first, so one that cannot be removed now says nothing any more */
static void discard(const char *name, const char *empty)
{
    if (!platform_user_file_exists(name)) return;
    write_text(name, empty);
    (void)platform_remove_user_file(name);
}

static void forget_queue(void)
{
    sending = 0;
    discard(QUEUE_FILE, "");
}

/* what was counted for this session, which must not go out under a later consent or another ID */
static void forget_session(void)
{
    started_at = 0;
    races = link_races = net_tries = 0;
    usage_counts_reset();
}

/* the queue's text; 0 when it is there and cannot be read now, so that nothing is written over it (one too long to be ours reads as empty) */
static int read_queue(char *out, size_t cap)
{
    size_t size = 0;
    uint8_t *const data = platform_read_user_file(QUEUE_FILE, &size);
    const size_t n = data != NULL && size < cap ? size : 0;
    if (n > 0) memcpy(out, data, n);
    out[n] = '\0';
    if (data != NULL) platform_free_file(data);
    return data != NULL || !platform_user_file_exists(QUEUE_FILE);
}

static int lines_of(const char *text)
{
    int n = 0;
    for (; *text != '\0'; text++) n += *text == '\n';
    return n;
}

static void forget_mark(void)
{
    mark[0] = '\0';
    discard(RUNNING_FILE, "");
}

void port_usage_set_enabled(int on)
{
    if (on) {
        if (!consented()) write_consent(NULL, 0);
        return;
    }
    discard(CONSENT_FILE, "share=0\n");
    forget_queue();
    forget_mark();
    forget_session();
}

void port_usage_new_id(void)
{
    if (consented()) write_consent(NULL, 0);   /* the settings are told again under the next one */
    forget_queue();
    forget_session();
}

/* 1 when events are kept: consent, and a build that counts */
static int keeping(void)
{
    char version[40];
    return ports != NULL && api_version(version, sizeof version) && port_usage_enabled();
}

static void keep(const char *line)
{
    static char old[USAGE_QUEUE_MAX], now[USAGE_QUEUE_MAX];
    if (!read_queue(old, sizeof old)) return;
    (void)usage_queue_add(old, line, now, sizeof now);
    write_text(QUEUE_FILE, now);
    /* what the queue's limit trimmed was its oldest, which may be out with a post: those are not there to be taken off at its answer */
    const int trimmed = lines_of(old) + 1 - lines_of(now);
    sending = trimmed < sending ? sending - trimmed : 0;
}

void port_usage_where(const char *where, const char *track, const char *mode)
{
    char version[40], text[sizeof mark];
    port_usage_poll();   /* a race starting or over: what the server has leaves the queue now, not only at a good end */
    if (!keeping() || !api_version(version, sizeof version)) return;
    snprintf(text, sizeof text, "where=%s\nversion=%s\n%s%s%s%s%s%s", where, version, track ? "track=" : "", track ? track : "",
             track ? "\n" : "", mode ? "mode=" : "", mode ? mode : "", mode ? "\n" : "");
    if (strcmp(text, mark) == 0) return;
    memcpy(mark, text, strlen(text) + 1);
    write_text(RUNNING_FILE, mark);
}

void port_usage_start(void)
{
    if (!port_usage_enabled()) {   /* the switch Off: nothing waits, whoever turned it off */
        forget_queue();
        forget_mark();
        return;
    }
    if (!keeping()) return;
    char text[sizeof mark];
    read_text(RUNNING_FILE, text, sizeof text);
    if (text[0] != '\0') {
        char where[12], version[40], track[24], mode[16], line[USAGE_LINE_MAX];
        const int has_where = value_of(text, "where", where, sizeof where);
        const int has_version = value_of(text, "version", version, sizeof version);
        const UsageCrash c = { has_where ? where : NULL, has_version ? version : NULL,
                               value_of(text, "track", track, sizeof track) ? track : NULL,
                               value_of(text, "mode", mode, sizeof mode) ? mode : NULL };
        if (usage_line_crash(line, sizeof line, ports->now(), &c) > 0) keep(line);
    }
    mark[0] = '\0';
    port_usage_where("menu", NULL, NULL);
}

void port_usage_session_start(const UsageSessionStart *s)
{
    char line[USAGE_LINE_MAX];
    if (!keeping()) return;
    started_at = ports->now();
    races = 0;
    if (usage_line_session_start(line, sizeof line, started_at, s) > 0) keep(line);
}

void port_usage_race_end(const UsageRaceEnd *r)
{
    char line[USAGE_LINE_MAX];
    UsageRaceEnd race = *r;
    if (!keeping()) return;
    if (race.net != NULL) race.net_seq = ++link_races;
    races++;
    if (usage_line_race_end(line, sizeof line, ports->now(), &race) > 0) keep(line);
}

void port_usage_link_opened(void) { link_races = 0; }

void port_usage_net_try(const char *role, const char *result, const char *found)
{
    char line[USAGE_LINE_MAX];
    if (!keeping() || net_tries >= USAGE_NET_TRIES) return;
    if (usage_line_net_try(line, sizeof line, ports->now(), role, result, found) == 0) return;
    net_tries++;
    keep(line);
}

void port_usage_wizard(const UsageWizard *w)
{
    char line[USAGE_LINE_MAX];
    if (keeping() && usage_line_wizard(line, sizeof line, ports->now(), w) > 0) keep(line);
}

void port_usage_settings(const char *mode, const char *const *keys, int count)
{
    static char line[USAGE_LINE_MAX];
    if (!keeping() || usage_line_settings(line, sizeof line, 0, mode, keys, count) == 0) return;
    uint32_t print = 2166136261u;   /* FNV-1a of the line without its time */
    for (const char *c = line; *c != '\0'; c++) print = (print ^ (uint8_t)*c) * 16777619u;
    if (print == 0) print = 1;
    if (print == settings_told()) return;
    if (usage_line_settings(line, sizeof line, ports->now(), mode, keys, count) == 0) return;
    keep(line);
    char id[USAGE_ID_LEN + 1];
    write_consent(port_usage_id(id) ? id : NULL, print);
}

void port_usage_session_end(void)
{
    if (!keeping()) return;
    char line[USAGE_LINE_MAX];
    const int64_t at = ports->now();
    const UsageCounts n = usage_counts();
    const UsageSessionEnd e = { .seconds = at - started_at, .races = races, .screens = n.screens, .replays_seen = n.replays_seen,
                                .replays_saved = n.replays_saved, .update = n.update };
    if (started_at != 0 && usage_line_session_end(line, sizeof line, at, &e) > 0) keep(line);
    started_at = 0;
    forget_mark();
}

int port_usage_session_wanted(void) { return keeping() && started_at == 0; }

void port_usage_done(int on, void (*save)(void *ctx), void *ctx, void (*begin_session)(void))
{
    port_usage_set_enabled(on);
    if (save != NULL) save(ctx);
    if (begin_session != NULL && port_usage_session_wanted()) begin_session();
}

int port_usage_sending(void) { return sending > 0; }

void port_usage_leaving(void)
{
    if (sending == 0 || ports == NULL) return;
    port_usage_poll();   /* an answer that has come is logged by it, as a status */
    if (sending > 0) port_log("usage: sent, no answer before exit\n");
}

void port_usage_send(void)
{
    static char queue[USAGE_QUEUE_MAX], body[USAGE_BODY_MAX + 1];
    char version[40], id[USAGE_ID_LEN + 1];
    /* one post at a time, one whose answer nobody wants any more (a new ID) too */
    if (sending > 0 || !keeping() || ports->answer() < 0 || !api_version(version, sizeof version)) return;
    read_text(QUEUE_FILE, queue, sizeof queue);
    if (queue[0] == '\0') return;
    if (!port_usage_id(id)) {
        uint8_t random[16];
        if (!ports->random(random)) return;
        usage_id_format(random, id);
        write_consent(id, settings_told());
    }
    const int lines = usage_batch(queue, id, version, UPDATE_API_PLATFORM, platform_user_file_exists(INTERNAL_FILE), body, sizeof body);
    if (lines == 0) return;
    sending = lines;
    ports->send(body);
}

void port_usage_poll(void)
{
    if (sending == 0 || ports == NULL) return;
    const int status = ports->answer();
    if (status < 0) return;
    if (status > 0) port_log("usage: sent, status %d\n", status);   /* the post's HTTP status and nothing else: never its body or the ID */
    else port_log("usage: sent, no answer\n");
    if (usage_reply_drops(status)) {
        static char queue[USAGE_QUEUE_MAX];
        if (read_queue(queue, sizeof queue)) write_text(QUEUE_FILE, usage_queue_after(queue, sending));
    }
    sending = 0;
}

int usage_run_keeps(const char *no_send, const char *dry)
{
    return no_send == NULL || no_send[0] == '\0' || (dry != NULL && dry[0] != '\0');
}
