#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
#include "aw6_scan.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "core/file_stat64.h"
#include "formats/sha256.h"
#include "studio/fsio.h"

enum { PATH_CAP = 1024, TRI_MAX_BYTES = 16 * 1024 * 1024, TITLE_LINE_MAX = 60 };

static int ends(const char *name, const char *tail)
{
    const size_t n = strlen(name), t = strlen(tail);
    return n >= t && strcasecmp(name + n - t, tail) == 0;
}

static int kind_of(const char *dir, const char *name, int want_dir)
{
    char path[PATH_CAP];
    TNFS_STAT st;
    if (name[0] == '.' || snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path || tnfs_stat(path, &st) != 0) return 0;
    return want_dir ? S_ISDIR(st.st_mode) : S_ISREG(st.st_mode);
}

/* the file's bytes, at most `cap`, NUL after them; NULL when it cannot be read or is larger */
static char *read_up_to(const char *dir, const char *name, size_t cap, size_t *size)
{
    char path[PATH_CAP];
    TNFS_STAT st;
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path || tnfs_stat(path, &st) != 0 || st.st_size < 0 || (uint64_t)st.st_size > cap) return NULL;
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    char *bytes = malloc((size_t)st.st_size + 1);
    if (bytes != NULL && fread(bytes, 1, (size_t)st.st_size, f) != (size_t)st.st_size) free(bytes), bytes = NULL;
    fclose(f);
    if (bytes != NULL) bytes[*size = (size_t)st.st_size] = '\0';
    return bytes;
}

/* "al1.tri", "tr3.tri": the CD track the file is named after */
static void base_of_name(const char *name, char out[4])
{
    out[0] = '\0';
    const char a = (char)toupper((unsigned char)name[0]), b = a != '\0' ? (char)toupper((unsigned char)name[1]) : '\0';
    const int circuit = a == 'T' && b == 'R', stage = (a == 'A' && b == 'L') || (a == 'C' && (b == 'L' || b == 'Y'));
    if ((circuit || stage) && name[2] >= '1' && name[2] <= (circuit ? '7' : '3') && name[3] == '.') snprintf(out, 4, "%c%c%c", a, b, name[2]);
}

static int known_order(const void *key, const void *row) { return strcmp(key, ((const Aw6Known *)row)->sha256); }

/* a README: a text the author left beside the track; the site's own page is on many of them, and a Word file holds NULs */
static int readme_rank(const char *dir, const char *name)
{
    const int read = strncasecmp(name, "read", 4) == 0;
    if (strcasecmp(name, "nfs_site.txt") == 0 || ends(name, ".bat") || ends(name, ".tri") || !(read || ends(name, ".txt") || ends(name, ".doc"))) return 0;
    size_t size = 0;
    char *text = read_up_to(dir, name, AW6_README_MAX, &size);
    const int rank = text == NULL || size == 0 || memchr(text, '\0', size) != NULL ? 0 : read ? 2 : 1;
    free(text);
    return rank;
}

/* the first line with something on it, without the blanks round it; 0 when it is too long to be a title */
static int first_line(const char *text, char *out, size_t cap)
{
    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') ++text;
    size_t n = strcspn(text, "\r\n");
    while (n > 0 && (text[n - 1] == ' ' || text[n - 1] == '\t')) --n;
    if (n == 0 || n > TITLE_LINE_MAX || n >= cap) return 0;
    memcpy(out, text, n);
    out[n] = '\0';
    return 1;
}

