/* The player's disc image: every folder of its root listed and every file's ends read. The reader takes a path, so the input is written to a file */
#include "fuzz/fuzz.h"
#include "iso/iso9660.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void walk(IsoImage *iso, const char *dir, int depth)
{
    static IsoEntry entries[4][64];
    const int n = iso_list(iso, dir, entries[depth], 64);
    for (int i = 0; i < n && i < 64; i++) {
        const IsoEntry *const e = &entries[depth][i];
        char path[256];
        const int len = snprintf(path, sizeof path, "%s%s%s", dir, dir[0] ? "/" : "", e->name);
        if (len < 0 || (size_t)len >= sizeof path) continue;   /* a path that did not fit is another entry's */
        IsoEntry found;
        (void)iso_stat(iso, path, &found);
        if (e->is_dir) {
            if (depth < 3) walk(iso, path, depth + 1);
            continue;
        }
        uint8_t buf[4096];
        (void)iso_read(iso, e, 0, buf, sizeof buf);
        (void)iso_read(iso, e, (int64_t)e->size - 100, buf, sizeof buf);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static char path[64];
    if (path[0] == '\0') snprintf(path, sizeof path, "/tmp/tnfs-fuzz-iso-%d", (int)getpid());
    FILE *const f = fopen(path, "wb");
    if (f == NULL) return 0;
    fwrite(data, 1, size, f);
    fclose(f);
    char err[160];
    IsoImage *const iso = iso_open(path, err, sizeof err);
    if (iso != NULL) walk(iso, "", 0), iso_close(iso);
    remove(path);
    return 0;
}
