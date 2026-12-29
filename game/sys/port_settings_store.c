/* The port's settings files: the machine's port.cfg and the modes' files read, kept, written, chosen and reset (port_settings.h; split from port_settings.c by responsibility). */
#include "game/sys/port_settings.h"
#include "game/platform/platform.h"
#include "game/race/session_rules.h"
#include "game/race/weather.h"
#include "game/sys/port_extras.h"
#include "game/sys/port_log.h"
#include "game/sys/car_looks.h"
#include "game/sys/port_profile.h"
#include "game/viewer/screen_layout.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/sys/port_follow.h"
#include "game/sys/port_settings_private.h"

/* port.cfg: the mode's name and the machine's folder */
/* port (frame budget): the settings getters (port_car_tunnel_light ...) run per row of a drawn frame and each read port.cfg and the mode's file, parsed them, and made the user folder.
 * The two reads are kept until a writer here changes a file (settings_written): the values are the ones the files had when last written by the game. */
static struct {
    bool machine_have;
    PortSettings machine;
    bool mode_have[PROFILE_COUNT];
    PortSettings mode[PROFILE_COUNT];
} kept;

static uint32_t generation = 1;   /* port_follow.h: never 0, so a zeroed PortFollow is always behind */
static void (*forget_hook)(void);

void port_settings_on_forget(void (*hook)(void)) { forget_hook = hook; }

uint32_t port_settings_generation(void) { return generation; }

/* a file of settings was written or reset (or a test changed what the platform reads): the next read goes to the files, and every value kept from them is read again (port_follow.h) */
void port_settings_forget(void)
{
    generation = generation == UINT32_MAX ? 1 : generation + 1;
    memset(&kept.machine_have, 0, sizeof kept.machine_have);
    memset(kept.mode_have, 0, sizeof kept.mode_have);
    if (forget_hook != NULL) forget_hook();
}

static PortSettings machine_read(void)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(PORT_CFG_NAME, &size);
    if (data == NULL) return port_settings_defaults();
    const PortSettings s = port_settings_parse((const char *)data, size);
    platform_free_file(data);
    return s;
}

static PortSettings machine_load(void)
{
    if (!kept.machine_have) kept.machine = machine_read(), kept.machine_have = true;
    return kept.machine;
}

/* 1 when `text`'s line (up to its '=') names `key` */
static bool line_is(const char *line, size_t len, const char *key)
{
    const size_t k = strlen(key);
    return len > k && line[k] == '=' && memcmp(line, key, k) == 0;
}

int port_settings_mode_key(const char *key)
{
    static char settings[PORT_CFG_TEXT_MAX], extras[PORT_EXTRAS_TEXT_MAX];
    static bool made;
    if (!made) {   /* every key of the two, as their files write them */
        const PortSettings s = port_settings_defaults();
        const PortExtras e = port_extras_defaults();
        made = port_settings_format(&s, settings, sizeof settings) > 0 && port_extras_format(&e, extras, sizeof extras) > 0;
        if (!made) return 0;
    }
    if (key == NULL || key[0] == '\0' || !port_profile_key_free(PROFILE_RESTOMOD, key)) return 0;   /* the machine's */
    const size_t k = strlen(key);
    for (const char *text = settings; text != NULL; text = text == settings ? extras : NULL)
        for (const char *at = strstr(text, key); at != NULL; at = strstr(at + 1, key))
            if ((at == text || at[-1] == '\n') && at[k] == '=') return 1;
    return 0;
}

/* port.cfg's lines a save keeps (i192): the ones a player put there by hand, light_edit, light_engine and keys the game does not know, not the two it writes nor a mode's setting */
static bool kept_line(const char *line, size_t len)
{
    if (len == 0 || line_is(line, len, "profile") || line_is(line, len, "psx_dir")) return false;
    const char *eq = memchr(line, '=', len);
    char key[64];
    if (eq == NULL || (size_t)(eq - line) >= sizeof key) return true;
    memcpy(key, line, (size_t)(eq - line));
    key[eq - line] = '\0';
    return !port_settings_mode_key(port_profile_key_alias(key));
}

