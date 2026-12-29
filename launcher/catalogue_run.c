/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See catalogue_run.h. */
#include "catalogue_run.h"
#include "game/platform/stats_sender.h"
#include "game/sys/port_stats.h"

#include "installed.h"
#include "manager_window.h"

#include <string.h>

enum { PATH_CAP = 1100, THUMB_SECONDS = 30 };

void catalogue_run_init(CatalogueRun *r, const char *player)
{
    SDL_strlcpy(r->player, player, sizeof r->player);
    memcpy(r->keys, catalogue_public_keys, sizeof r->keys);
#ifdef TNFS_CATALOGUE_TEST
    const char *const base = SDL_getenv("TNFS_CATALOGUE_BASE"), *const key = SDL_getenv("TNFS_CATALOGUE_KEY");
    if (base != NULL) SDL_strlcpy(r->base, base, sizeof r->base);
    for (int i = 0; key != NULL && SDL_strlen(key) == 2 * CATALOGUE_KEY_SIZE && i < CATALOGUE_KEY_SIZE; i++) {
        const char pair[3] = { key[2 * i], key[2 * i + 1], '\0' };
        r->keys[0][i] = (uint8_t)SDL_strtol(pair, NULL, 16);
    }
#endif
    r->source = (CatalogueSource){ r->player, (const uint8_t (*)[CATALOGUE_KEY_SIZE])r->keys, CATALOGUE_KEYS, r->base[0] != '\0' ? r->base : NULL, 0, &r->stop };
#ifdef TNFS_CATALOGUE_TEST
    const char *const seconds = SDL_getenv("TNFS_CATALOGUE_SECONDS");   /* a transfer's time cap: the shipped one is too long for a test */
    if (seconds != NULL) r->source.seconds = SDL_atoi(seconds);
#endif
    r->filter = (CatalogueFilter){ -1, -1, "", "" };
    r->install_asked = r->asks = -1;
    SDL_strlcpy(r->status, "none", sizeof r->status);
}

void catalogue_run_cached(CatalogueRun *r)
{
    char why[300];
    if (r->player[0] == '\0') return;
    if (!catalogue_get_cached(&r->source, &r->catalogue, why, sizeof why)) memset(&r->catalogue, 0, sizeof r->catalogue);
}

static int SDLCALL fetch_run(void *data)
{
    CatalogueRun *const r = data;
    if (catalogue_get_fetch(&r->source, &r->fetched, r->message, sizeof r->message)) {
        SDL_strlcpy(r->status, "ok", sizeof r->status);
        r->message[0] = '\0';
    } else {
        char why[300];
        if (catalogue_get_cached(&r->source, &r->fetched, why, sizeof why)) SDL_strlcpy(r->status, "offline", sizeof r->status);
    }
    SDL_SetAtomicInt(&r->fetch_done, 1);
    return 0;
}

/* a PNG no larger than CATALOGUE_THUMB_SIDE_MAX each way, said by its header before any decoding */
static int thumb_fits(const char *path)
{
    static const uint8_t HEAD[] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R' };
    uint8_t b[24];
    SDL_IOStream *const file = SDL_IOFromFile(path, "rb");
    if (file == NULL) return 0;
    const int read = SDL_ReadIO(file, b, sizeof b) == sizeof b;
    SDL_CloseIO(file);
    if (!read || memcmp(b, HEAD, sizeof HEAD) != 0) return 0;
    const uint32_t w = (uint32_t)b[16] << 24 | (uint32_t)b[17] << 16 | (uint32_t)b[18] << 8 | b[19];
    const uint32_t h = (uint32_t)b[20] << 24 | (uint32_t)b[21] << 16 | (uint32_t)b[22] << 8 | b[23];
    return w >= 1 && w <= CATALOGUE_THUMB_SIDE_MAX && h >= 1 && h <= CATALOGUE_THUMB_SIDE_MAX;
}

/* <player>/catalogue.thumbs/<sha256>: one per picture, kept */
static void thumb_path(const CatalogueRun *r, const CatalogueEntry *e, char *path, size_t cap)
{
    char hex[65];
    for (int i = 0; i < 32; i++) SDL_snprintf(hex + 2 * i, 3, "%02x", e->thumb_sha256[i]);
    SDL_snprintf(path, cap, "%s/catalogue.thumbs/%s", r->player, hex);
}

static int SDLCALL thumbs_run(void *data)
{
    CatalogueRun *const r = data;
    CatalogueSource source = r->source;
    source.seconds = THUMB_SECONDS;
    char dir[PATH_CAP];
    SDL_snprintf(dir, sizeof dir, "%s/catalogue.thumbs", r->player);
    SDL_CreateDirectory(dir);
    for (size_t i = 0; i < r->catalogue.entries && !SDL_GetAtomicInt(&r->stop); i++) {
        const CatalogueEntry *const e = &r->catalogue.entry[i];
        if (e->thumb_url[0] == '\0') continue;
        char kept[PATH_CAP], got[PATH_CAP], why[300];
        thumb_path(r, e, kept, sizeof kept);
        if (!SDL_GetPathInfo(kept, NULL)) {
            if (!catalogue_get_file(&source, e->thumb_url, e->thumb_size, e->thumb_sha256, got, sizeof got, why, sizeof why)) continue;
            if (!thumb_fits(got) || !SDL_RenamePath(got, kept)) {
                SDL_RemovePath(got);
                continue;
            }
        }
        SDL_AddAtomicInt(&r->thumbs_ready, 1);
    }
    SDL_SetAtomicInt(&r->thumbs_done, 1);
    return 0;
}

