/* See mod_store.h. */
#include "game/sys/mod_store.h"

#include "formats/mod_check.h"
#include "formats/mod_expand.h"
#include "formats/mod_install.h"
#include "formats/zip.h"
#include "game/platform/platform.h"
#include "game/sys/car_pieces.h"
#include "game/sys/data_folder.h"
#include "game/sys/edition_file.h"
#include "game/sys/tournament_file.h"
#include "game/sys/mod_set.h"
#include "game/sys/piece_print.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/sys/track_pieces.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

enum { REL_MAX = 600, EDITION_IDS_MAX = 256 };   /* EDITION_IDS_MAX: the editions mod_store_used_in reads at most */

static int refuse(char *why, size_t cap, const char *format, ...) __attribute__((format(printf, 3, 4)));
static int refuse(char *why, size_t cap, const char *format, ...)
{
    if (why != NULL && cap > 0) {
        va_list ap;
        va_start(ap, format);
        vsnprintf(why, cap, format, ap);
        va_end(ap);
    }
    return 0;
}

/* ---- reading */

/* the zip at `path`, at most ZIP_MAX_SIZE bytes; NULL with `why` set */
static uint8_t *read_zip(const char *path, size_t *size, char *why, size_t cap)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return refuse(why, cap, "%s cannot be read", path), NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0) n = ftell(f);
    uint8_t *data = NULL;
    if (n < 0 || (unsigned long)n > ZIP_MAX_SIZE) refuse(why, cap, "%s is not a zip of up to %u MB", path, (unsigned)(ZIP_MAX_SIZE >> 20));
    else if (fseek(f, 0, SEEK_SET) != 0 || (data = malloc(n > 0 ? (size_t)n : 1)) == NULL || fread(data, 1, (size_t)n, f) != (size_t)n)
        free(data), data = NULL, refuse(why, cap, "%s cannot be read", path);
    fclose(f);
    *size = data != NULL ? (size_t)n : 0;
    return data;
}

/* the card of the mod installed at `rel` into `out`: 1, or 0 when it has none (or one that does not read) */
static int card_at(const char *rel, ModInfo *out)
{
    char path[REL_MAX];
    snprintf(path, sizeof path, "%s/mod.ini", rel);
    size_t size = 0;
    uint8_t *text = platform_user_read_file_at(path, &size);
    if (text == NULL) return 0;
    char why[160];
    const int ok = mod_ini_parse(text, size, out, why, sizeof why);
    platform_free_file(text);
    return ok;
}

static void date_of(time_t t, char out[MOD_INSTALL_DATE + 1])
{
    struct tm tm;
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    snprintf(out, MOD_INSTALL_DATE + 1, "%04d%02d%02d-%02d%02d%02d", (tm.tm_year + 1900) % 10000, (tm.tm_mon + 1) % 100, tm.tm_mday % 100,
             tm.tm_hour % 100, tm.tm_min % 100, tm.tm_sec % 100);
}

/* port (dep59 step 4): installing only makes a mod available; the folders in effect (mod_set.h) are worked out again, for the edition
 * in use may name it */
static void folders_follow(void) { port_settings_forget(); }

/* ---- backups */

/* the backups of `id` past the last MOD_BACKUPS_KEPT removed */
static void trim_backups(const char *id, int keep)
{
    int count = 0;
    char **names = platform_user_list_dirs("mods_backup", &count);
    int drop[256];
    const int n = mod_backups_to_drop(id, (const char *const *)names, count, keep, drop, 256);
    for (int i = 0; i < n; i++) {
        char rel[REL_MAX];
        snprintf(rel, sizeof rel, "mods_backup/%s", names[drop[i]]);
        if (!platform_user_remove_tree(rel)) port_log("mods: the old backup %s could not be removed\n", rel);
    }
    platform_free_names(names);
}

static int newest_backup(const char *id, char *out, size_t cap);

/* the time to name the next backup of `id` with: now, or the second after its newest one's. The names' dates say which left last (Previous
 * version), and two in one second would order by their versions; a clock set back would put the new one among the old */