bool port_machine_save(int profile, const char *psx_dir)
{
    if (strpbrk(psx_dir, "\r\n") != NULL) {   /* a line end would write another key */
        port_log("settings: the PS1 folder has a line end, not saved\n");
        return false;
    }
    size_t had_size = 0;
    uint8_t *had = platform_read_user_file(PORT_CFG_NAME, &had_size);
    if (had == NULL) had_size = 0;
    const size_t room = PSX_DIR_MAX + 64 + had_size + 2;
    char *text = malloc(room);
    if (text == NULL) {
        if (had != NULL) platform_free_file(had);
        return false;
    }
    int n = snprintf(text, room, "profile=%s\npsx_dir=%s\n", port_profile_key((Profile)profile), psx_dir);
    for (size_t pos = 0; n > 0 && pos < had_size;) {   /* then the lines kept, as they were */
        const char *line = (const char *)had + pos;
        const uint8_t *end = memchr(had + pos, '\n', had_size - pos);
        size_t len = end != NULL ? (size_t)(end - (had + pos)) : had_size - pos;
        pos += len + 1;
        if (len > 0 && line[len - 1] == '\r') len--;
        if (!kept_line(line, len)) continue;
        memcpy(text + n, line, len);
        n += (int)len;
        text[n++] = '\n';
    }
    if (had != NULL) platform_free_file(had);
    const bool written = n > 0 && (size_t)n < room && platform_write_user_file(PORT_CFG_NAME, (const uint8_t *)text, (size_t)n);
    free(text);
    port_settings_forget();
    return written;
}

/* the values of mode `p`'s table, with the machine's own */
PortSettings port_mode_values(int p, const char *psx_dir)
{
    PortSettings s = port_profile_settings((Profile)p, port_settings_defaults());
    s.profile = p;
    const PortSettings machine = machine_load();
    s.light_edit = machine.light_edit;   /* the machine's, in every mode */
    s.light_engine = machine.light_engine;
    snprintf(s.psx_dir, sizeof s.psx_dir, "%s", psx_dir);
    return s;
}

static PortSettings mode_read(int profile)
{
    const PortSettings machine = machine_load();
    PortSettings s = port_mode_values(profile, machine.psx_dir);
    size_t size = 0;
    uint8_t *data = platform_read_user_file(port_profile_file((Profile)profile), &size);
    if (data == NULL) return s;
    port_profile_read_free((Profile)profile, (const char *)data, size, port_settings_take, &s);
    platform_free_file(data);
    return s;
}

PortSettings port_settings_of_profile(int profile)
{
    if (profile < 0 || profile >= PROFILE_COUNT) return mode_read(profile);
    if (!kept.mode_have[profile]) kept.mode[profile] = mode_read(profile), kept.mode_have[profile] = true;
    return kept.mode[profile];
}

/* whether `text` has a line starting with `key=` */
static bool names(const char *text, size_t size, const char *key)
{
    const size_t len = strlen(key);
    for (size_t pos = 0; pos < size; pos++) {
        const size_t start = pos;
        while (pos < size && text[pos] != '\n')
            pos++;
        const size_t line = pos - start;
        if (line > len && strncmp(text + start, key, len) == 0 && text[start + len] == '=')
            return true;
    }
    return false;
}

static int forced = -1;   /* port: the mode forced in memory (port_mode_force); -1 none */

static int run_profile = -1;   /* port (--mode): the mode of this run alone; -1 port.cfg's */
static char run_edition[EDITION_ID_MAX + 1];   /* port (--edition): the edition of this run alone; "" restomod.cfg's */

/* the edition= the run's edition reads as: "original" is the standard one, which has none */
static const char *run_edition_key(void) { return strcmp(run_edition, "original") == 0 ? "" : run_edition; }

void port_settings_run_mode(int profile, const char *edition)
{
    run_profile = profile >= 0 && profile < PROFILE_COUNT ? profile : -1;
    snprintf(run_edition, sizeof run_edition, "%s", edition != NULL ? edition : "");
    port_settings_forget();
}

bool port_settings_run_edition_is(const char *id)
{
    if (run_edition[0] != '\0' && strcmp(id, run_edition_key()) == 0) return true;
    if (run_edition[0] != '\0') {
        run_edition[0] = '\0';   /* another one: the player's own pick */
        port_settings_forget();   /* one restomod.cfg already holds is not written: what follows the settings is told here */
    }
    return false;
}