/* code page 437's upper half */
static const uint16_t CP437[128] = {
    0x00c7, 0x00fc, 0x00e9, 0x00e2, 0x00e4, 0x00e0, 0x00e5, 0x00e7, 0x00ea, 0x00eb, 0x00e8, 0x00ef, 0x00ee, 0x00ec, 0x00c4, 0x00c5,
    0x00c9, 0x00e6, 0x00c6, 0x00f4, 0x00f6, 0x00f2, 0x00fb, 0x00f9, 0x00ff, 0x00d6, 0x00dc, 0x00a2, 0x00a3, 0x00a5, 0x20a7, 0x0192,
    0x00e1, 0x00ed, 0x00f3, 0x00fa, 0x00f1, 0x00d1, 0x00aa, 0x00ba, 0x00bf, 0x2310, 0x00ac, 0x00bd, 0x00bc, 0x00a1, 0x00ab, 0x00bb,
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255d, 0x255c, 0x255b, 0x2510,
    0x2514, 0x2534, 0x252c, 0x251c, 0x2500, 0x253c, 0x255e, 0x255f, 0x255a, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256c, 0x2567,
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256b, 0x256a, 0x2518, 0x250c, 0x2588, 0x2584, 0x258c, 0x2590, 0x2580,
    0x03b1, 0x00df, 0x0393, 0x03c0, 0x03a3, 0x03c3, 0x00b5, 0x03c4, 0x03a6, 0x0398, 0x03a9, 0x03b4, 0x221e, 0x03c6, 0x03b5, 0x2229,
    0x2261, 0x00b1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00f7, 0x2248, 0x00b0, 0x2219, 0x00b7, 0x221a, 0x207f, 0x00b2, 0x25a0, 0x00a0,
};

/* `text` (code page 437) as UTF-8, without the DOS line ends and end-of-file mark */
static char *utf8_of(const char *text, size_t size)
{
    char *out = malloc(size * 3 + 1);
    if (out == NULL) return NULL;
    char *o = out;
    for (size_t i = 0; i < size && text[i] != 0x1a; ++i) {
        const unsigned char c = (unsigned char)text[i];
        const unsigned u = c < 0x80 ? c : CP437[c - 0x80];
        if (c == '\r') continue;
        if (u < 0x80) *o++ = (char)u;
        else if (u < 0x800) *o++ = (char)(0xc0 | u >> 6), *o++ = (char)(0x80 | (u & 0x3f));
        else *o++ = (char)(0xe0 | u >> 12), *o++ = (char)(0x80 | ((u >> 6) & 0x3f)), *o++ = (char)(0x80 | (u & 0x3f));
    }
    *o = '\0';
    return out;
}

static int by_tri(const void *a, const void *b) { return strcasecmp(((const Aw6Tri *)a)->file, ((const Aw6Tri *)b)->file); }
static int by_folder(const void *a, const void *b) { return strcmp(((const Aw6Entry *)a)->folder, ((const Aw6Entry *)b)->folder); }

/* one entry's folder: its TRI files, its README, and what is known of it */
static void read_entry(const char *dir, const Aw6Known *manifest, int manifest_count, int hash, Aw6Entry *e)
{
    DIR *d = opendir(dir);
    if (d == NULL) return;
    int best = 0;
    for (const struct dirent *f = readdir(d); f != NULL; f = readdir(d)) {
        if (strlen(f->d_name) >= AW6_NAME_MAX || !kind_of(dir, f->d_name, 0)) continue;
        if (ends(f->d_name, ".tri")) {
            if (e->tri_count < AW6_TRIS_MAX) snprintf(e->tri[e->tri_count++].file, AW6_NAME_MAX, "%s", f->d_name);
            continue;
        }
        const int rank = readme_rank(dir, f->d_name);
        if (rank > best || (rank == best && rank > 0 && strcasecmp(f->d_name, e->readme) < 0)) {
            best = rank;
            snprintf(e->readme, sizeof e->readme, "%s", f->d_name);
        }
    }
    closedir(d);
    qsort(e->tri, (size_t)e->tri_count, sizeof e->tri[0], by_tri);
    const Aw6Known *known = NULL;
    for (int i = 0; i < e->tri_count; ++i) {
        Aw6Tri *t = &e->tri[i];
        base_of_name(t->file, t->base);
        size_t size = 0;
        char *bytes = hash ? read_up_to(dir, t->file, TRI_MAX_BYTES, &size) : NULL;
        if (bytes == NULL) continue;
        Sha256 sha;
        sha256_init(&sha);
        sha256_update(&sha, (const uint8_t *)bytes, size);
        sha256_hex(&sha, t->sha256);
        free(bytes);
        t->known = bsearch(t->sha256, manifest, (size_t)manifest_count, sizeof manifest[0], known_order);
        if (t->known == NULL) continue;
        if (t->known->base[0] != '\0') snprintf(t->base, sizeof t->base, "%s", t->known->base);
        if (known == NULL) known = t->known;
    }
    snprintf(e->author, sizeof e->author, "%s", known != NULL && known->author[0] != '\0' ? known->author : "Unknown author, Action Ware 6 (1996)");
    if (known != NULL && known->title[0] != '\0') {
        snprintf(e->title, sizeof e->title, "%s", known->title);
        return;
    }
    size_t size = 0;
    char *raw = e->readme[0] != '\0' ? read_up_to(dir, e->readme, AW6_README_MAX, &size) : NULL;
    char *text = raw != NULL ? utf8_of(raw, size) : NULL;
    if (text == NULL || !first_line(text, e->title, sizeof e->title)) {
        const char *slash = strrchr(e->folder, '/');
        snprintf(e->title, sizeof e->title, "%s", slash != NULL ? slash + 1 : e->folder);
    }
    free(text);
    free(raw);
}