static time_t backup_time(const char *id)
{
    const time_t now = time(NULL);
    char rel[REL_MAX];
    if (!newest_backup(id, rel, sizeof rel)) return now;
    const size_t n = strlen(rel);
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    if (n < MOD_INSTALL_DATE || sscanf(rel + n - MOD_INSTALL_DATE, "%4d%2d%2d-%2d%2d%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour,
                                      &tm.tm_min, &tm.tm_sec) != 6)
        return now;
    tm.tm_year -= 1900, tm.tm_mon -= 1, tm.tm_isdst = -1;
    const time_t newest = mktime(&tm);
    return newest >= now ? newest + 1 : now;
}

/* `rel` (an installed mod's folder, its card `card`) moved to a new backup of its own; its path in `out` */
static int back_up(const char *rel, const ModInfo *card, char *out, size_t out_cap, char *why, size_t cap)
{
    ModCheck as_new;
    memset(&as_new, 0, sizeof as_new);
    as_new.info = *card;
    ModInstallPlan p;
    const time_t now = backup_time(card->id);
    for (int s = 0; s < 120; s++) {   /* a name of its own: two in one second take the next */
        char date[MOD_INSTALL_DATE + 1];
        date_of(now + s, date);
        mod_install_plan(&as_new, card, 0, date, &p);
        if (p.kind == MOD_INSTALL_REFUSED) return refuse(why, cap, "%s", p.why);
        if (!platform_user_exists(p.backup)) break;
    }
    if (!platform_user_mkdirs("mods_backup")) return refuse(why, cap, "the folder mods_backup cannot be made");
    if (!platform_user_rename(rel, p.backup)) return refuse(why, cap, "%s cannot be moved to %s", rel, p.backup);
    snprintf(out, out_cap, "%s", p.backup);
    return 1;
}

/* ---- install */

static int unpack(const uint8_t *zip, size_t size, const ModCheck *c, const char *staging, char *why, size_t cap)
{
    ZipArchive z;
    if (zip_open(zip, size, &z) != ZIP_OK) return refuse(why, cap, "the zip cannot be read again");
    int ok = platform_user_mkdirs(staging) ? 1 : refuse(why, cap, "the folder %s cannot be made", staging);
    for (size_t i = 0; i < c->entry_count && ok; i++) {
        char rel[REL_MAX], dir[REL_MAX];
        const char *path = strcasecmp(c->entries[i].path, "mod.ini") == 0 ? "mod.ini" : c->entries[i].path;   /* the card as the game reads it */
        snprintf(rel, sizeof rel, "%s/%s", staging, path);
        snprintf(dir, sizeof dir, "%s", rel);
        *strrchr(dir, '/') = '\0';
        uint8_t *data = NULL;
        size_t n = 0;
        const ZipResult r = zip_extract(&z, c->entries[i].index, &data, &n);   /* its CRC checked */
        if (r != ZIP_OK) ok = refuse(why, cap, "%s: %s", c->entries[i].path, zip_result_text(r));
        else if (!platform_user_mkdirs(dir) || !platform_user_write_file_at(rel, data, n)) ok = refuse(why, cap, "%s cannot be written", rel);
        free(data);
    }
    zip_close(&z);
    return ok;
}

int mod_store_paths_fit(const ModCheck *c, const char *user_dir, const char *folder, int limit, char *why, size_t why_cap)
{
    if (limit <= 0) return 1;
    size_t worst = 0, at = 0;
    const size_t head = strlen(user_dir) + 1 + strlen(folder) + 1;   /* "<user>/<folder>/" */
    for (size_t i = 0; i < c->entry_count; i++) {
        const size_t n = head + strlen(c->entries[i].path);
        if (n > worst) worst = n, at = i;
    }
    if (worst <= (size_t)limit) return 1;
    return refuse(why, why_cap, "%s would be installed at %zu characters (%s/%s/%s) and Windows keeps paths under %d: shorten the names of its folders and files by at least %zu", c->entries[at].path, worst,
                  user_dir, folder, c->entries[at].path, limit, worst - (size_t)limit);
}