int port_settings_own_profile(void) { return run_profile >= 0 ? run_profile : machine_load().profile; }

int port_settings_profile(void) { return forced >= 0 ? forced : port_settings_own_profile(); }

PortSettings port_settings_load(void)
{
    PortSettings s = port_settings_of_profile(port_settings_profile());
    if (port_settings_profile() != port_settings_own_profile()) {   /* a forced mode: the window stays as the player has it */
        const PortSettings own = port_settings_of_profile(port_settings_own_profile());
        s.fullscreen = own.fullscreen, s.scale_integer = own.scale_integer;
    }
    if (s.profile == PROFILE_RESTOMOD && run_edition[0] != '\0') snprintf(s.edition, sizeof s.edition, "%s", run_edition_key());
    return s;
}

void port_mode_force(int p, const char *holder)
{
    if (p < 0 || p >= PROFILE_COUNT) return;
    forced = p;
    port_log("mode: %s forced by %s\n", port_profile_key((Profile)p), holder);
    port_settings_forget();
}

void port_mode_force_end(void)
{
    if (forced < 0) return;
    forced = -1;
    port_log("mode: back to %s\n", port_profile_key((Profile)port_settings_own_profile()));
    port_settings_forget();
}

bool port_settings_profile_chosen(void)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(PORT_CFG_NAME, &size);
    if (data == NULL) return false;
    const bool chosen = names((const char *)data, size, "profile");
    platform_free_file(data);
    return chosen;
}

/* port (dep59): the lines of `keep` that are car_looks.h's (the added car picked, its look), into `out`; their length. One that does not
 * fit is left out with a line in the log. */
static size_t kept_car_looks(const char *keep, char *out, size_t room)
{
    size_t n = 0;
    for (const char *p = keep; *p != '\0';) {
        const char *nl = strchr(p, '\n'), *end = nl != NULL ? nl : p + strlen(p);
        const char *eq = memchr(p, '=', (size_t)(end - p));
        char key[64];
        if (end > p && end[-1] == '\r') end--;
        if (eq != NULL && (size_t)(eq - p) < sizeof key) {
            memcpy(key, p, (size_t)(eq - p));
            key[eq - p] = '\0';
            const size_t len = (size_t)(end - p);
            if (car_looks_key(key) && n + len + 2 <= room) memcpy(out + n, p, len), n += len, out[n++] = '\n', out[n] = '\0';
            else if (car_looks_key(key)) port_log("settings: %s does not fit in %s, not kept\n", key, port_profile_file(PROFILE_RESTOMOD));
        }
        p = nl != NULL ? nl + 1 : end + strlen(end);
    }
    return n;
}

bool port_mode_write(const PortSettings *s, const PortExtras *e, const char *keep, int *dropped)
{
    const Profile p = (Profile)s->profile;
    const PortSettings base = port_mode_values(s->profile, s->psx_dir);
    const PortExtras extras_base = port_profile_extras(p, port_extras_defaults());
    char now[PORT_CFG_TEXT_MAX], was[PORT_CFG_TEXT_MAX], extras_now[PORT_EXTRAS_TEXT_MAX], extras_was[PORT_EXTRAS_TEXT_MAX];
    char out[PORT_CFG_TEXT_MAX + PORT_EXTRAS_TEXT_MAX];
    if (port_settings_format(s, now, sizeof now) == 0 || port_settings_format(&base, was, sizeof was) == 0 ||
        port_extras_format(e, extras_now, sizeof extras_now) == 0 || port_extras_format(&extras_base, extras_was, sizeof extras_was) == 0) return false;
    const long settings = port_profile_differences(p, was, now, keep, out, sizeof out, dropped);
    if (settings < 0) return false;
    const long extras = port_profile_differences(p, extras_was, extras_now, keep, out + settings, sizeof out - (size_t)settings, dropped);
    if (extras < 0) return false;
    size_t n = (size_t)settings + (size_t)extras;
    if (p == PROFILE_RESTOMOD && keep != NULL) n += kept_car_looks(keep, out + n, sizeof out - n);   /* port (dep59): not settings, kept as they were */
    if (n == 0) out[n++] = '\n';   /* nothing changed: an empty file, the mode's values */
    const bool written = platform_write_user_file(port_profile_file(p), (const uint8_t *)out, n);
    port_settings_forget();
    return written;
}

