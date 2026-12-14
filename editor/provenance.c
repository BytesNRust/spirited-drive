#include "provenance.h"

#include "formats/car_piece.h"
#include "formats/sha256.h"
#include "studio/fsio.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* a CD file's hash as it was last read: a line "size time sha path" of the cache */
typedef struct {
    long long size, time;
    char sha[65];
    char path[PROVENANCE_PATH];
} Known;

typedef struct {
    Known *k;
    int count, cap;
} Cache;

static void hex_of(const void *data, size_t size, char out[65])
{
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, data, size);
    sha256_hex(&s, out);
}

static Known *cache_add(Cache *c, const char *path)
{
    for (int i = 0; i < c->count; ++i)
        if (strcmp(c->k[i].path, path) == 0) return &c->k[i];
    if (c->count == c->cap) {
        const int cap = c->cap > 0 ? c->cap * 2 : 16;
        Known *k = realloc(c->k, (size_t)cap * sizeof *k);
        if (k == NULL) return NULL;
        c->k = k, c->cap = cap;
    }
    Known *k = &c->k[c->count++];
    memset(k, 0, sizeof *k);
    snprintf(k->path, sizeof k->path, "%s", path);
    return k;
}

static void cache_load(Cache *c, const char *file)
{
    FILE *f = file != NULL ? fopen(file, "r") : NULL;
    if (f == NULL) return;
    char line[PROVENANCE_PATH + 128];
    while (fgets(line, sizeof line, f) != NULL) {
        Known r;
        int at = 0;
        line[strcspn(line, "\r\n")] = '\0';
        if (sscanf(line, "%lld %lld %64s %n", &r.size, &r.time, r.sha, &at) != 3 || at == 0 || line[at] == '\0' || strlen(line + at) >= sizeof r.path) continue;
        Known *k = cache_add(c, line + at);
        if (k == NULL) break;
        k->size = r.size, k->time = r.time;
        memcpy(k->sha, r.sha, sizeof k->sha);
    }
    fclose(f);
}

/* best effort: a cache that cannot be written only means the CD is read again */
static void cache_save(const Cache *c, const char *file)
{
    FILE *f = file != NULL ? fopen(file, "w") : NULL;
    if (f == NULL) return;
    for (int i = 0; i < c->count; ++i)
        if (c->k[i].sha[0] != '\0') fprintf(f, "%lld %lld %s %s\n", c->k[i].size, c->k[i].time, c->k[i].sha, c->k[i].path);
    fclose(f);
}

/* the hash of the CD's `rel` (any case) into `sha`, "" when the CD does not have it */
static void cd_hash(Cache *c, const char *cd, const char *rel, char sha[65])
{
    char real[PATH_MAX];
    struct stat st;
    sha[0] = '\0';
    if (!fsio_find_ci(cd, rel, real, sizeof real) || stat(real, &st) != 0 || !S_ISREG(st.st_mode)) return;
    Known *k = cache_add(c, rel);
    if (k != NULL && k->sha[0] != '\0' && k->size == (long long)st.st_size && k->time == (long long)st.st_mtime) {
        memcpy(sha, k->sha, sizeof k->sha);
        return;
    }
    ExchangeError err;
    size_t size = 0;
    uint8_t *bytes = fsio_read_file(real, &size, &err);
    if (bytes == NULL) return;
    hex_of(bytes, size, sha);
    free(bytes);
    if (k == NULL) return;
    k->size = (long long)st.st_size, k->time = (long long)st.st_mtime;
    memcpy(k->sha, sha, sizeof k->sha);
}

int provenance_car_bases(const char *stem, const char *from, ProvenanceBase *out)
{
    char mine[CAR_PIECE_FILES][CAR_PIECE_PATH], theirs[CAR_PIECE_FILES][CAR_PIECE_PATH];
    car_piece_paths(stem, mine);
    car_piece_paths(from, theirs);
    for (int i = 0; i < CAR_PIECE_FILES; ++i) {
        snprintf(out[i].path, sizeof out[i].path, "%s", mine[i]);
        snprintf(out[i].cd_path, sizeof out[i].cd_path, "%s", theirs[i]);
    }
    return CAR_PIECE_FILES;
}

/* the bases of the road `from`/`stage` of the CD that the piece holds as its stage `as` */
static int road_bases(const char *stem, const char *from, int stage, int as, ProvenanceBase *out)
{
    int count = 0;
    char mine[16], theirs[16];
    snprintf(mine, sizeof mine, "%.*s%d", TRACK_PIECE_STEM_MAX, stem, as);
    track_kit_cd_root(from, stage, theirs, sizeof theirs);
    for (int p = 0; p < TRACK_KIT_PART_COUNT; ++p) {
        if (TRACK_KIT_PARTS[p].port) continue;   /* the port's own: they go in the zip */
        snprintf(out[count].path, sizeof out[count].path, TRACK_KIT_PARTS[p].piece, mine);
        snprintf(out[count].cd_path, sizeof out[count].cd_path, TRACK_KIT_PARTS[p].piece, theirs);
        ++count;
    }
    return count;
}

int provenance_track_bases(const char *stem, const char *from, int stages, ProvenanceBase *out)
{
    int count = 0;
    if (track_kit_is_circuit(from)) stages = 1;
    for (int stage = 1; stage <= stages && stage <= TRACK_PIECE_SEGMENTS_MAX; ++stage) count += road_bases(stem, from, stage, stage, out + count);
    const char *const rally = track_kit_rally_road(from);
    if (rally != NULL) count += road_bases(stem, rally, TRACK_PIECE_RALLY_STAGE, TRACK_PIECE_RALLY_STAGE, out + count);
    return count;
}

int provenance_table(const FileSet *files, const ProvenanceBase *base, int bases, const char *cd, const char *cache, ProvenanceTable *out, char *why, size_t why_cap)
{
    memset(out, 0, sizeof *out);
    out->row = files->count > 0 ? calloc(files->count, sizeof *out->row) : NULL;
    if (files->count > 0 && out->row == NULL) {
        snprintf(why, why_cap, "out of memory");
        return 0;
    }
    out->count = files->count;
    Cache known = { 0 };
    cache_load(&known, cache);
    for (size_t i = 0; i < files->count; ++i) {
        const SetFile *f = &files->file[i];
        ProvenanceRow *r = &out->row[i];
        r->path = f->name, r->size = f->size, r->kind = PROVENANCE_OWN;
        hex_of(f->data, f->size, r->sha);
        for (int b = 0; b < bases; ++b) {
            if (strcmp(base[b].path, f->name) != 0) continue;
            snprintf(r->cd_path, sizeof r->cd_path, "%s", base[b].cd_path);
            cd_hash(&known, cd, r->cd_path, r->cd_sha);
            r->kind = r->cd_sha[0] == '\0' ? PROVENANCE_MISSING : strcmp(r->sha, r->cd_sha) == 0 ? PROVENANCE_CD : PROVENANCE_PATCHED;
            out->problems += r->kind == PROVENANCE_MISSING;
            break;
        }
    }
    cache_save(&known, cache);
    free(known.k);
    return 1;
}

void provenance_free(ProvenanceTable *t)
{
    free(t->row);
    memset(t, 0, sizeof *t);
}