/* the longest of the three places a mod's files live while it is installed (the staging folder, the backup, the target) must keep to the limit */
static int paths_fit_all(const ModCheck *c, const ModInstallPlan *p, char *why, size_t cap)
{
    char user[1024];
    if (MOD_STORE_PATH_LIMIT <= 0 || !platform_user_dir(user, sizeof user)) return 1;
    size_t n = strlen(user);
    while (n > 0 && (user[n - 1] == '/' || user[n - 1] == '\\')) user[--n] = '\0';
    const char *const folders[3] = { p->staging, p->backup, p->target };
    for (int i = 0; i < 3; i++)
        if (folders[i][0] != '\0' && !mod_store_paths_fit(c, user, folders[i], MOD_STORE_PATH_LIMIT, why, cap)) return 0;
    return 1;
}

/* the plan for `c` against what mods/<id> holds today, a backup name of its own; 0 with `why` when refused */
static int plan_for(const ModCheck *c, ModInfo *installed, int *has_card, ModInstallPlan *p, char *why, size_t cap)
{
    char target[REL_MAX];
    snprintf(target, sizeof target, "mods/%s", mod_ini_id_ok(c->info.id) ? c->info.id : "-");
    if (platform_user_exists("mods") && !platform_user_is_dir("mods")) return refuse(why, cap, "mods in the player's folder is not a folder");
    const int there = platform_user_exists(target);
    if (there && !platform_user_is_dir(target)) return refuse(why, cap, "%s is not a folder: it is not replaced", target);
    *has_card = there && card_at(target, installed);
    const time_t now = backup_time(c->info.id);
    for (int s = 0; s < 120; s++) {
        char date[MOD_INSTALL_DATE + 1];
        date_of(now + s, date);
        mod_install_plan(c, *has_card ? installed : NULL, there && !*has_card, date, p);
        if (p->kind == MOD_INSTALL_REFUSED) return refuse(why, cap, "%s", p->why);
        if (p->backup[0] == '\0' || !platform_user_exists(p->backup)) return paths_fit_all(c, p, why, cap);
    }
    return refuse(why, cap, "no free name for the backup of %s", target);
}

/* 1 when every file of the zip is in `target` with the bytes it has in `staging` (the unpacked zip) */
static int same_files(const ModCheck *c, const char *staging, const char *target)
{
    for (size_t i = 0; i < c->entry_count; i++) {
        const char *name = strcasecmp(c->entries[i].path, "mod.ini") == 0 ? "mod.ini" : c->entries[i].path;   /* as unpack wrote it */
        char fresh[REL_MAX], held[REL_MAX];
        snprintf(fresh, sizeof fresh, "%s/%s", staging, name);
        snprintf(held, sizeof held, "%s/%s", target, name);
        size_t fresh_size = 0, held_size = 0;
        uint8_t *a = platform_user_read_file_at(fresh, &fresh_size), *b = platform_user_read_file_at(held, &held_size);
        const int same = a != NULL && b != NULL && fresh_size == held_size && memcmp(a, b, fresh_size) == 0;
        if (a != NULL) platform_free_file(a);
        if (b != NULL) platform_free_file(b);
        if (!same) return 0;
    }
    return 1;
}

static char cd_dir[1200];   /* "" = none */

void mod_store_set_cd(const char *dir)
{
    if (snprintf(cd_dir, sizeof cd_dir, "%s", dir != NULL ? dir : "") >= (int)sizeof cd_dir) cd_dir[0] = '\0';
}

/* mod_expand's ModCdRead over the CD folder: a malloc'd copy of the file, or NULL */
static uint8_t *cd_read(void *ctx, const char *path, size_t *size)
{
    (void)ctx;
    char full[1600];
    if (snprintf(full, sizeof full, "%s/%s", cd_dir, path) >= (int)sizeof full) return NULL;
    uint8_t *data = platform_read_data_file(full, size);   /* a mod in effect may have its own copy of the file */
    if (data == NULL) return NULL;
    uint8_t *copy = malloc(*size > 0 ? *size : 1);
    if (copy != NULL) memcpy(copy, data, *size);
    platform_free_file(data);
    return copy;
}

/* port (BYTES-685): an Edition or a tournament as a mod is checked (mod_check.h) but no player can install one yet: 0 with `why` */
static int installable(int type, char *why, size_t cap)
{
    if ((type != MOD_TYPE_EDITION && type != MOD_TYPE_TOURNAMENT) || edition_mods_on()) return 1;
    return refuse(why, cap, "this version of the game does not install editions or tournaments as mods yet");
}