bool port_mode_save(const PortSettings *s, const PortExtras *e)
{
    size_t size = 0;
    uint8_t *data = platform_read_user_file(port_profile_file((Profile)s->profile), &size);
    char *keep = data != NULL ? malloc(size + 1) : NULL;
    if (keep != NULL) {
        memcpy(keep, data, size);
        keep[size] = '\0';
    }
    if (data != NULL) platform_free_file(data);
    int dropped = 0;
    const bool written = port_mode_write(s, e, keep, &dropped);
    free(keep);
    return written;   /* what was not free in the mode is in the log (port_profile_differences) */
}

/* a save while a mode is forced: fullscreen and scaling to the player's own mode's file, the rest to the forced one's */
static bool forced_save(const PortSettings *s)
{
    const PortSettings theirs = port_settings_of_profile(s->profile);
    PortSettings own = port_settings_of_profile(port_settings_own_profile());
    if (own.fullscreen != s->fullscreen || own.scale_integer != s->scale_integer) {
        own.fullscreen = s->fullscreen, own.scale_integer = s->scale_integer;
        const PortExtras own_extras = port_extras_of_profile(own.profile);
        if (!port_mode_save(&own, &own_extras)) return false;
    }
    PortSettings out = *s;
    out.fullscreen = theirs.fullscreen, out.scale_integer = theirs.scale_integer;
    const PortExtras e = port_extras_of_profile(out.profile);
    return port_mode_save(&out, &e);
}

bool port_settings_save(const PortSettings *s)
{
    const PortSettings machine = machine_load();
    if (s->profile != port_settings_profile()) {   /* a change of mode is port_profile_select's */
        port_log("settings: not saved: these are the settings of %s, the mode is %s\n", port_profile_key((Profile)s->profile), port_profile_key((Profile)port_settings_profile()));
        return false;
    }
    PortSettings out = *s;
    if (out.profile == PROFILE_RESTOMOD && run_edition[0] != '\0' && port_settings_run_edition_is(out.edition)) {   /* the run's: the file keeps its own */
        const PortSettings file = port_settings_of_profile(PROFILE_RESTOMOD);
        memcpy(out.edition, file.edition, sizeof out.edition);
    }
    if (port_settings_profile() != port_settings_own_profile()) return forced_save(&out);
    if (run_profile < 0) {
        if ((!port_settings_profile_chosen() || strcmp(out.psx_dir, machine.psx_dir) != 0) && !port_machine_save(out.profile, out.psx_dir)) return false;
    } else if (strcmp(out.psx_dir, machine.psx_dir) != 0 && !port_machine_save(machine.profile, out.psx_dir)) {   /* the run's mode is not the machine's */
        return false;
    }
    const PortExtras e = port_extras_load();
    return port_mode_save(&out, &e);
}

bool port_profile_select(int p)
{
    if (p < 0 || p >= PROFILE_COUNT) return false;
    port_settings_run_mode(-1, NULL);   /* the player's own pick ends the run's */
    return port_machine_save(p, machine_load().psx_dir);
}

bool port_profile_reset(int p)
{
    if (p < 0 || p >= PROFILE_COUNT) return false;
    static const uint8_t EMPTY[] = "\n";
    const bool written = platform_write_user_file(port_profile_file((Profile)p), EMPTY, 1);
    port_settings_forget();
    return written;
}

bool port_profile_reset_keeping_updates(int p)
{
    if (p < 0 || p >= PROFILE_COUNT) return false;
    const int saved = port_extras_of_profile(p).update_check;
    const bool written = port_profile_reset(p);
    port_updates_set_all(saved);
    return written;
}

void port_updates_set_all(int on)
{
    for (int p = 0; p < PROFILE_COUNT; p++) {
        PortSettings s = port_settings_of_profile(p);
        PortExtras e = port_extras_of_profile(p);
        if (e.update_check == (on != 0)) continue;
        s.profile = p;
        e.update_check = on != 0;
        if (!port_mode_save(&s, &e)) port_log("settings: update_check could not be saved in %s\n", port_profile_file((Profile)p));
    }
}
