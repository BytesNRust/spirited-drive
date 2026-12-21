/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "installed.h"

#include "game/platform/platform.h"
#include "game/sys/data_root.h"
#include "game/sys/edition_file.h"
#include "game/sys/mod_store.h"

const char *installed_state_key(int state)
{
    static const char *const KEYS[INSTALLED_STATES] = { "ok", "unreadable", "removed" };
    return KEYS[state >= 0 && state < INSTALLED_STATES ? state : INSTALLED_UNREADABLE];
}

// how many editions name the row's mod, and which, by the names a player gave them
static void used_by(InstalledRow *row)
{
    static char ids[INSTALLED_EDITIONS_MAX][EDITION_ID_MAX + 1];
    static Edition e;
    row->used = mod_store_used_by(row->id, ids, INSTALLED_EDITIONS_MAX);
    for (int k = 0; k < row->used && k < INSTALLED_EDITIONS_MAX; k++) {
        char why[160];
        if (!edition_load(ids[k], &e, why, sizeof why)) continue;
        if (row->editions[0] != '\0') SDL_strlcat(row->editions, ", ", sizeof row->editions);
        SDL_strlcat(row->editions, e.name, sizeof row->editions);
    }
}

static void from_card(InstalledRow *row, const ModStoreEntry *e, int state)
{
    SDL_zerop(row);
    SDL_strlcpy(row->id, e->info.id, sizeof row->id);
    SDL_strlcpy(row->name, e->info.name, sizeof row->name);
    SDL_strlcpy(row->version, e->info.version, sizeof row->version);
    SDL_strlcpy(row->author, e->info.author, sizeof row->author);
    SDL_strlcpy(row->licence, e->info.licence, sizeof row->licence);
    row->state = state;
    used_by(row);
    row->backups = e->backups;
}

int installed_list(InstalledRow *out, int cap)
{
    /* large: a card holds its text */
    static ModStoreEntry entries[INSTALLED_MAX];
    static ModStoreBroken broken[INSTALLED_MAX];
    const int ok = mod_store_list(entries, INSTALLED_MAX), bad = mod_store_unreadable(broken, INSTALLED_MAX);
    int n = 0;
    for (int i = 0, j = 0; (i < ok || j < bad) && n < cap; n++) { /* both by id */
        if (j >= bad || (i < ok && SDL_strcmp(entries[i].info.id, broken[j].id) < 0)) {
            from_card(&out[n], &entries[i++], INSTALLED_OK);
            continue;
        }
        SDL_zerop(&out[n]);
        SDL_strlcpy(out[n].id, broken[j].id, sizeof out[n].id);
        SDL_strlcpy(out[n].why, broken[j++].why, sizeof out[n].why);
        out[n].state = INSTALLED_UNREADABLE;
        used_by(&out[n]);
    }
    const int removed = mod_store_removed(entries, INSTALLED_MAX);
    for (int i = 0; i < removed && n < cap; i++) from_card(&out[n++], &entries[i], INSTALLED_REMOVED);
    return n;
}

/* why the zip was refused, with its file name: a player may have dropped the wrong one of several */
static void refused(InstallJob *job, const char *why)
{
    const char *name = job->path;
    for (const char *p = job->path; *p != '\0'; p++)
        if (*p == '/' || *p == '\\') name = p + 1;
    if (SDL_strstr(why, name) != NULL) SDL_snprintf(job->message, sizeof job->message, "%s", why);
    else SDL_snprintf(job->message, sizeof job->message, "%s: %s", name, why);
}

static int install_run(void *data)
{
    InstallJob *const job = (InstallJob *)data;
    ModInfo info;
    char old[MOD_INI_VERSION_MAX + 1], why[300];
    ModStoreOutcome how;
    const int ok = mod_store_install_outcome(job->path, &info, old, sizeof old, &how, why, sizeof why);
    if (ok) SDL_strlcpy(job->id, info.id, sizeof job->id);
    if (!ok)
        refused(job, why);
    else if (how == MOD_STORE_UPDATED)
        SDL_snprintf(job->message, sizeof job->message, "Updated %s from %s to %s.", info.name, old, info.version);
    else if (how == MOD_STORE_SAME)
        SDL_snprintf(job->message, sizeof job->message, "Reinstalled %s %s (same version).", info.name, info.version);
    else if (how == MOD_STORE_SAME_CHANGED)
        SDL_snprintf(job->message, sizeof job->message, "Reinstalled %s %s: its files changed but its version did not (raise version= in mod.ini).",
                     info.name, info.version);
    else
        SDL_snprintf(job->message, sizeof job->message, "Installed %s %s.", info.name, info.version);
    if (mod_store_rules_changed()) { /* in place of the last full stop */
        const size_t n = SDL_strlen(job->message);
        SDL_snprintf(job->message + n - 1, sizeof job->message - n + 1, ": its rules changed, new records start (the old ones are kept).");
    }
    SDL_SetAtomicInt(&job->done, 1);
    return 0;
}

/* the CD a format 2 mod takes files from, the one the game would take with no --data: the player's own copy, else a development build's original/ */
static int cd_found(char *cd, size_t cap)
{
    char user[1024], copy[1100] = "";
    if (platform_user_dir(user, sizeof user)) SDL_snprintf(copy, sizeof copy, "%sgamedata", user);
#ifdef TNFS_SOURCE_DIR
    const char *const dev = "original";
#else
    const char *const dev = NULL;
#endif
    return data_root_resolve(NULL, copy[0] != '\0' ? copy : NULL, dev, cd, cap) != DATA_ROOT_NEEDS_SETUP;
}

int installed_cd_dir(char *out, size_t cap)
{
    const int found = cd_found(out, cap);
    if (!found && cap > 0) out[0] = '\0';
    return found;
}

int installed_find_cd(void)
{
    char cd[1200];
    const int found = cd_found(cd, sizeof cd);
    mod_store_set_cd(cd);
    return found;
}

int install_start(InstallJob *job, const char *path)
{
    if (job->thread != NULL) return 0;
    installed_find_cd(); /* each time: the game may have been set up since the Manager started */
    SDL_strlcpy(job->path, path, sizeof job->path);
    job->message[0] = '\0';
    job->id[0] = '\0';
    SDL_SetAtomicInt(&job->done, 0);
    job->thread = SDL_CreateThread(install_run, "install", job);
    if (job->thread == NULL) SDL_snprintf(job->message, sizeof job->message, "The install could not be started: %s", SDL_GetError());
    return job->thread != NULL;
}

int install_poll(InstallJob *job)
{
    if (job->thread == NULL) return 0;
    if (!SDL_GetAtomicInt(&job->done)) return 1;
    install_wait(job);
    return 0;
}

void install_wait(InstallJob *job)
{
    if (job->thread != NULL) SDL_WaitThread(job->thread, NULL);
    job->thread = NULL;
}