/* the zip at `path`, made whole when it is a format 2 one, and checked: 1 and `*zip` (free it) and `c` (mod_check_free it) */
static int checked(const char *path, uint8_t **zip, size_t *size, ModCheck *c, char *why, size_t why_cap)
{
    *zip = read_zip(path, size, why, why_cap);
    if (*zip == NULL) return 0;
    uint8_t *made = NULL;   /* a format 2 mod: the zip with its CD files made and patched in */
    size_t made_size = 0;
    int ok = mod_expand(*zip, *size, cd_dir[0] != '\0' ? cd_read : NULL, NULL, &made, &made_size, why, why_cap);
    if (ok && made != NULL) {
        free(*zip);
        *zip = made;
        *size = made_size;
    }
    ok = ok && mod_check_zip(*zip, *size, c, why, why_cap);
    if (ok && !installable(c->info.type, why, why_cap)) ok = 0, mod_check_free(c);
    if (!ok) free(*zip), *zip = NULL;
    return ok;
}

int mod_store_check(const char *zip_path, ModInfo *info_out, char *why, size_t why_cap)
{
    size_t size = 0;
    uint8_t *zip = NULL;
    ModCheck c;
    if (!checked(zip_path, &zip, &size, &c, why, why_cap)) return 0;
    *info_out = c.info;
    mod_check_free(&c);
    free(zip);
    return 1;
}

int mod_store_missing_needs(const char *zip_path, ModNeeds *missing, char *why, size_t why_cap)
{
    missing->count = 0;
    size_t size = 0;
    uint8_t *zip = NULL;
    ModCheck c;
    if (!checked(zip_path, &zip, &size, &c, why, why_cap)) return 0;
    int ok = 1;
    ZipArchive z;
    if (zip_open(zip, size, &z) != ZIP_OK) ok = refuse(why, why_cap, "the zip cannot be read");
    else {
        for (size_t i = 0; ok && i < c.entry_count; i++) {
            if (strcasecmp(c.entries[i].path, "mod.ini") != 0) continue;
            uint8_t *card = NULL;
            size_t n = 0;
            const ZipResult r = zip_extract(&z, c.entries[i].index, &card, &n);
            static ModNeeds needs;
            if (r != ZIP_OK) ok = refuse(why, why_cap, "%s: %s", c.entries[i].path, zip_result_text(r));
            else mod_ini_needs(card, n, &needs);
            for (int k = 0; ok && k < needs.count; k++) {
                char rel[REL_MAX];
                snprintf(rel, sizeof rel, "mods/%s", needs.id[k]);
                ModInfo there;
                if (!platform_user_is_dir(rel) || !card_at(rel, &there)) memcpy(missing->id[missing->count++], needs.id[k], sizeof missing->id[0]);
            }
            free(card);
        }
        zip_close(&z);
    }
    mod_check_free(&c);
    free(zip);
    return ok;
}

int mod_store_check_no_cd(const char *zip_path, ModInfo *info_out, size_t *cd_files, char *why, size_t why_cap)
{
    size_t size = 0;
    uint8_t *zip = read_zip(zip_path, &size, why, why_cap);
    if (zip == NULL) return 0;
    const int ok = mod_check_no_cd(zip, size, CD_FILES, CD_FILES_COUNT, info_out, cd_files, why, why_cap);   /* nothing is installed: the catalogue checks recipes too */
    free(zip);
    return ok;
}

static int rules_changed;   /* by the last install */

int mod_store_rules_changed(void) { return rules_changed; }

/* the print of the car or track piece in the player's folder `rel`, none for another kind of mod */
static void print_in(int type, const char *rel, uint8_t out[PIECE_PRINT_SIZE])
{
    char user[1024], dir[1024 + REL_MAX];
    memset(out, 0, PIECE_PRINT_SIZE);
    if (!platform_user_dir(user, sizeof user)) return;
    snprintf(dir, sizeof dir, "%s%s", user, rel);
    if (type == MOD_TYPE_CAR) car_pieces_print_of(dir, out);
    else if (type == MOD_TYPE_TRACK) track_pieces_print_of(dir, out);
}

/* The mods are changed by one program at a time (two Managers, or one and `tnfs --install`, would unpack into the same staging folder): held from
 * the plan to the last rename. 1 with `*lock` (NULL where mods/ cannot be made: the caller's own checks say why), 0 with `why` when another
 * program does not end in a while. */