/* the entries under root/`name`, added to `out`; 0 when memory ran out */
static int read_tracks(const char *root, const char *name, const Aw6Known *manifest, int manifest_count, int hash, Aw6Scan *out, int *there)
{
    char top[PATH_CAP];
    if (!fsio_find_ci(root, name, top, sizeof top)) return 1;
    DIR *d = opendir(top);
    if (d == NULL) return 1;
    *there = 1;
    const char *spelled = strrchr(top, '/');
    spelled = spelled != NULL ? spelled + 1 : top;
    int ok = 1;
    for (const struct dirent *f = readdir(d); ok && f != NULL; f = readdir(d)) {
        if (strlen(f->d_name) >= AW6_NAME_MAX || !kind_of(top, f->d_name, 1)) continue;
        char dir[PATH_CAP];
        if (snprintf(dir, sizeof dir, "%s/%s", top, f->d_name) >= (int)sizeof dir) continue;
        Aw6Entry *more = realloc(out->entry, (size_t)(out->count + 1) * sizeof *more);
        if (more == NULL) {
            ok = 0;
            break;
        }
        out->entry = more;
        Aw6Entry *e = &out->entry[out->count];
        memset(e, 0, sizeof *e);
        snprintf(e->folder, sizeof e->folder, "%s/%s", spelled, f->d_name);
        read_entry(dir, manifest, manifest_count, hash, e);
        if (e->tri_count > 0) out->count++;   /* a folder with a replay alone is no track */
    }
    closedir(d);
    return ok;
}

int aw6_scan(const char *root, const Aw6Known *manifest, int manifest_count, int hash, Aw6Scan *out, char *why, size_t why_cap)
{
    memset(out, 0, sizeof *out);
    int there = 0;
    if (!read_tracks(root, "tracks1", manifest, manifest_count, hash, out, &there) || !read_tracks(root, "tracks2", manifest, manifest_count, hash, out, &there)) {
        aw6_scan_free(out);
        return snprintf(why, why_cap, "out of memory"), 0;
    }
    if (!there || out->count == 0) {
        aw6_scan_free(out);
        return snprintf(why, why_cap, "no track in a tracks1 or tracks2 folder here"), 0;
    }
    qsort(out->entry, (size_t)out->count, sizeof out->entry[0], by_folder);
    return 1;
}

void aw6_scan_free(Aw6Scan *scan)
{
    free(scan->entry);
    memset(scan, 0, sizeof *scan);
}

char *aw6_readme(const char *root, const Aw6Entry *entry)
{
    char dir[PATH_CAP];
    size_t size = 0;
    if (entry->readme[0] == '\0' || snprintf(dir, sizeof dir, "%s/%s", root, entry->folder) >= (int)sizeof dir) return NULL;
    char *raw = read_up_to(dir, entry->readme, AW6_README_MAX, &size);
    char *text = raw != NULL ? utf8_of(raw, size) : NULL;
    free(raw);
    return text;
}
