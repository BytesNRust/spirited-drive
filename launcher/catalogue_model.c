/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See catalogue_model.h. */
#include "catalogue_model.h"

#include "formats/mod_ini.h"
#include "mod_store.h"

#include <SDL3/SDL.h>

#include <string.h>

enum { PATH_CAP = 1100, RECORDS_MAX = 1 << 20 };

static int matches(const CatalogueEntry *e, const CatalogueFilter *f)
{
    if (f->type >= 0 && e->type != f->type) return 0;
    if (f->requires_cd >= 0 && e->requires_cd != f->requires_cd) return 0;
    if (f->licence[0] != '\0' && strcmp(e->licence, f->licence) != 0) return 0;
    return f->search[0] == '\0' || SDL_strcasestr(e->name, f->search) != NULL || SDL_strcasestr(e->id, f->search) != NULL
           || SDL_strcasestr(e->author, f->search) != NULL || SDL_strcasestr(e->description, f->search) != NULL;
}

static int SDLCALL by_name(void *catalogue, const void *a, const void *b)
{
    const Catalogue *const c = catalogue;
    const int d = SDL_strcasecmp(c->entry[*(const int *)a].name, c->entry[*(const int *)b].name);
    return d != 0 ? d : strcmp(c->entry[*(const int *)a].id, c->entry[*(const int *)b].id);
}

int catalogue_model_list(const Catalogue *c, const CatalogueFilter *f, int *out, int cap)
{
    static int all[CATALOGUE_ENTRIES_MAX];
    int count = 0;
    for (size_t i = 0; i < c->entries && count < CATALOGUE_ENTRIES_MAX; i++)
        if (matches(&c->entry[i], f)) all[count++] = (int)i;
    SDL_qsort_r(all, (size_t)count, sizeof *all, by_name, (void *)c);
    if (count > cap) count = cap;
    memcpy(out, all, (size_t)count * sizeof *all);
    return count;
}

int catalogue_model_licences(const Catalogue *c, const char **out, int cap)
{
    int count = 0;
    for (size_t i = 0; i < c->entries; i++) {
        const char *const l = c->entry[i].licence;
        int at = 0;
        while (at < count && strcmp(out[at], l) < 0) at++;
        if ((at < count && strcmp(out[at], l) == 0) || count >= cap) continue;
        memmove(out + at + 1, out + at, (size_t)(count - at) * sizeof *out);
        out[at] = l;
        count++;
    }
    return count;
}

CatalogueBlock catalogue_model_block(const CatalogueEntry *e, int cd_set)
{
    if (e->format > MOD_FORMAT_MAX) return CATALOGUE_NEEDS_NEWER_GAME;
    return e->requires_cd && !cd_set ? CATALOGUE_NEEDS_CD : CATALOGUE_CAN_INSTALL;
}

/* ---- catalogue.installed ---- */

static void record_path(const char *player, const char *suffix, char *path, size_t cap)
{
    SDL_snprintf(path, cap, "%s/catalogue.installed%s", player, suffix);
}

static char *records_read(const char *player)
{
    char path[PATH_CAP];
    record_path(player, "", path, sizeof path);
    size_t size = 0;
    char *const text = SDL_LoadFile(path, &size);
    if (text != NULL && size > RECORDS_MAX) return SDL_free(text), NULL;
    return text;
}

static int hex_value(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }

/* "id version sha256" */
static int record_parse(const char *line, const char *id, CatalogueRecord *out)
{
    const size_t n = strlen(id);
    if (strncmp(line, id, n) != 0 || line[n] != ' ') return 0;
    const char *const version = line + n + 1;
    const char *const space = strchr(version, ' ');
    if (space == NULL || (size_t)(space - version) > MOD_INI_VERSION_MAX || strlen(space + 1) != 64) return 0;
    for (int i = 0; i < 32; i++) {
        const int hi = hex_value(space[1 + 2 * i]), lo = hex_value(space[2 + 2 * i]);
        if (hi < 0 || lo < 0) return 0;
        out->sha256[i] = (uint8_t)(hi << 4 | lo);
    }
    memcpy(out->version, version, (size_t)(space - version));
    out->version[space - version] = '\0';
    return 1;
}

int catalogue_model_record(const char *player, const char *id, CatalogueRecord *out)
{
    char *const text = records_read(player);
    if (text == NULL) return 0;
    int found = 0;
    char *rest = NULL;
    for (char *line = SDL_strtok_r(text, "\r\n", &rest); line != NULL && !found; line = SDL_strtok_r(NULL, "\r\n", &rest))
        found = record_parse(line, id, out);
    SDL_free(text);
    return found;
}

