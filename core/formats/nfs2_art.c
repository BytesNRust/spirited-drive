#include "formats/nfs2_art.h"

#include "formats/qfs.h"

#include <stdlib.h>
#include <string.h>

enum { FILE_HEADER = 16, BLOCK_HEADER = 8, BLOCK_TEXTURES = 2, VERSION = 11, RECORD = 10, MAX_UNPACKED = 32 * 1024 * 1024 };

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static unsigned u16(const uint8_t *p) { return (unsigned)p[0] | (unsigned)p[1] << 8; }

/* the texture table's records in *records, their number; -1 when the file has none that fits */
static int find_table(const uint8_t *data, size_t size, const uint8_t **records)
{
    if (size < FILE_HEADER || memcmp(data, "COLL", 4) != 0 || u32(data + 4) != VERSION) return -1;
    const uint32_t blocks = u32(data + 12);
    if (blocks > (size - FILE_HEADER) / 4) return -1;
    for (uint32_t b = 0; b < blocks; ++b) {
        const size_t at = (size_t)FILE_HEADER + u32(data + FILE_HEADER + 4 * b);
        if (at > size || size - at < BLOCK_HEADER || data[at + 4] != BLOCK_TEXTURES) continue;
        const size_t count = u16(data + at + 6);
        if (size - at - BLOCK_HEADER < count * RECORD) return -1;
        *records = data + at + BLOCK_HEADER;
        return (int)count;
    }
    return -1;
}

int nfs2_col_textures(const uint8_t *col, size_t size, uint16_t **numbers, uint8_t **turns, int *count, ExchangeError *err)
{
    const uint8_t *records = NULL;
    const int n = find_table(col, size, &records);
    *numbers = NULL, *turns = NULL, *count = 0;
    if (n <= 0) return exchange_fail(err, "not the .COL of a Need for Speed II track: it has no texture table"), 0;
    *numbers = malloc((size_t)n * sizeof **numbers), *turns = malloc((size_t)n);
    if (*numbers == NULL || *turns == NULL) {
        free(*numbers), free(*turns);
        *numbers = NULL, *turns = NULL;
        return exchange_fail(err, "out of memory"), 0;
    }
    for (int i = 0; i < n; ++i) {
        const uint8_t *r = records + (size_t)i * RECORD;
        (*numbers)[i] = (uint16_t)u16(r);
        (*turns)[i] = r[3];
    }
    *count = n;
    return 1;
}

const float *nfs2_turn_uv(uint8_t turn)
{
    static const float UV[4][8] = {
        { 0, 0, 1, 0, 1, 1, 0, 1 },   /* as drawn */
        { 1, 0, 0, 0, 0, 1, 1, 1 },   /* mirrored side to side */
        { 0, 0, 0, 1, 1, 1, 1, 0 },   /* a quarter turn, mirrored */
        { 1, 1, 1, 0, 0, 0, 0, 1 },   /* the other quarter */
    };
    return UV[turn & 2 ? 2 : turn & 8 ? 3 : turn == 1 ? 1 : 0];
}

int nfs2_pictures_open(Nfs2Pictures *p, const uint8_t *qfs, size_t size, ExchangeError *err)
{
    memset(p, 0, sizeof *p);
    size_t n = size;
    if (qfs_is_compressed(qfs, size) && (qfs_decompressed_size(qfs, size, &n) != QFS_OK || n > MAX_UNPACKED))
        return exchange_fail(err, "the track's pictures are damaged"), 0;
    if (n == 0 || (p->data = malloc(n)) == NULL) return exchange_fail(err, "out of memory"), 0;
    if (!qfs_is_compressed(qfs, size)) memcpy(p->data, qfs, n);
    else if (qfs_decompress(qfs, size, p->data, n) != QFS_OK) n = 0;
    if (fsh_open(&p->fsh, p->data, n) != FSH_OK) {
        nfs2_pictures_free(p);
        return exchange_fail(err, "the track's pictures are damaged"), 0;
    }
    return 1;
}

void nfs2_pictures_free(Nfs2Pictures *p)
{
    free(p->data);
    memset(p, 0, sizeof *p);
}

enum {
    TYPE_1555 = 0x7e,      /* NFS III's pictures: 16 bits, the top one opaque */
    TYPE_8888 = 0x7d,      /* a few High Stakes pictures: 32 bits, blue first */
    TYPE_PALETTE_1555 = 0x2d,   /* High Stakes': 256 colours as NFS III's pixels, after the 8-bit picture they colour */
    TYPE_COMMENT = 0x6f,
    ENTRY_HEADER = 16,
    COLOURS = 256
};

/* `e` is of `type` with at least `bytes` per pixel of width x height */
static int is_picture(const FshEntry *e, uint8_t type, size_t bytes)
{
    return e->type == type && e->width > 0 && e->height > 0 && e->payload_size / e->width / bytes >= e->height;
}

static void rgb_of_1555(unsigned c, uint8_t *rgba)
{
    if (!(c & 0x8000)) return;
    for (int k = 0; k < 3; ++k) {
        const unsigned five = c >> (10 - 5 * k) & 31;
        rgba[k] = (uint8_t)(five << 3 | five >> 2);
    }
    rgba[3] = 255;
}