static int hold_mods(DataFolderLock **lock, char *why, size_t cap)
{
    enum { WAIT_MS = 5000 };
    char user[1024], dir[1024 + REL_MAX];
    *lock = NULL;
    if (!platform_user_mkdirs("mods/.staging") || !platform_user_dir(user, sizeof user)) return 1;
    snprintf(dir, sizeof dir, "%smods/.staging", user);
    *lock = data_folder_lock_alone_wait(dir, WAIT_MS);
    return *lock != NULL ? 1 : refuse(why, cap, "another window of the game or the Manager is changing the mods: try again when it ends");
}

/* port (BYTES-685): an Edition or tournament mod goes in only over no file of the player's of its id, and with everything it needs there */
static int player_has_it(const ModInfo *m, char *why, size_t cap)
{
    if (m->type != MOD_TYPE_EDITION && m->type != MOD_TYPE_TOURNAMENT) return 0;
    const int edition = m->type == MOD_TYPE_EDITION;
    char rel[REL_MAX];
    snprintf(rel, sizeof rel, "%s/%s.ini", edition ? "editions" : "tournaments", m->id);
    if (!platform_user_exists(rel) && (edition || !tournament_is_ours(m->id))) return 0;
    refuse(why, cap, "there is already %s called %s", edition ? "an edition" : "a tournament", m->id);
    return 1;
}

static int needs_met(const char *folder, char *why, size_t cap)
{
    char path[REL_MAX];
    snprintf(path, sizeof path, "%s/mod.ini", folder);
    size_t size = 0;
    uint8_t *text = platform_user_read_file_at(path, &size);
    static ModNeeds needs;
    if (text == NULL) return refuse(why, cap, "what it needs cannot be read");
    mod_ini_needs(text, size, &needs);
    platform_free_file(text);
    char missing[120] = "";
    for (int i = 0; i < needs.count; i++) {
        char rel[REL_MAX];
        snprintf(rel, sizeof rel, "mods/%s", needs.id[i]);
        ModInfo card;
        if (card_at(rel, &card) && strcmp(card.id, needs.id[i]) == 0) continue;
        const size_t at = strlen(missing);
        snprintf(missing + at, sizeof missing - at, "%s%s", at > 0 ? ", " : "", needs.id[i]);
    }
    return missing[0] == '\0' ? 1 : refuse(why, cap, "install what it needs first: %s", missing);
}

/* mod_store_install_outcome with the zip checked and the mods held */
static int install_checked(const uint8_t *zip, size_t size, const ModCheck *c, ModInfo *info_out, char *old_out, size_t old_cap, ModStoreOutcome *outcome, char *why,
                           size_t why_cap)
{
    ModInfo installed;
    int has_card = 0;
    ModInstallPlan p = { 0 };
    if (player_has_it(&c->info, why, why_cap)) return 0;
    int ok = plan_for(c, &installed, &has_card, &p, why, why_cap);
    const int planned = ok;   /* only a plan made names a staging folder to clean */
    if (ok && (!platform_user_mkdirs("mods/.staging") || !platform_user_remove_tree(p.staging)))   /* one left by a run that stopped */
        ok = refuse(why, why_cap, "the folder mods/.staging cannot be made ready");
    ok = ok && unpack(zip, size, c, p.staging, why, why_cap);
    if (ok && (c->info.type == MOD_TYPE_EDITION || c->info.type == MOD_TYPE_TOURNAMENT)) ok = needs_met(p.staging, why, why_cap);
    const int changed = ok && p.kind == MOD_INSTALL_SAME && !same_files(c, p.staging, p.target);   /* before the folder is moved away */
    const int update = ok && p.backup[0] != '\0';
    uint8_t before[PIECE_PRINT_SIZE] = { 0 };
    if (update) print_in(c->info.type, p.target, before);
    if (update) {
        ok = platform_user_mkdirs("mods_backup") && platform_user_rename(p.target, p.backup);
        if (!ok) refuse(why, why_cap, "%s cannot be moved to %s", p.target, p.backup);
    }
    if (ok && !platform_user_rename(p.staging, p.target)) {
        ok = refuse(why, why_cap, "%s cannot be put in place", p.target);
        if (update && !platform_user_rename(p.backup, p.target)) port_log("mods: %s could not be put back from %s\n", p.target, p.backup);
    }
    if (planned && !platform_user_remove_tree(p.staging)) port_log("mods: %s could not be removed\n", p.staging);
    if (ok) {
        if (update) {
            uint8_t after[PIECE_PRINT_SIZE];
            print_in(c->info.type, p.target, after);
            rules_changed = piece_print_changed(before, after);
            trim_backups(c->info.id, MOD_BACKUPS_KEPT);
        }
        folders_follow();
        if (info_out != NULL) *info_out = c->info;
        if (old_out != NULL && update) snprintf(old_out, old_cap, "%s", p.old_version);
        const ModStoreOutcome how = !update ? MOD_STORE_NEW : p.kind != MOD_INSTALL_SAME ? MOD_STORE_UPDATED : changed ? MOD_STORE_SAME_CHANGED : MOD_STORE_SAME;
        if (outcome != NULL) *outcome = how;
        if (how == MOD_STORE_NEW) port_log("mods: installed %s %s\n", c->info.id, c->info.version);
        else if (how == MOD_STORE_UPDATED) port_log("mods: updated %s %s\n", c->info.id, c->info.version);
        else port_log("mods: reinstalled %s %s (same version%s)\n", c->info.id, c->info.version, changed ? ", its files changed" : "");
    }
    return ok;
}