int catalogue_model_status(const Catalogue *c, const char *id, const char *version, const CatalogueRecord *r, const char **reason)
{
    if (strcmp(r->version, version) != 0) return 0;   /* another since, not the catalogue's */
    int status = 0;
    for (size_t i = 0; i < c->entries; i++)
        if (strcmp(c->entry[i].id, id) == 0 && memcmp(c->entry[i].sha256, r->sha256, sizeof r->sha256) != 0) status |= CATALOGUE_HAS_UPDATE;
    for (size_t i = 0; i < c->withdrawals; i++)
        if (strcmp(c->withdrawn[i].id, id) == 0 && memcmp(c->withdrawn[i].sha256, r->sha256, sizeof r->sha256) == 0) {
            status |= CATALOGUE_IS_WITHDRAWN;
            *reason = c->withdrawn[i].reason;
        }
    return status;
}

/* the file rewritten with the line of `id` replaced */
static int record_keep(const char *player, const char *id, const char *version, const uint8_t sha256[32])
{
    char path[PATH_CAP], part[PATH_CAP];
    record_path(player, "", path, sizeof path);
    if (!catalogue_get_part(path, part, sizeof part)) return 0;
    SDL_IOStream *const file = SDL_IOFromFile(part, "wb");
    if (file == NULL) return 0;
    int ok = 1;
    char *const text = records_read(player);
    const size_t n = strlen(id);
    char *rest = NULL;
    for (char *line = text != NULL ? SDL_strtok_r(text, "\r\n", &rest) : NULL; line != NULL; line = SDL_strtok_r(NULL, "\r\n", &rest))
        if (strncmp(line, id, n) != 0 || line[n] != ' ') ok = SDL_IOprintf(file, "%s\n", line) > 0 && ok;
    SDL_free(text);
    char hex[65];
    for (int i = 0; i < 32; i++) SDL_snprintf(hex + 2 * i, 3, "%02x", sha256[i]);
    ok = SDL_IOprintf(file, "%s %s %s\n", id, version, hex) > 0 && ok;
    ok = SDL_CloseIO(file) && ok;
    ok = ok && SDL_RenamePath(part, path);
    if (!ok) SDL_RemovePath(part);
    return ok;
}

/* ---- install ---- */

/* a mod of the entry's id that is there and is not the version the catalogue installed */
static int installed_by_hand(const char *player, const char *id)
{
    enum { MOST = 1024 };
    ModStoreEntry *const list = SDL_malloc(MOST * sizeof *list);
    if (list == NULL) return 1;
    const int count = mod_store_list(list, MOST);
    int by_hand = 0;
    for (int i = 0; i < count; i++) {
        if (strcmp(list[i].info.id, id) != 0) continue;
        CatalogueRecord r;
        by_hand = !catalogue_model_record(player, id, &r) || strcmp(r.version, list[i].info.version) != 0;
    }
    SDL_free(list);
    return by_hand;
}

CatalogueInstall catalogue_model_install(const CatalogueSource *s, const CatalogueEntry *e, int cd_set, int replace, char *why, size_t why_cap)
{
    switch (catalogue_model_block(e, cd_set)) {
    case CATALOGUE_NEEDS_NEWER_GAME: SDL_snprintf(why, why_cap, "%s needs a newer game", e->name); return CATALOGUE_REFUSED;
    case CATALOGUE_NEEDS_CD: SDL_snprintf(why, why_cap, "%s requires the CD: set its folder first", e->name); return CATALOGUE_REFUSED;
    case CATALOGUE_CAN_INSTALL: break;
    }
    if (!replace && installed_by_hand(s->player, e->id)) return CATALOGUE_ASKS;

    char zip[PATH_CAP];
    if (!catalogue_get_file(s, e->url, e->size, e->sha256, zip, sizeof zip, why, why_cap)) return CATALOGUE_REFUSED;
    ModInfo info;
    CatalogueInstall result = CATALOGUE_REFUSED;
    if (mod_store_check(zip, &info, why, why_cap)) {
        if (strcmp(info.id, e->id) != 0 || strcmp(info.version, e->version) != 0)
            SDL_snprintf(why, why_cap, "the download is %s %s, not the %s %s the catalogue lists", info.id, info.version, e->id, e->version);
        else if (mod_store_install(zip, NULL, NULL, 0, why, why_cap)) {
            if (record_keep(s->player, e->id, e->version, e->sha256))
                result = CATALOGUE_INSTALLED;
            else
                SDL_snprintf(why, why_cap, "installed, but %s could not be noted as from the catalogue", e->name);
        }
    }
    SDL_RemovePath(zip);
    return result;
}
