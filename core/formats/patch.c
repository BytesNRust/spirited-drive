/* See patch.h. The format: "SDP1", the base's size and SHA-256, the target's size and SHA-256, then the operations; every number u32, little endian. */
#include "formats/patch.h"
#include "formats/sha256.h"
#include "formats/zip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BASE_SIZE = 4, BASE_HASH = 8, TARGET_SIZE = 40, TARGET_HASH = 44, HEADER = 76 };
enum { OP_END = 0, OP_COPY = 1, OP_ADD = 2 };
enum { BLOCK = 32, PROBES = 16 };   /* PROBES: a file of one repeated byte puts every block in one chain */

static const uint8_t magic[4] = {'S', 'D', 'P', '1'};
static const uint8_t nothing[1];

static int fail(char *why, size_t why_cap, const char *says)
{
    if (why_cap > 0) snprintf(why, why_cap, "%s", says);
    return 0;
}

static void put32(uint8_t *p, size_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static void digest(const uint8_t *data, size_t size, uint8_t out[32])
{
    Sha256 s;
    sha256_init(&s);
    sha256_update(&s, data, size);
    sha256_digest(&s, out);
}

/* the rolling hash of a BLOCK of bytes */
static const uint32_t PRIME = 16777619u;

static uint32_t block_hash(const uint8_t *p)
{
    uint32_t h = 0;
    for (int i = 0; i < BLOCK; i++) h = h * PRIME + p[i];
    return h;
}

/* the base's blocks by their hash: head[slot] and next[block] hold a block's number plus one, 0 ends a chain */
typedef struct {
    uint32_t *head, *next;
    unsigned shift;
} Index;

static uint32_t slot(const Index *ix, uint32_t h) { return (h * 2654435761u) >> ix->shift; }

static int index_base(Index *ix, const uint8_t *base, size_t base_size)
{
    const size_t blocks = base_size / BLOCK;
    unsigned bits = 4;
    while (((size_t)1 << bits) < blocks * 2) bits++;
    ix->shift = 32 - bits;
    ix->head = calloc((size_t)1 << bits, sizeof *ix->head);
    ix->next = malloc((blocks > 0 ? blocks : 1) * sizeof *ix->next);
    if (ix->head == NULL || ix->next == NULL) return 0;
    for (size_t b = blocks; b-- > 0;) {   /* backwards, so a chain starts at its earliest block */
        const uint32_t s = slot(ix, block_hash(base + b * BLOCK));
        ix->next[b] = ix->head[s], ix->head[s] = (uint32_t)b + 1;
    }
    return 1;
}

/* the longest run of the base equal to `at` among the blocks hashed like it; 0 for none of a BLOCK or more */
static size_t longest(const Index *ix, const uint8_t *base, size_t base_size, const uint8_t *at, size_t left, uint32_t h, size_t *offset)
{
    size_t best = 0;
    uint32_t b = ix->head[slot(ix, h)];
    for (int probe = 0; b != 0 && probe < PROBES; probe++, b = ix->next[b - 1]) {
        const size_t off = (size_t)(b - 1) * BLOCK;
        if (memcmp(base + off, at, BLOCK) != 0) continue;
        const size_t max = base_size - off < left ? base_size - off : left;
        size_t n = BLOCK;
        while (n < max && base[off + n] == at[n]) n++;
        if (n > best) best = n, *offset = off;
    }
    return best;
}

static size_t put_add(uint8_t *out, const uint8_t *bytes, size_t n)
{
    if (n == 0) return 0;
    out[0] = OP_ADD, put32(out + 1, n), memcpy(out + 5, bytes, n);
    return 5 + n;
}

int patch_make(const uint8_t *base, size_t base_size, const uint8_t *target, size_t target_size, uint8_t **out, size_t *out_size, char *why, size_t why_cap)
{
    *out = NULL, *out_size = 0;
    if (base == NULL) base = nothing;
    if (target == NULL) target = nothing;
    if (base_size > ZIP_MAX_FILE || target_size > ZIP_MAX_FILE) return fail(why, why_cap, "the file is too large for a patch");

    Index ix = {NULL, NULL, 0};
    /* a COPY and the ADD before it cost 14 bytes for BLOCK or more of the target */
    uint8_t *p = malloc(HEADER + target_size + target_size / 2 + 16);
    if (p == NULL || !index_base(&ix, base, base_size)) {
        free(p), free(ix.head), free(ix.next);
        return fail(why, why_cap, "out of memory making a patch");
    }

    memcpy(p, magic, sizeof magic);
    put32(p + BASE_SIZE, base_size), digest(base, base_size, p + BASE_HASH);
    put32(p + TARGET_SIZE, target_size), digest(target, target_size, p + TARGET_HASH);

    uint32_t out_weight = 1;   /* PRIME^(BLOCK-1): what the byte leaving the window weighs */
    for (int i = 1; i < BLOCK; i++) out_weight *= PRIME;

    size_t n = HEADER, pos = 0, pending = 0;   /* target[pending..pos) has found no match yet */
    uint32_t h = 0;
    int hashed = 0;
    while (pos + BLOCK <= target_size) {
        if (!hashed) h = block_hash(target + pos), hashed = 1;
        size_t off = 0, len = longest(&ix, base, base_size, target + pos, target_size - pos, h, &off);
        if (len == 0) {
            if (pos + BLOCK < target_size) h = (h - target[pos] * out_weight) * PRIME + target[pos + BLOCK];
            pos++;
            continue;
        }
        while (pos > pending && off > 0 && base[off - 1] == target[pos - 1]) pos--, off--, len++;   /* back to where the two part */
        n += put_add(p + n, target + pending, pos - pending);
        p[n] = OP_COPY, put32(p + n + 1, off), put32(p + n + 5, len), n += 9;
        pos += len, pending = pos, hashed = 0;
    }
    n += put_add(p + n, target + pending, target_size - pending);
    p[n++] = OP_END;

    free(ix.head), free(ix.next);
    *out = p, *out_size = n;
    return 1;
}

/* Walks the operations; writes them to `to` unless it is NULL. 1 if they are sound and make exactly `target_size` bytes. */
static int run(const uint8_t *base, size_t base_size, const uint8_t *ops, size_t ops_size, uint8_t *to, size_t target_size)
{
    size_t at = 0, made = 0;
    while (at < ops_size) {
        const uint8_t op = ops[at++];
        if (op == OP_END) return at == ops_size && made == target_size;
        const size_t args = op == OP_COPY ? 8 : 4;
        if ((op != OP_COPY && op != OP_ADD) || ops_size - at < args) return 0;
        const size_t off = op == OP_COPY ? get32(ops + at) : 0;
        const size_t len = get32(ops + at + args - 4);
        at += args;
        if (len == 0 || len > target_size - made) return 0;
        const uint8_t *from = NULL;
        if (op == OP_COPY) {
            if (off > base_size || len > base_size - off) return 0;
            if (to != NULL) from = base + off;   /* a walk that writes nothing has no base */
        } else {
            if (len > ops_size - at) return 0;
            from = ops + at, at += len;
        }
        if (to != NULL) memcpy(to + made, from, len);
        made += len;
    }
    return 0;   /* no END */
}

/* the header against a base of `base_size` bytes: 1 and what the patch makes in `target_size`, or 0 with `why`; the base's digest is the caller's to compare */
static int header(const uint8_t *patch, size_t patch_size, size_t base_size, size_t *target_size, char *why, size_t why_cap)
{
    if (patch_size < HEADER || memcmp(patch, magic, sizeof magic) != 0) return fail(why, why_cap, "the patch is cut short or is not one");
    if (get32(patch + BASE_SIZE) != base_size) return fail(why, why_cap, "the base is not the file the patch was made from");
    *target_size = get32(patch + TARGET_SIZE);
    if (*target_size > ZIP_MAX_FILE) return fail(why, why_cap, "the patch's file is too large");
    return 1;
}

int patch_check(const uint8_t *patch, size_t patch_size, size_t base_size, const char *base_hex, size_t *target_size, char *why, size_t why_cap)
{
    if (!header(patch, patch_size, base_size, target_size, why, why_cap)) return 0;
    char named[65];
    for (int i = 0; i < 32; i++) snprintf(named + 2 * i, 3, "%02x", patch[BASE_HASH + i]);
    if (strcmp(named, base_hex) != 0) return fail(why, why_cap, "the base is not the file the patch was made from");
    if (!run(NULL, base_size, patch + HEADER, patch_size - HEADER, NULL, *target_size)) return fail(why, why_cap, "the patch is damaged");
    return 1;
}

int patch_apply(const uint8_t *base, size_t base_size, const uint8_t *patch, size_t patch_size, uint8_t **out, size_t *out_size, char *why, size_t why_cap)
{
    *out = NULL, *out_size = 0;
    if (base == NULL) base = nothing;
    size_t target_size = 0;
    if (!header(patch, patch_size, base_size, &target_size, why, why_cap)) return 0;

    uint8_t hash[32];
    digest(base, base_size, hash);
    if (memcmp(hash, patch + BASE_HASH, sizeof hash) != 0) return fail(why, why_cap, "the base is not the file the patch was made from");

    const uint8_t *ops = patch + HEADER;
    const size_t ops_size = patch_size - HEADER;
    if (!run(base, base_size, ops, ops_size, NULL, target_size)) return fail(why, why_cap, "the patch is damaged");

    uint8_t *to = malloc(target_size > 0 ? target_size : 1);
    if (to == NULL) return fail(why, why_cap, "out of memory applying a patch");
    run(base, base_size, ops, ops_size, to, target_size);
    digest(to, target_size, hash);
    if (memcmp(hash, patch + TARGET_HASH, sizeof hash) != 0) {
        free(to);
        return fail(why, why_cap, "the patch does not make the target it names");
    }
    *out = to, *out_size = target_size;
    return 1;
}