int mod_store_install_outcome(const char *zip_path, ModInfo *info_out, char *old_out, size_t old_cap, ModStoreOutcome *outcome, char *why,
                              size_t why_cap)
{
    if (info_out != NULL) memset(info_out, 0, sizeof *info_out);
    if (old_out != NULL && old_cap > 0) old_out[0] = '\0';
    if (outcome != NULL) *outcome = MOD_STORE_NEW;
    rules_changed = 0;
    size_t size = 0;
    uint8_t *zip = NULL;
    ModCheck c;
    if (!checked(zip_path, &zip, &size, &c, why, why_cap)) return 0;
    DataFolderLock *lock = NULL;
    const int ok = hold_mods(&lock, why, why_cap) && install_checked(zip, size, &c, info_out, old_out, old_cap, outcome, why, why_cap);
    data_folder_unlock(lock);
    mod_check_free(&c);
    free(zip);
    return ok;
}

int mod_store_install(const char *zip_path, ModInfo *info_out, char *old_out, size_t old_cap, char *why, size_t why_cap)
{
    return mod_store_install_outcome(zip_path, info_out, old_out, old_cap, NULL, why, why_cap);
}

/* ---- uninstall, restore, backups */

static int uninstall_held(const char *id, char *why, size_t why_cap)
{
    if (!mod_ini_id_ok(id)) return refuse(why, why_cap, "\"%.40s\" is not a mod's id", id);
    char target[REL_MAX], backup[REL_MAX];
    snprintf(target, sizeof target, "mods/%s", id);
    ModInfo card;
    if (!platform_user_is_dir(target)) return refuse(why, why_cap, "%s is not installed", id);
    if (!card_at(target, &card)) return refuse(why, why_cap, "%s has no mod.ini: it was not installed by the game, and is left alone", target);
    if (strcmp(card.id, id) != 0) return refuse(why, why_cap, "%s says it is %s: it was not installed by the game, and is left alone", target, card.id);
    if (!back_up(target, &card, backup, sizeof backup, why, why_cap)) return 0;
    trim_backups(id, MOD_BACKUPS_KEPT);
    folders_follow();   /* (the editions that name it are left as they are: they skip it) */
    port_log("mods: uninstalled %s, kept in %s\n", id, backup);
    return 1;
}

int mod_store_uninstall(const char *id, char *why, size_t why_cap)
{
    DataFolderLock *lock = NULL;
    const int ok = hold_mods(&lock, why, why_cap) && uninstall_held(id, why, why_cap);
    data_folder_unlock(lock);
    return ok;
}

/* the newest backup of `id` into `out`; 0 when it has none */
static int newest_backup(const char *id, char *out, size_t cap)
{
    int count = 0;
    char **names = platform_user_list_dirs("mods_backup", &count);
    int all[256];
    const int total = mod_backups_to_drop(id, (const char *const *)names, count, 0, all, 256);   /* every one, oldest first */
    if (total > 0) snprintf(out, cap, "mods_backup/%s", names[all[total - 1]]);
    platform_free_names(names);
    return total > 0;
}