/* 1 and *pal the palette that follows `pic`, when one of TYPE_PALETTE_1555 does, whole */
static int own_palette(const FshEntry *pic, FshEntry *pal)
{
    if (pic->block_size < ENTRY_HEADER + (size_t)pic->width * pic->height) return 0;
    const size_t at = pic->block_size - ENTRY_HEADER;   /* from the payload */
    if (at > pic->payload_size || pic->payload_size - at < ENTRY_HEADER + 2 * COLOURS) return 0;
    const uint8_t *head = pic->payload + at;
    if (head[0] != TYPE_PALETTE_1555 || u16(head + 4) != COLOURS) return 0;
    *pal = (FshEntry){ .type = TYPE_PALETTE_1555, .width = COLOURS, .payload = head + ENTRY_HEADER };
    return 1;
}

/* the RGBA of `pic`: 16-bit, or 8-bit under `pal` */
static int pixels_of(const FshEntry *pic, const FshEntry *pal, uint32_t *width, uint32_t *height, uint8_t **rgba, ExchangeError *err)
{
    const size_t pixels = (size_t)pic->width * pic->height;
    if ((*rgba = calloc(pixels, 4)) == NULL) return exchange_fail(err, "out of memory"), 0;
    for (size_t i = 0; i < pixels; ++i) {
        if (pic->type == TYPE_1555) {
            rgb_of_1555(u16(pic->payload + 2 * i), *rgba + 4 * i);
            continue;
        }
        if (pic->type == TYPE_8888) {   /* blue, green, red, alpha; a clear one stays zero, like the 16-bit ones */
            const uint8_t *bgra = pic->payload + 4 * i;
            if (bgra[3] < 128) continue;
            (*rgba)[4 * i] = bgra[2], (*rgba)[4 * i + 1] = bgra[1], (*rgba)[4 * i + 2] = bgra[0], (*rgba)[4 * i + 3] = 255;
            continue;
        }
        const unsigned c = pic->payload[i];
        if (c >= pal->width) continue;
        if (pal->type == TYPE_PALETTE_1555) {
            rgb_of_1555(u16(pal->payload + 2 * c), *rgba + 4 * i);
            continue;
        }
        memcpy(*rgba + 4 * i, pal->payload + 3 * c, 3);
        (*rgba)[4 * i + 3] = 255;
    }
    *width = pic->width, *height = pic->height;
    return 1;
}

/* entry `name` */
static int entry_of(const Nfs2Pictures *p, const char name[4], FshEntry *e)
{
    uint32_t i;
    return fsh_find(&p->fsh, name, &i) == FSH_OK && fsh_entry(&p->fsh, i, e) == FSH_OK;
}

int nfs2_picture_at(const Nfs2Pictures *p, unsigned index, uint32_t *width, uint32_t *height, uint8_t **rgba, ExchangeError *err)
{
    *rgba = NULL;
    FshEntry pic, pal;
    if (fsh_entry(&p->fsh, index, &pic) == FSH_OK) {
        if (is_picture(&pic, TYPE_1555, 2)) return pixels_of(&pic, NULL, width, height, rgba, err);
        if (is_picture(&pic, TYPE_8888, 4)) return pixels_of(&pic, NULL, width, height, rgba, err);
        if (is_picture(&pic, FSH_TYPE_BITMAP, 1) && own_palette(&pic, &pal)) return pixels_of(&pic, &pal, width, height, rgba, err);
    }
    return exchange_fail(err, "the track has no picture %u", index), 0;
}

/* 1 when a comment after the picture at `at` (a chain of blocks, each the offset of the next) says it is the mirrored track's */
static int mirrored(const uint8_t *data, size_t size, size_t at)
{
    static const char MARK[] = "<mirrored>";
    while (at <= size && size - at >= 8 + sizeof MARK - 1) {
        if (data[at] == TYPE_COMMENT) return memcmp(data + at + 8, MARK, sizeof MARK - 1) == 0;   /* a zero ends it, or a line break */
        const size_t next = data[at + 1] | (size_t)data[at + 2] << 8 | (size_t)data[at + 3] << 16;
        if (next == 0) break;
        at += next;
    }
    return 0;
}

void hs_picture_places(const Nfs2Pictures *p, uint16_t *places, int count)
{
    int n = 0;
    for (uint32_t i = 0; n < count && i < p->fsh.count && i < UINT16_MAX; ++i) {
        FshEntry e;
        if (fsh_entry(&p->fsh, i, &e) == FSH_OK && !mirrored(p->fsh.data, p->fsh.size, (size_t)(e.payload - p->fsh.data) - ENTRY_HEADER))
            places[n++] = (uint16_t)i;
    }
    while (n < count) places[n++] = UINT16_MAX;
}

int nfs2_picture(const Nfs2Pictures *p, unsigned number, uint32_t *width, uint32_t *height, uint8_t **rgba, ExchangeError *err)
{
    *rgba = NULL;
    FshEntry pal, pic;
    if (!entry_of(p, "!pal", &pal) || !is_picture(&pal, FSH_TYPE_PALETTE_8BIT, 3) || pal.width > 256 || fsh_entry(&p->fsh, number, &pic) != FSH_OK
        || !is_picture(&pic, FSH_TYPE_BITMAP, 1))
        return exchange_fail(err, "the track has no picture %u", number), 0;
    return pixels_of(&pic, &pal, width, height, rgba, err);
}