static void pictures_load(CatalogueRun *r)
{
    for (size_t i = 0; i < r->catalogue.entries; i++) {
        const CatalogueEntry *const e = &r->catalogue.entry[i];
        if (r->pictures[i] != NULL || e->thumb_url[0] == '\0') continue;
        char path[PATH_CAP];
        thumb_path(r, e, path, sizeof path);
        if (SDL_GetPathInfo(path, NULL)) r->pictures[i] = manager_window_picture(path);
    }
}

static int SDLCALL install_run(void *data)
{
    CatalogueRun *const r = data;
    r->why[0] = '\0';
    r->result = catalogue_model_install(&r->source, &r->catalogue, &r->catalogue.entry[r->at], r->cd_set, r->replace, r->why, sizeof r->why);
    SDL_SetAtomicInt(&r->install_done, 1);
    return 0;
}

static void install_begin(CatalogueRun *r, int at, int replace)
{
    r->at = at;
    r->replace = replace;
    r->cd_set = installed_find_cd();   /* each time: the game may have been set up since the Manager started */
    r->installed_message[0] = '\0';
    SDL_SetAtomicInt(&r->install_done, 0);
    r->install = SDL_CreateThread(install_run, "catalogue install", r);
    if (r->install == NULL) SDL_snprintf(r->installed_message, sizeof r->installed_message, "The install could not be started: %s", SDL_GetError());
}

int catalogue_run_step(CatalogueRun *r, int shown)
{
    int installed = 0;
    if (shown && !r->opened) {
        r->opened = 1;
        r->fetch = SDL_CreateThread(fetch_run, "catalogue", r);
    }
    if (r->fetch != NULL && r->install == NULL && SDL_GetAtomicInt(&r->fetch_done)) {   /* an install reads the entry it was asked for */
        SDL_WaitThread(r->fetch, NULL);
        r->fetch = NULL;
        catalogue_free(&r->catalogue);
        r->catalogue = r->fetched;
        memset(&r->fetched, 0, sizeof r->fetched);
        r->install_asked = r->asks = -1;   /* positions in the old one */
        r->replace_yes = 0;
        installed = 1;
        r->thumbs = SDL_CreateThread(thumbs_run, "thumbnails", r);
    }
    if (r->thumbs != NULL) {
        const int ready = SDL_GetAtomicInt(&r->thumbs_ready), done = SDL_GetAtomicInt(&r->thumbs_done);
        if (ready != r->thumbs_seen || done) pictures_load(r), r->thumbs_seen = ready;
        if (done) SDL_WaitThread(r->thumbs, NULL), r->thumbs = NULL;
    }
    if (r->install != NULL && SDL_GetAtomicInt(&r->install_done)) {
        SDL_WaitThread(r->install, NULL);
        r->install = NULL;
        const CatalogueEntry *const e = &r->catalogue.entry[r->at];
        if (r->result == CATALOGUE_ASKS) {
            r->asks = r->at;
        } else {
            if (r->result == CATALOGUE_INSTALLED) {
                SDL_snprintf(r->installed_message, sizeof r->installed_message, "Installed %s %s.", e->name, e->version);
                installed = 1;
                stats_sender_set();
                port_stats_event(STATS_CATALOGUE_INSTALL);   /* the install's first one, if the switch is On */
            } else {
                SDL_snprintf(r->installed_message, sizeof r->installed_message, "%s", r->why);
            }
            SDL_Log("from the catalogue: %s", r->installed_message);   /* not the report's "catalogue install:": on Linux a log line has no prefix */
        }
    }
    if (r->install == NULL && r->install_asked >= 0) {
        const int at = r->install_asked;
        r->install_asked = -1;
        install_begin(r, at, 0);
    } else if (r->install == NULL && r->replace_yes) {
        r->replace_yes = 0;
        const int at = r->asks;
        r->asks = -1;
        if (at >= 0) install_begin(r, at, 1);
    }
    return installed;
}

int catalogue_run_installing(const CatalogueRun *r) { return r->install != NULL || r->install_asked >= 0 || r->replace_yes; }

int catalogue_run_busy(const CatalogueRun *r) { return r->fetch != NULL || r->thumbs != NULL || catalogue_run_installing(r); }

void catalogue_run_quit(CatalogueRun *r)
{
    SDL_SetAtomicInt(&r->stop, 1);
    if (r->fetch != NULL) SDL_WaitThread(r->fetch, NULL);
    if (r->thumbs != NULL) SDL_WaitThread(r->thumbs, NULL);
    if (r->install != NULL) SDL_WaitThread(r->install, NULL);
    r->fetch = r->thumbs = r->install = NULL;
    catalogue_free(&r->catalogue);
    catalogue_free(&r->fetched);
}