static int restore_held(const char *id, char *why, size_t why_cap)
{
    if (!mod_ini_id_ok(id)) return refuse(why, why_cap, "\"%.40s\" is not a mod's id", id);
    char from[REL_MAX], target[REL_MAX], backup[REL_MAX];
    if (!newest_backup(id, from, sizeof from)) return refuse(why, why_cap, "%s has no backup", id);
    snprintf(target, sizeof target, "mods/%s", id);
    backup[0] = '\0';
    if (platform_user_exists(target)) {
        ModInfo card;
        if (!platform_user_is_dir(target) || !card_at(target, &card) || strcmp(card.id, id) != 0)
            return refuse(why, why_cap, "%s is there and was not installed by the game: it is not replaced", target);
        if (!back_up(target, &card, backup, sizeof backup, why, why_cap)) return 0;
    }
    if (!platform_user_mkdirs("mods") || !platform_user_rename(from, target)) {
        if (backup[0] != '\0' && !platform_user_rename(backup, target)) port_log("mods: %s could not be put back from %s\n", target, backup);
        return refuse(why, why_cap, "%s cannot be put back", from);
    }
    trim_backups(id, MOD_BACKUPS_KEPT);
    folders_follow();
    port_log("mods: restored %s from %s\n", id, from);
    return 1;
}

int mod_store_restore(const char *id, char *why, size_t why_cap)
{
    DataFolderLock *lock = NULL;
    const int ok = hold_mods(&lock, why, why_cap) && restore_held(id, why, why_cap);
    data_folder_unlock(lock);
    return ok;
}

int mod_store_drop_backups(const char *id, char *why, size_t why_cap)
{
    if (!mod_ini_id_ok(id)) return refuse(why, why_cap, "\"%.40s\" is not a mod's id", id);
    trim_backups(id, 0);
    char left[REL_MAX];
    return newest_backup(id, left, sizeof left) ? refuse(why, why_cap, "%s could not be removed", left) : 1;
}

/* ---- list */

static int backups_of(const char *id, char **names, int count)
{
    int drop[256];
    return mod_backups_to_drop(id, (const char *const *)names, count, 0, drop, 256);
}

/* 1 when the edition `e` names `id` among its tweaks, its cars or its tracks */
static int named(const Edition *e, const char *id)
{
    for (int i = 0; i < e->tweaks; i++)
        if (strcmp(e->tweak[i], id) == 0) return 1;
    for (int i = 0; i < e->cars; i++)
        if (strcmp(e->car[i], id) == 0) return 1;
    for (int i = 0; i < e->tracks; i++)
        if (strcmp(e->track[i], id) == 0) return 1;
    return 0;
}

int mod_store_list(ModStoreEntry *out, int cap)
{
    int count = 0, backups = 0, n = 0;
    char **names = platform_user_list_dirs("mods", &count);
    char **saved = platform_user_list_dirs("mods_backup", &backups);
    static Edition e;
    const int in_use = edition_active(&e) == 1;
    for (int k = 0; k < count && n < cap; k++) {   /* by id (the folders are sorted) */
        const char *id = names[k];
        if (!mod_ini_id_ok(id)) continue;
        char rel[REL_MAX];
        snprintf(rel, sizeof rel, "mods/%s", id);
        ModStoreEntry entry;
        memset(&entry, 0, sizeof entry);
        if (!platform_user_is_dir(rel) || !card_at(rel, &entry.info) || strcmp(entry.info.id, id) != 0) continue;
        entry.active = in_use && named(&e, id);
        entry.backups = backups_of(id, saved, backups);
        out[n++] = entry;
    }
    platform_free_names(names);
    platform_free_names(saved);
    return n;
}

/* why the folder `rel`, named `id`, is not in mod_store_list: 0 when it is */
static int unreadable(const char *rel, const char *id, char *why, size_t cap)
{
    char path[REL_MAX];
    snprintf(path, sizeof path, "%s/mod.ini", rel);
    size_t size = 0;
    uint8_t *text = platform_user_read_file_at(path, &size);
    if (text == NULL) {
        refuse(why, cap, "it has no mod.ini");
        return 1;
    }
    ModInfo card;
    const int ok = mod_ini_parse(text, size, &card, why, cap);
    platform_free_file(text);
    if (!ok) return 1;
    if (strcmp(card.id, id) == 0) return 0;
    refuse(why, cap, "its mod.ini says it is %s", card.id);
    return 1;
}

