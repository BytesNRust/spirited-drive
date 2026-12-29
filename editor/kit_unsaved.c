#include "kit_unsaved.h"

#include "studio/fsio.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* after a kept file's name: the kit held no such file */
static const char ABSENT[] = ".absent";

/* grows with every change: kit_unsaved_pending reads again */
static unsigned changes = 1;

/* `rel` of `path` in its kit, `kit` the folder: 0 for a path in none */
static int kit_of(const char *path, char *kit, size_t cap, const char **rel)
{
    if (snprintf(kit, cap, "%s", path) >= (int)cap) return 0;
    for (char *slash = strrchr(kit, '/'); slash != NULL && slash != kit; slash = strrchr(kit, '/')) {
        *slash = '\0';
        char card[PATH_MAX];
        char base[PATH_MAX];
        if (snprintf(card, sizeof card, "%s/mod.ini", kit) < (int)sizeof card && fsio_exists(card) && snprintf(base, sizeof base, "%s/base", kit) < (int)sizeof base &&
            fsio_exists(base)) {
            *rel = path + strlen(kit) + 1;
            return 1;
        }
    }
    return 0;
}

int kit_unsaved_keep(const char *path)
{
    char kit[PATH_MAX], copy[PATH_MAX], absent[PATH_MAX];
    const char *rel = NULL;
    if (!kit_of(path, kit, sizeof kit, &rel)) return 1;
    ++changes;
    if (snprintf(copy, sizeof copy, "%s/%s/%s", kit, KIT_UNSAVED_DIR, rel) >= (int)sizeof copy || snprintf(absent, sizeof absent, "%s%s", copy, ABSENT) >= (int)sizeof absent) return 0;
    if (fsio_exists(copy) || fsio_exists(absent)) return 1;
    ExchangeError err = { { 0 } };
    if (!fsio_exists(path)) return fsio_write_file(absent, (const uint8_t *)"", 0, 1, &err);
    size_t size = 0;
    uint8_t *const data = fsio_read_file(path, &size, &err);
    const int ok = data != NULL && fsio_write_atomic(copy, data, size, &err);
    free(data);
    return ok;
}

int kit_unsaved_write(const char *path, const uint8_t *data, size_t size, int force, ExchangeError *err)
{
    if (!kit_unsaved_keep(path)) return exchange_fail(err, "%s: the saved copy cannot be kept", path), 0;
    return fsio_write_file(path, data, size, force, err);
}

int kit_unsaved_write_atomic(const char *path, const uint8_t *data, size_t size, ExchangeError *err)
{
    if (!kit_unsaved_keep(path)) return exchange_fail(err, "%s: the saved copy cannot be kept", path), 0;
    return fsio_write_atomic(path, data, size, err);
}

int kit_unsaved_remove(const char *path) { return kit_unsaved_keep(path) && fsio_remove(path); }

int kit_unsaved_remove_tree(const char *dir)
{
    if (!fsio_exists(dir)) return 1;
    FileSet set = { 0 };
    ExchangeError err = { { 0 } };
    int ok = fsio_read_tree(dir, &set, &err);
    for (size_t i = 0; ok && i < set.count; ++i) {
        char path[PATH_MAX];
        ok = snprintf(path, sizeof path, "%s/%s", dir, set.file[i].name) < (int)sizeof path && kit_unsaved_keep(path);
    }
    fileset_free(&set);
    return ok && fsio_remove_tree(dir);
}

unsigned kit_unsaved_changes(void) { return changes; }

int kit_unsaved_pending(const char *kit)
{
    static char of[PATH_MAX];
    static unsigned at;
    static int pending;
    if (at != changes || strcmp(of, kit) != 0) {
        snprintf(of, sizeof of, "%s", kit);
        at = changes;
        pending = kit_unsaved_any(kit);
    }
    return pending;
}

/* the kept files, and `name` of one as the kit's: 1 when it stands for a file that was not there */
static int kept_name(const char *kept, char *name, size_t cap)
{
    const size_t n = strlen(kept), tail = strlen(ABSENT);
    const int absent = n > tail && strcmp(kept + n - tail, ABSENT) == 0;
    snprintf(name, cap, "%.*s", (int)(absent ? n - tail : n), kept);
    return absent;
}

static int read_kept(const char *kit, FileSet *set)
{
    char dir[PATH_MAX];
    ExchangeError err = { { 0 } };
    memset(set, 0, sizeof *set);
    return snprintf(dir, sizeof dir, "%s/%s", kit, KIT_UNSAVED_DIR) < (int)sizeof dir && fsio_exists(dir) && fsio_read_tree(dir, set, &err);
}

int kit_unsaved_any(const char *kit)
{
    FileSet set;
    int differs = 0;
    if (read_kept(kit, &set))
        for (size_t i = 0; i < set.count && !differs; ++i) {
            char name[PATH_MAX], path[PATH_MAX];
            const int absent = kept_name(set.file[i].name, name, sizeof name);
            snprintf(path, sizeof path, "%s/%s", kit, name);
            if (absent) {
                differs = fsio_exists(path);
                continue;
            }
            ExchangeError err = { { 0 } };
            size_t size = 0;
            uint8_t *const now = fsio_read_file(path, &size, &err);
            differs = now == NULL || size != set.file[i].size || memcmp(now, set.file[i].data, size) != 0;
            free(now);
        }
    fileset_free(&set);
    return differs;
}

void kit_unsaved_save(const char *kit)
{
    char dir[PATH_MAX];
    ++changes;
    if (snprintf(dir, sizeof dir, "%s/%s", kit, KIT_UNSAVED_DIR) < (int)sizeof dir) fsio_remove_tree(dir);
}

int kit_unsaved_discard(const char *kit)
{
    FileSet set;
    int ok = 1;
    ++changes;
    if (read_kept(kit, &set))
        for (size_t i = 0; i < set.count; ++i) {
            char name[PATH_MAX], path[PATH_MAX];
            const int absent = kept_name(set.file[i].name, name, sizeof name);
            ExchangeError err = { { 0 } };
            snprintf(path, sizeof path, "%s/%s", kit, name);
            const int done = absent ? fsio_remove(path) : fsio_write_file(path, set.file[i].data, set.file[i].size, 1, &err);
            ok = done && ok;
            char *slash = strrchr(path, '/');
            if (absent && done && slash != NULL) *slash = '\0', fsio_prune_empty(path, kit);   /* an added bank's empty folder would count as a bank */
        }
    fileset_free(&set);
    if (ok) kit_unsaved_save(kit);
    return ok;
}
