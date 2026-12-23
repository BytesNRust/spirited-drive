/* See aw6_list.h. */
#include "aw6_list.h"
#include "app_job.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "studio/fsio.h"
#include "formats/track_kit_paths.h"

enum { PATH_CAP = 1024 };

/* the row of this entry that has the stage family of `base` and not that stage yet; NULL for a circuit, which is a row of its own */
static Aw6Row *row_to_join(Aw6List *list, int entry, const char *base)
{
    if (base[0] == '\0' || track_kit_is_circuit(base)) return NULL;
    for (int i = 0; i < list->count; ++i) {
        Aw6Row *r = &list->row[i];
        if (r->entry == entry && strncmp(r->base, base, 2) == 0 && strchr(r->stages, base[2]) == NULL) return r;
    }
    return NULL;
}

/* `digit` into "1, 3", in order */
static void add_stage_digit(char *stages, size_t cap, char digit)
{
    int has[10] = { 0 };
    for (const char *c = stages; *c != '\0'; ++c)
        if (*c >= '0' && *c <= '9') has[*c - '0'] = 1;
    has[digit - '0'] = 1;
    size_t n = 0;
    stages[0] = '\0';
    for (int i = 0; i < 10 && n + 4 < cap; ++i)
        if (has[i]) n += (size_t)snprintf(stages + n, cap - n, "%s%d", n != 0 ? ", " : "", i);
}

static void judge(Aw6Row *r, const char *cd, const char *file)
{
    char rel[64], path[PATH_CAP];
    if (r->base[0] == '\0') {
        snprintf(r->state, sizeof r->state, "no CD track is known for %s", file);
        return;
    }
    snprintf(rel, sizeof rel, "SIMDATA/MISC/%s.TRI", r->base);
    if (!fsio_find_ci(cd, rel, path, sizeof path)) snprintf(r->state, sizeof r->state, "the game's files have no %s", rel);
}

int aw6_list_open(const char *aw6, const char *cd, Aw6List *out, char *why, size_t why_cap)
{
    memset(out, 0, sizeof *out);
    if (!aw6_scan(aw6, AW6_MANIFEST, AW6_MANIFEST_COUNT, 1, &out->scan, why, why_cap)) return 0;
    out->row = calloc((size_t)out->scan.count * AW6_TRIS_MAX, sizeof *out->row);
    if (out->row == NULL) {
        aw6_list_free(out);
        return snprintf(why, why_cap, "out of memory"), 0;
    }
    for (int e = 0; e < out->scan.count; ++e) {
        const Aw6Entry *entry = &out->scan.entry[e];
        for (int t = 0; t < entry->tri_count; ++t) {
            const char *base = entry->tri[t].base;
            Aw6Row *r = row_to_join(out, e, base);
            if (r == NULL) {
                r = &out->row[out->count++];
                r->entry = e;
                r->tri = t;
                snprintf(r->base, sizeof r->base, "%s", base);
                judge(r, cd, entry->tri[t].file);
            }
            if (base[0] != '\0' && !track_kit_is_circuit(base)) add_stage_digit(r->stages, sizeof r->stages, base[2]);
        }
    }
    return 1;
}

void aw6_list_free(Aw6List *list)
{
    free(list->row);
    aw6_scan_free(&list->scan);
    memset(list, 0, sizeof *list);
}

static int waits(const Aw6Row *r) { return r->ticked && r->state[0] == '\0' && r->result[0] == '\0'; }

int aw6_list_waiting(const Aw6List *list)
{
    int n = 0;
    for (int i = 0; i < list->count; ++i) n += waits(&list->row[i]);
    return n;
}

int aw6_list_import_next(Aw6List *list, const Aw6From *from, const char *tracks_dir)
{
    for (int i = 0; i < list->count; ++i) {
        Aw6Row *r = &list->row[i];
        if (!waits(r)) continue;
        app_job_slow();
        char dir[PATH_CAP], why[200];
        Aw6Report report;
        if (!aw6_import(from, &list->scan.entry[r->entry], r->tri, tracks_dir, dir, sizeof dir, &report, why, sizeof why)) {
            snprintf(r->result, sizeof r->result, "not imported: %s", why);
            return 1;
        }
        int n = snprintf(r->result, sizeof r->result, "imported");
        if (report.clamped > 0) n += snprintf(r->result + n, sizeof r->result - (size_t)n, ", %d terrain points moved to fit", report.clamped);
        if (report.ring_gap_m > 0) snprintf(r->result + n, sizeof r->result - (size_t)n, ", the loop is open by %u m", (unsigned)report.ring_gap_m);
        return 1;
    }
    return 0;
}
