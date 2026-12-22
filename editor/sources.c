#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include "sources.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "aw6_scan.h"
#include "core/file_stat64.h"

const char *source_title(int which)
{
    static const char *const TITLE[SOURCE_COUNT] = { "TNFS CD", "AW6", "NFS3", "Over Drivin'", "NFS2 SE", "GT2" };
    return which >= 0 && which < SOURCE_COUNT ? TITLE[which] : "";
}

static int is_dir(const char *path)
{
    TNFS_STAT st;
    return tnfs_stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* the state for a path that cannot be looked into; 1 when it can */
static int folder_there(const char *dir, SourceCheck *out)
{
    memset(out, 0, sizeof *out);
    if (dir == NULL || dir[0] == '\0') return snprintf(out->text, sizeof out->text, "not set"), 0;
    if (is_dir(dir)) return 1;
    out->state = SOURCE_WRONG;
    snprintf(out->text, sizeof out->text, data_is_iso_path(dir) ? "Studio does not read a disc image: pick the folder with the CD's files." : "The folder is not there.");
    return 0;
}

/* the first of the files that is not as the CD has it, with what is wrong of it */
static const char *first_short(const char *root, const DataFile *files, int count, const char **how)
{
    for (int i = 0; i < count; ++i) {
        DataCheck one;
        char path[1024];
        if (!data_find_file(root, files[i].path, path, sizeof path)) return *how = "is missing", files[i].path;
        if (data_check_against(root, files + i, 1, &one)) continue;
        if (one.different != 0 || i > 0) return *how = "differs", files[i].path;   /* alone, a later file is its own "first": found either way */
    }
    return *how = "differs", "";
}

void source_check_tnfs_against(const char *dir, const DataFile *files, int count, SourceCheck *out)
{
    if (!folder_there(dir, out) || count <= 0) return;
    DataCheck c;
    const int all = data_check_against(dir, files, count, &c);
    snprintf(out->root, sizeof out->root, "%s", c.root);
    if (all) {
        out->state = SOURCE_OK;
        snprintf(out->text, sizeof out->text, "The Need for Speed SE (PC) CD: all %d checked files match.", c.total);
    } else if (!c.found) {
        out->state = SOURCE_WRONG;
        snprintf(out->text, sizeof out->text, "Not the PC SE CD: %s is not in this folder.", files[0].path);
    } else if (c.first_different) {
        out->state = SOURCE_WRONG;
        snprintf(out->text, sizeof out->text, "Not the PC SE CD: %s is not one Studio knows.", files[0].path);
    } else {
        const char *how = "differs";
        const char *name = first_short(c.root, files, count, &how);
        out->state = SOURCE_USABLE;
        snprintf(out->text, sizeof out->text, "Usable, but %d of %d checked files are not as the CD has them: %s %s.", c.missing + c.different, c.total, name, how);
    }
}

void source_check(int which, const char *dir, SourceCheck *out)
{
    if (which == SOURCE_TNFS) {
        source_check_tnfs_against(dir, DATA_MANIFEST, DATA_MANIFEST_COUNT, out);
        return;
    }
    if (!folder_there(dir, out)) return;
    if (which == SOURCE_AW6) {   /* counted, not hashed: Import does that */
        Aw6Scan scan;
        char why[160];
        if (!aw6_scan(dir, AW6_MANIFEST, AW6_MANIFEST_COUNT, 0, &scan, why, sizeof why)) {
            out->state = SOURCE_WRONG;
            snprintf(out->text, sizeof out->text, "Not Action Ware 6: %s.", why);
            return;
        }
        out->state = SOURCE_OK;
        snprintf(out->root, sizeof out->root, "%s", dir);
        snprintf(out->text, sizeof out->text, "Action Ware 6: %d track%s found. Import... in My projects brings them in.", scan.count, scan.count == 1 ? "" : "s");
        aw6_scan_free(&scan);
        return;
    }
    out->state = SOURCE_UNCHECKED;
    snprintf(out->root, sizeof out->root, "%s", dir);
    snprintf(out->text, sizeof out->text, "The folder is there. Import reads it: it says there what it finds.");
}
