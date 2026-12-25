/* See project_art.h. */
#include "project_art.h"

#include "formats/resource_exchange.h"
#include "formats/track_kit_paths.h"
#include "studio/fsio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { PATH_BYTES = 1024, DAY = 2 };   /* DAY: TRACK_KIT_PARTS' art/day-english */

typedef struct {
    char tree[PATH_BYTES], base[PATH_BYTES], making[PATH_BYTES];
} Paths;

static int paths_of(const char *dir, Paths *p, ExchangeError *err)
{
    const int ok = snprintf(p->tree, sizeof p->tree, "%s/stage1/%s", dir, TRACK_KIT_PARTS[DAY].kit) < (int)sizeof p->tree &&
                   snprintf(p->base, sizeof p->base, "%s/base/1/%s", dir, TRACK_KIT_PARTS[DAY].base) < (int)sizeof p->base &&
                   snprintf(p->making, sizeof p->making, "%s.making", p->tree) < (int)sizeof p->making;
    if (!ok) exchange_fail(err, "%s: path too long", dir);
    return ok;
}

static int is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* the folder packed over its base: `made` (malloc'd); `changed` 0 when those are the base's bytes */
static int pack(const Paths *p, uint8_t **made, size_t *len, int *changed, ExchangeError *err)
{
    *made = NULL;
    size_t size = 0;
    uint8_t *base = fsio_read_file(p->base, &size, err);
    if (base == NULL) return 0;
    FileSet tables;
    fileset_init(&tables);
    ImportStats stats;
    const int ok = fsio_read_tree(p->tree, &tables, err) &&
                   resource_import(base, size, TRACK_KIT_PARTS[DAY].base, NULL, &tables, made, len, &stats, err);
    if (ok) *changed = *len != size || memcmp(*made, base, size) != 0;
    fileset_free(&tables);
    free(base);
    return ok;
}

static int same_file(const char *path, const uint8_t *data, size_t size)
{
    ExchangeError err = { { 0 } };
    size_t n = 0;
    uint8_t *other = fsio_read_file(path, &n, &err);
    const int same = other != NULL && n == size && memcmp(other, data, size) == 0;
    free(other);
    return same;
}

static int unpack(const Paths *p, const char *art, ExchangeError *err)
{
    size_t size = 0;
    uint8_t *data = fsio_read_file(art, &size, err);
    if (data == NULL) return 0;
    if (is_dir(p->tree)) {
        uint8_t *made = NULL;
        size_t len = 0;
        int changed = 0;
        const int ok = pack(p, &made, &len, &changed, err);
        free(made);
        if (!ok || changed || same_file(p->base, data, size)) {   /* the author's pictures, a folder to look at, or nothing new */
            free(data);
            return ok;
        }
        if (!fsio_remove_tree(p->tree)) {
            exchange_fail(err, "%s: cannot remove the old pictures", p->tree);
            free(data);
            return 0;
        }
    }
    FileSet tables;
    fileset_init(&tables);
    (void)fsio_remove_tree(p->making);   /* a half-written one of before */
    int ok = fsio_write_file(p->base, data, size, 1, err) && resource_export(data, size, TRACK_KIT_PARTS[DAY].base, NULL, &tables, err) &&
             fsio_write_tree(p->making, &tables, 1, err);
    if (ok && rename(p->making, p->tree) != 0) {
        exchange_fail(err, "%s: cannot put the pictures in place", p->tree);
        ok = 0;
    }
    fileset_free(&tables);
    free(data);
    return ok;
}

int project_art_unpack(const char *dir, const char *art, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    Paths p;
    const int ok = paths_of(dir, &p, &err) && unpack(&p, art, &err);
    if (!ok) snprintf(why, why_cap, "%s", err.message);
    return ok;
}

uint8_t *project_art_fam(const char *dir, const char *art, size_t *len, char *why, size_t why_cap)
{
    ExchangeError err = { { 0 } };
    Paths p;
    uint8_t *made = NULL;
    int changed = 0, ok = paths_of(dir, &p, &err);
    *len = 0;
    if (ok && is_dir(p.tree)) ok = pack(&p, &made, len, &changed, &err);
    if (ok && !changed) {
        free(made);
        made = fsio_read_file(art, len, &err);
        ok = made != NULL;
    }
    if (ok) return made;
    free(made);
    *len = 0;
    snprintf(why, why_cap, "%s", err.message);
    return NULL;
}
