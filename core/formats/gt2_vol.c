/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The layout is described in gt2_vol.h. Everything read from the volume is bounded before it is used: it is a file from outside. */
#include "formats/gt2_vol.h"

#include "../../third_party/stb_image.h"   /* the declarations only: the implementation is png.c's */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum {
    HEADER = 16, ENTRY = 32, NAME_AT = 7, NAME_LEN = 25, SECTOR = 2048,
    FLAG_DIR = 1, FLAG_LAST = 0x80, NAMES_INDEX = 1,
    DIRS = 256, UNPACKED_MOST = 32 << 20,
    GZ_HEADER = 10, GZ_TRAILER = 8, GZ_EXTRA = 4, GZ_NAME = 8, GZ_COMMENT = 16, GZ_CRC = 2
};

static uint32_t u16le(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static uint32_t u32le(const uint8_t *p) { return u16le(p) | u16le(p + 2) << 16; }

/* where file `i` of `count` is: from the sector its word names to the next's, less the unused bytes its low bits count */
static int span(const uint8_t *offsets, uint32_t count, uint32_t i, uint64_t size, uint32_t *at, uint32_t *len)
{
    if (i + 1 >= count) return 0;
    const uint32_t word = u32le(offsets + 4 * i), next = u32le(offsets + 4 * i + 4) & ~(uint32_t)(SECTOR - 1);
    const uint32_t from = word & ~(uint32_t)(SECTOR - 1), unused = word & (SECTOR - 1);
    if (next < from || next - from < unused || (uint64_t)next - unused > size) return 0;
    *at = from, *len = next - from - unused;
    return 1;
}

/* a name of the list: not empty, no path in it */
static int name_of(const uint8_t *entry, char out[NAME_LEN + 1])
{
    memcpy(out, entry + NAME_AT, NAME_LEN);
    out[NAME_LEN] = '\0';
    return out[0] != '\0' && strchr(out, '/') == NULL && strchr(out, '\\') == NULL && strcmp(out, ".") != 0;
}

/* The lists follow one another: the root's, then each folder's, a folder's subfolders before what was waiting. */
static int walk(const uint8_t *names, uint32_t count, const uint8_t *offsets, uint32_t n_offsets, uint64_t size, Gt2Vol *out)
{
    static const char ROOT[1] = "";
    char (*dirs)[GT2_VOL_PATH] = calloc(DIRS, sizeof *dirs);
    if (dirs == NULL) return 0;
    char current[GT2_VOL_PATH];
    snprintf(current, sizeof current, "%s", ROOT);
    size_t n_dirs = 0, next = 0, insert = 0;
    int ok = 1;
    for (uint32_t i = 0; ok && i < count; i++) {
        const uint8_t *e = names + (size_t)i * ENTRY;
        const int flags = e[6];
        char name[NAME_LEN + 1], path[GT2_VOL_PATH + NAME_LEN + 1];
        ok = name_of(e, name);
        if (ok && strcmp(name, "..") != 0) {
            snprintf(path, sizeof path, "%s%s%s", current, current[0] != '\0' ? "/" : "", name);
            ok = strlen(path) < GT2_VOL_PATH;
            if (ok && (flags & FLAG_DIR)) {
                ok = n_dirs < DIRS;
                if (ok) {
                    memmove(dirs[insert + 1], dirs[insert], (n_dirs - insert) * sizeof *dirs);
                    snprintf(dirs[insert], sizeof *dirs, "%.*s", GT2_VOL_PATH - 1, path);
                    n_dirs++, insert++;
                }
            } else if (ok) {
                Gt2VolEntry *f = &out->entries[out->count];
                ok = span(offsets, n_offsets, u16le(e + 4), size, &f->at, &f->size);
                if (ok) snprintf(f->path, sizeof f->path, "%.*s", GT2_VOL_PATH - 1, path), out->count++;
            }
        }
        if (flags & FLAG_LAST) {
            if (next < n_dirs) snprintf(current, sizeof current, "%s", dirs[next]);
            else snprintf(current, sizeof current, "%s", ROOT);
            next++, insert = next < n_dirs ? next : n_dirs;
        }
    }
    free(dirs);
    return ok;
}

int gt2_vol_open(Gt2VolRead read, void *ctx, uint64_t size, Gt2Vol *out, ExchangeError *err)
{
    memset(out, 0, sizeof *out);
    out->read = read, out->ctx = ctx;
    uint8_t head[HEADER];
    if (size < HEADER || !read(ctx, 0, head, HEADER) || memcmp(head, "GTFS\0\0\0\0", 8) != 0) {
        exchange_fail(err, "not a Gran Turismo 2 volume");
        return 0;
    }
    const uint32_t n_offsets = u16le(head + 8);
    uint8_t *offsets = n_offsets > NAMES_INDEX + 1 ? malloc(4 * (size_t)n_offsets) : NULL, *names = NULL;
    uint32_t at = 0, len = 0;
    int ok = offsets != NULL && read(ctx, HEADER, offsets, 4 * (size_t)n_offsets) && span(offsets, n_offsets, NAMES_INDEX, size, &at, &len);
    const uint32_t count = u16le(head + 10);   /* the list's end is padded: the count says where the names stop */
    ok = ok && count > 0 && count <= len / ENTRY && (names = malloc((size_t)count * ENTRY)) != NULL && read(ctx, at, names, (size_t)count * ENTRY);
    ok = ok && (out->entries = calloc(count, sizeof *out->entries)) != NULL && walk(names, count, offsets, n_offsets, size, out);
    free(offsets), free(names);
    if (!ok) {
        gt2_vol_close(out);
        exchange_fail(err, "the Gran Turismo 2 volume's list of files cannot be read");
    }
    return ok;
}

void gt2_vol_close(Gt2Vol *vol)
{
    free(vol->entries);
    vol->entries = NULL, vol->count = 0;
}

const Gt2VolEntry *gt2_vol_find(const Gt2Vol *vol, const char *path)
{
    for (size_t i = 0; i < vol->count; i++)
        if (strcasecmp(vol->entries[i].path, path) == 0) return &vol->entries[i];
    return NULL;
}

/* where the deflate stream of a gzip file of `n` bytes starts, or 0 */
static size_t deflate_at(const uint8_t *d, size_t n)
{
    if (n < GZ_HEADER + GZ_TRAILER || d[0] != 0x1f || d[1] != 0x8b || d[2] != 8) return 0;
    const int flags = d[3];
    size_t at = GZ_HEADER;
    if (flags & GZ_EXTRA) at = at + 2 <= n ? at + 2 + u16le(d + at) : n;
    for (int f = GZ_NAME; f <= GZ_COMMENT; f <<= 1)
        if (flags & f) {
            while (at < n && d[at] != 0) at++;
            at++;
        }
    if (flags & GZ_CRC) at += 2;
    return at < n - GZ_TRAILER ? at : 0;
}

uint8_t *gt2_vol_get(const Gt2Vol *vol, const Gt2VolEntry *e, size_t *len, ExchangeError *err)
{
    *len = 0;
    uint8_t *raw = e->size <= UNPACKED_MOST ? malloc(e->size > 0 ? e->size : 1) : NULL;
    if (raw == NULL || !vol->read(vol->ctx, e->at, raw, e->size)) {
        free(raw);
        exchange_fail(err, "%s cannot be read", e->path);
        return NULL;
    }
    const size_t name = strlen(e->path);
    if (name < 3 || strcasecmp(e->path + name - 3, ".gz") != 0) {
        *len = e->size;
        return raw;
    }
    const size_t at = deflate_at(raw, e->size);
    const uint32_t unpacked = at != 0 ? u32le(raw + e->size - 4) : 0;
    uint8_t *out = at != 0 && unpacked <= UNPACKED_MOST ? malloc(unpacked > 0 ? unpacked : 1) : NULL;
    const int got = out != NULL ? stbi_zlib_decode_noheader_buffer((char *)out, (int)unpacked, (const char *)raw + at,
                                                                  (int)(e->size - at - GZ_TRAILER))
                                : -1;
    free(raw);
    if (got < 0 || (uint32_t)got != unpacked) {
        free(out);
        exchange_fail(err, "%s does not unpack", e->path);
        return NULL;
    }
    *len = unpacked;
    return out;
}