int mod_store_unreadable(ModStoreBroken *out, int cap)
{
    int count = 0, n = 0;
    char **names = platform_user_list_dirs("mods", &count);
    for (int k = 0; k < count && n < cap; k++) {   /* by id (the folders are sorted) */
        const char *id = names[k];
        if (!mod_ini_id_ok(id)) continue;
        char rel[REL_MAX];
        snprintf(rel, sizeof rel, "mods/%s", id);
        if (!platform_user_is_dir(rel) || !unreadable(rel, id, out[n].why, sizeof out[n].why)) continue;
        snprintf(out[n].id, sizeof out[n].id, "%s", id);
        n++;
    }
    platform_free_names(names);
    return n;
}

int mod_store_set_aside(const char *id, char *to, size_t to_cap, char *why, size_t why_cap)
{
    if (!mod_ini_id_ok(id)) return refuse(why, why_cap, "\"%.40s\" is not a mod's id", id);
    char from[REL_MAX], target[REL_MAX], reason[160];
    snprintf(from, sizeof from, "mods/%s", id);
    if (!platform_user_is_dir(from) || !unreadable(from, id, reason, sizeof reason))
        return refuse(why, why_cap, "%s is not a mod folder that cannot be read", from);
    snprintf(target, sizeof target, "mods_unreadable/%s", id);
    for (int n = 2; n < 100 && platform_user_exists(target); n++) snprintf(target, sizeof target, "mods_unreadable/%s-%d", id, n);
    if (!platform_user_mkdirs("mods_unreadable") || !platform_user_rename(from, target)) return refuse(why, why_cap, "%s cannot be moved to %s", from, target);
    folders_follow();
    port_log("mods: %s set aside in %s\n", id, target);
    snprintf(to, to_cap, "%s", target);
    return 1;
}

int mod_store_removed(ModStoreEntry *out, int cap)
{
    int backups = 0, n = 0;
    char **saved = platform_user_list_dirs("mods_backup", &backups);
    for (int k = 0; k < backups && n < cap; k++) {   /* each id once, from any of its backups (the folders are sorted) */
        char rel[REL_MAX], newest[REL_MAX];
        ModInfo card;
        snprintf(rel, sizeof rel, "mods_backup/%s", saved[k]);
        if (!platform_user_is_dir(rel) || !card_at(rel, &card) || !mod_ini_id_ok(card.id)) continue;
        int listed = 0;
        for (int i = 0; i < n && !listed; i++) listed = strcmp(out[i].info.id, card.id) == 0;
        snprintf(rel, sizeof rel, "mods/%s", card.id);
        if (listed || platform_user_is_dir(rel) || !newest_backup(card.id, newest, sizeof newest)) continue;
        ModStoreEntry entry;
        memset(&entry, 0, sizeof entry);
        if (!card_at(newest, &entry.info) || strcmp(entry.info.id, card.id) != 0) continue;
        entry.backups = backups_of(card.id, saved, backups);
        out[n++] = entry;
    }
    platform_free_names(saved);
    return n;
}

int mod_store_used_by(const char *id, char ids[][EDITION_ID_MAX + 1], int cap)
{
    static char all[EDITION_IDS_MAX][EDITION_ID_MAX + 1];
    static Edition e;
    if (id == NULL || !mod_ini_id_ok(id)) return 0;
    const int count = edition_list(all, EDITION_IDS_MAX);
    int used = 0;
    for (int k = 0; k < count; k++) {
        char why[160];
        if (!edition_load(all[k], &e, why, sizeof why)) continue;
        int names = named(&e, id);
        for (int i = 0; i < e.tracks && !names; i++) names = strcmp(e.track[i], id) == 0;
        if (!names) continue;
        if (used < cap) snprintf(ids[used], EDITION_ID_MAX + 1, "%s", all[k]);
        used++;
    }
    return used;
}

int mod_store_used_in(const char *id)
{
    return mod_store_used_by(id, NULL, 0);
}
