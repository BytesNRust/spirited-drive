/* See fam_build.h. The variants' sizes are the CD's (AL1's terrain), the file's layout is the one chunk.h reads, and each bank goes
 * through shpi_build, so its directory and entries are the ones the CD's banks have. */
#include "formats/fam_build.h"
#include "formats/fam_spec.h"

#include "formats/chunk.h"
#include "formats/fsh.h"
#include "formats/limits.h"
#include "formats/shpi_build.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { FAM_CHILDREN = 4, TABLE_HEAD = 8, TABLE_ENTRY = 4, CHUNK_ALIGN = 4, BITMAP_TYPE = 0x7b, PALETTE_TYPE = 0x22, BANK_PALETTE = 0 };

/* width and height of variants 000..007: the CD's AL1, measured with tnfs-studio unpack (A004 is the one not in a plain halving) */
static const uint16_t LADDER[FAM_VARIANTS][2] = {
    { 128, 256 }, { 64, 128 }, { 32, 64 }, { 16, 32 }, { 32, 96 }, { 16, 48 }, { 8, 24 }, { 4, 12 }
};

/* a fence's two pictures, the CD's AL1 bank 16 (slot 48): 000 and 001; the game draws a fence with the near variants, so with 001 */
static const uint16_t FENCE_LADDER[FAM_FENCE_VARIANTS][2] = { { 64, 64 }, { 80, 40 } };
enum { FILLER_SIDE = 8 };   /* FAM_BANK_FILLER */

enum { SMALL_WIDEST = 64 };   /* FamSource.small_terrain */

static const char LETTERS[FAM_LETTERS] = { 'A', 'B', 'C' };

/* one resampled texture: its variants' pictures and their palette indices */
typedef struct {
    uint32_t width[FAM_VARIANTS], height[FAM_VARIANTS];
    uint8_t *rgba[FAM_VARIANTS];
    uint8_t *index[FAM_VARIANTS];
    unsigned letters;   /* FAM_LETTER_ bits of the letters the bank holds */
    int variants;       /* FAM_VARIANTS, or FAM_FENCE_VARIANTS for a fence's bank */
    int filler;         /* FAM_BANK_FILLER */
    int small;          /* FamSource.small_terrain: variant 000 at 64 x 128, no 001 */
} Terrain;

/* a chunk of a file being made: malloc'd bytes */
typedef struct {
    uint8_t *data;
    size_t len;
} Blob;

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static size_t padded(size_t n) { return (n + CHUNK_ALIGN - 1) & ~(size_t)(CHUNK_ALIGN - 1); }

static void blob_free(Blob *b)
{
    free(b->data);
    b->data = NULL;
    b->len = 0;
}

static void terrain_free(Terrain *t, size_t n)
{
    for (size_t i = 0; i < n; i++)
        for (int v = 0; v < FAM_VARIANTS; v++) free(t[i].rgba[v]), free(t[i].index[v]);
    free(t);
}

/* ---- the limits (formats/limits.h) */

static size_t limit_of(const char *id) { return (size_t)limit_find(id)->max; }

/* a picture's sides go into the 16-bit fields of its entry: 1 to SHPI_MAX_SIDE */
static int picture_fits(const FamPicture *p, const char *what, ExchangeError *err)
{
    if (p->width >= 1 && p->width <= SHPI_MAX_SIDE && p->height >= 1 && p->height <= SHPI_MAX_SIDE) return 1;
    exchange_fail(err, "%s is %u x %u: a side is 1 to %d", what, p->width, p->height, SHPI_MAX_SIDE);
    return 0;
}

/* the pictures a bank holds in `terrain`: one, or one a letter */
static size_t bank_pictures(const FamSource *src) { return src->per_letter ? FAM_LETTERS : 1; }

static int check_pictures(const FamSource *src, ExchangeError *err)
{
    if (src->horizon == NULL) { exchange_fail(err, "a stage needs a horizon picture"); return 0; }
    if (!picture_fits(src->horizon, "the horizon", err)) return 0;
    for (size_t i = 0; i < src->scenery_count; i++)
        if (!picture_fits(&src->scenery[i], "a scenery picture", err)) return 0;
    for (size_t i = 0; i < src->terrain_count * bank_pictures(src); i++)
        if (!picture_fits(&src->terrain[i], "a terrain picture", err)) return 0;
    return 1;
}

static int check_counts(const FamSource *src, ExchangeError *err)
{
    if (src->terrain_count < 2) {
        exchange_fail(err, "%zu terrain textures: a stage needs at least 2 (with one the game takes the stage for a circuit)", src->terrain_count);
        return 0;
    }
    if (src->terrain_count > limit_of("FAM.BANKS_BACKGROUND")) {
        exchange_fail(err, "%zu terrain textures: the game holds at most %zu", src->terrain_count, limit_of("FAM.BANKS_BACKGROUND"));
        return 0;
    }
    if (src->scenery_count > limit_of("FAM.BANKS_FOREGROUND")) {
        exchange_fail(err, "%zu scenery textures: the game holds at most %zu", src->scenery_count, limit_of("FAM.BANKS_FOREGROUND"));
        return 0;
    }
    if (src->terrain_count + src->scenery_count > limit_of("FAM.BANKS_TOTAL")) {
        exchange_fail(err, "%zu terrain and %zu scenery textures: the game holds at most %zu together", src->terrain_count, src->scenery_count,
                      limit_of("FAM.BANKS_TOTAL"));
        return 0;
    }
    return 1;
}

/* the counts first: the pictures are only walked once they are known to be in the game's limits */
static int check_source(const FamSource *src, ExchangeError *err)
{
    return check_counts(src, err) && check_pictures(src, err);
}

/* ---- the wwww table */

/* a "wwww" table of the `n` chunks in `child`, each padded to 4 bytes; the offsets are from the table's own tag */
static int table_build(const Blob *child, size_t n, Blob *out, ExchangeError *err)
{
    size_t total = TABLE_HEAD + TABLE_ENTRY * n;
    for (size_t i = 0; i < n; i++) total += padded(child[i].len);
    uint8_t *b = calloc(total, 1);
    if (b == NULL) { exchange_fail(err, "out of memory"); return 0; }
    memcpy(b, "wwww", 4), put32(b + 4, (uint32_t)n);
    size_t at = TABLE_HEAD + TABLE_ENTRY * n;
    for (size_t i = 0; i < n; i++) {
        if (child[i].len == 0) continue;   /* absent: offset 0 */
        put32(b + TABLE_HEAD + TABLE_ENTRY * i, (uint32_t)at);
        memcpy(b + at, child[i].data, child[i].len);
        at += padded(child[i].len);
    }
    out->data = b;
    out->len = total;
    return 1;
}

/* ---- the banks */

static ShpiDescEntry entry_of(const char name[4], uint8_t type, uint32_t width, uint32_t height, const uint8_t *data, uint32_t place)
{
    ShpiDescEntry e;
    memset(&e, 0, sizeof e);
    memcpy(e.name, name, 4);
    e.type = type;
    e.width = (uint16_t)width;
    e.height = (uint16_t)height;
    e.data = data;
    e.block_size = SHPI_BLOCK_AUTO;
    e.dir_index = place;
    return e;
}

static ShpiDescEntry palette_entry(const uint8_t palette6[FAM_PALETTE_BYTES], uint32_t place)
{
    return entry_of("!pal", PALETTE_TYPE, 0, 0, palette6, place);
}

static int bank_of(ShpiDescEntry *e, size_t n, Blob *out, ExchangeError *err)
{
    return shpi_build(e, n, &out->data, &out->len, err);
}

/* a terrain bank: the palette, then letters A, B, C each with the variants 000..007 (a fence's: 000 and 001). `stride` 1: the three
   letters show t[0]; FAM_LETTERS: each its own */
static int terrain_bank(const Terrain *t, size_t stride, const uint8_t palette6[FAM_PALETTE_BYTES], Blob *out, ExchangeError *err)
{
    enum { ENTRIES = 1 + FAM_LETTERS * FAM_VARIANTS };
    ShpiDescEntry e[ENTRIES];
    e[BANK_PALETTE] = palette_entry(palette6, BANK_PALETTE);
    uint32_t place = 1;
    const unsigned letters = t->letters;
    for (int l = 0; l < FAM_LETTERS; l++, t += stride == 1 ? 0 : 1) {
        if (!(letters & (1u << l))) continue;
        for (int v = 0; v < t->variants; v++) {
            if (v == 1 && t->small) continue;
            const char name[4] = { LETTERS[l], '0', '0', (char)('0' + v) };
            e[place] = entry_of(name, BITMAP_TYPE, t->width[v], t->height[v], t->index[v], place);
            ++place;
        }
    }
    return bank_of(e, place, out, err);
}

/* a bank of one picture under `name` (scenery "0000", the horizon "horz"), its entry's header words `misc` (NULL: zero) */
static int picture_bank(const char name[4], const FamPicture *pic, const int16_t misc[4], const uint8_t palette6[FAM_PALETTE_BYTES], Blob *out, ExchangeError *err)
{
    uint8_t *index = fam_indices(pic, palette6);
    if (index == NULL) { exchange_fail(err, "out of memory"); return 0; }
    ShpiDescEntry e[2];
    e[BANK_PALETTE] = palette_entry(palette6, BANK_PALETTE);
    e[1] = entry_of(name, BITMAP_TYPE, pic->width, pic->height, index, 1);
    if (misc != NULL) memcpy(e[1].misc, misc, sizeof e[1].misc);
    const int ok = bank_of(e, 2, out, err);
    free(index);
    return ok;
}

/* ---- the palette and the terrain's variants */

static int terrain_resample(const FamPicture *src, Terrain *t, ExchangeError *err)
{
    for (int v = 0; v < t->variants; v++) {
        const uint16_t *size = t->variants == FAM_FENCE_VARIANTS ? FENCE_LADDER[v] : LADDER[v];
        if (v == 0 && t->small) size = LADDER[1];
        t->width[v] = t->filler ? FILLER_SIDE : size[0], t->height[v] = t->filler ? FILLER_SIDE : size[1];
        t->rgba[v] = fam_resample(src, t->width[v], t->height[v]);
        if (t->rgba[v] == NULL) { exchange_fail(err, "out of memory"); return 0; }
    }
    return 1;
}

static FamPicture variant_picture(const Terrain *t, int v)
{
    const FamPicture p = { t->width[v], t->height[v], t->rgba[v] };
    return p;
}

/* the palette of every picture the stage shows: each terrain variant, the scenery and the horizon */
static int stage_palette(const FamSource *src, const Terrain *t, uint8_t palette6[FAM_PALETTE_BYTES], ExchangeError *err)
{
    const size_t pictures = src->terrain_count * bank_pictures(src);
    const size_t total = pictures * FAM_VARIANTS + src->scenery_count + 1;
    FamPicture *pics = malloc(total * sizeof *pics);
    if (pics == NULL) { exchange_fail(err, "out of memory"); return 0; }
    size_t k = 0;
    for (size_t i = 0; i < pictures; i++)
        for (int v = 0; v < t[i].variants; v++) pics[k++] = variant_picture(&t[i], v);
    for (size_t i = 0; i < src->scenery_count; i++) pics[k++] = src->scenery[i];
    pics[k++] = *src->horizon;
    const int ok = fam_palette_make_stage(pics, k, src->seen, src->seen_count, src->horizon->rgba, palette6);
    free(pics);
    if (!ok) exchange_fail(err, "out of memory");
    return ok;
}

static int terrain_index(Terrain *t, const uint8_t palette6[FAM_PALETTE_BYTES], ExchangeError *err)
{
    for (int v = 0; v < t->variants; v++) {
        t->index[v] = fam_indices(&(FamPicture){ t->width[v], t->height[v], t->rgba[v] }, palette6);
        if (t->index[v] == NULL) { exchange_fail(err, "out of memory"); return 0; }
    }
    return 1;
}

/* ---- the file */

static int check_size(size_t len, const char *limit, ExchangeError *err)
{
    if (len <= limit_of(limit)) return 1;
    exchange_fail(err, "the FAM would be %zu bytes: the game reads at most %zu", len, limit_of(limit));
    return 0;
}

/* the banks of the table, each freed after the table is built */
static int bank_table(Blob *bank, size_t n, Blob *out, ExchangeError *err)
{
    const int ok = table_build(bank, n, out, err);
    for (size_t i = 0; i < n; i++) blob_free(&bank[i]);
    return ok;
}

static int terrain_table(const Terrain *t, size_t n, size_t stride, const uint8_t palette6[FAM_PALETTE_BYTES], Blob *out, ExchangeError *err)
{
    Blob *bank = calloc(n, sizeof *bank);
    if (bank == NULL) { exchange_fail(err, "out of memory"); return 0; }
    int ok = 1;
    for (size_t i = 0; ok && i < n; i++) ok = terrain_bank(&t[i * stride], stride, palette6, &bank[i], err);
    ok = ok && bank_table(bank, n, out, err);
    free(bank);
    return ok;
}

static int scenery_table(const FamSource *src, const uint8_t palette6[FAM_PALETTE_BYTES], Blob *out, ExchangeError *err)
{
    Blob *bank = calloc(src->scenery_count ? src->scenery_count : 1, sizeof *bank);
    if (bank == NULL) { exchange_fail(err, "out of memory"); return 0; }
    int ok = 1;
    for (size_t i = 0; ok && i < src->scenery_count; i++) ok = picture_bank("0000", &src->scenery[i], NULL, palette6, &bank[i], err);
    ok = ok && bank_table(bank, src->scenery_count, out, err);
    free(bank);
    return ok;
}

static int objects_table(const FamSource *src, Blob *out, ExchangeError *err)
{
    if (src->objects == NULL) return table_build(NULL, 0, out, err);
    Chunk table;
    if (chunk_open(&table, src->objects, src->objects_size) != CHUNK_OK || table.kind != CHUNK_KIND_HEADER)
        return exchange_fail(err, "the scenery objects are no table of a FAM"), 0;
    if ((out->data = malloc(src->objects_size)) == NULL) return exchange_fail(err, "out of memory"), 0;
    memcpy(out->data, src->objects, out->len = src->objects_size);
    return 1;
}

/* the root's four children, in chunk.h's order */
static int root_children(const FamSource *src, Terrain *t, Blob child[FAM_CHILDREN], ExchangeError *err)
{
    uint8_t palette6[FAM_PALETTE_BYTES];
    if (!stage_palette(src, t, palette6, err)) return 0;
    for (size_t i = 0; i < src->terrain_count * bank_pictures(src); i++)
        if (!terrain_index(&t[i], palette6, err)) return 0;
    return terrain_table(t, src->terrain_count, bank_pictures(src), palette6, &child[FAM_CHILD_TERRAIN], err)
        && scenery_table(src, palette6, &child[FAM_CHILD_SCENERY], err)
        && picture_bank("horz", src->horizon, src->horizon_place, palette6, &child[FAM_CHILD_HORIZON], err)
        && objects_table(src, &child[FAM_CHILD_OBJECTS], err);
}

static int file_of(const FamSource *src, Terrain *t, uint8_t **out, size_t *out_len, ExchangeError *err)
{
    Blob child[FAM_CHILDREN];
    memset(child, 0, sizeof child);
    int ok = root_children(src, t, child, err);
    Blob root = { NULL, 0 };
    ok = ok && table_build(child, FAM_CHILDREN, &root, err) && check_size(root.len, src->added ? "PIECE.FILE_SIZE" : "FAM.FILE_SIZE", err);
    for (int i = 0; i < FAM_CHILDREN; i++) blob_free(&child[i]);
    if (ok) *out = root.data, *out_len = root.len;
    else blob_free(&root);
    return ok;
}

int fam_build(const FamSource *src, uint8_t **out, size_t *out_len, ExchangeError *err)
{
    *out = NULL, *out_len = 0;
    if (!check_source(src, err)) return 0;
    const size_t stride = bank_pictures(src), pictures = src->terrain_count * stride;
    Terrain *t = calloc(pictures, sizeof *t);
    if (t == NULL) { exchange_fail(err, "out of memory"); return 0; }
    int ok = 1;
    for (size_t i = 0; ok && i < pictures; i++) {
        const size_t bank = i / stride;
        t[i].letters = src->terrain_letters != NULL ? src->terrain_letters[bank] : FAM_LETTERS_ALL;
        if ((t[i].letters & FAM_LETTERS_ALL) == 0 || (t[i].letters & ~(unsigned)FAM_LETTERS_ALL) != 0) {
            exchange_fail(err, "terrain texture %zu: letters must be some of A, B, C", bank);
            ok = 0;
            break;
        }
        t[i].variants = src->terrain_fence != NULL && src->terrain_fence[bank] ? FAM_FENCE_VARIANTS : FAM_VARIANTS;
        t[i].filler = src->terrain_fence != NULL && src->terrain_fence[bank] == FAM_BANK_FILLER;
        t[i].small = src->small_terrain && t[i].variants == FAM_VARIANTS && src->terrain[i].width <= SMALL_WIDEST;
        ok = terrain_resample(&src->terrain[i], &t[i], err);
    }
    ok = ok && file_of(src, t, out, out_len, err);
    terrain_free(t, pictures);
    return ok;
}

static int is_object(const uint8_t *pair, size_t len)
{
    Chunk c, mesh, bank;
    return chunk_open(&c, pair, len) == CHUNK_OK && c.kind == CHUNK_KIND_HEADER && c.count == 2 && chunk_child(&c, 0, &mesh) == CHUNK_OK &&
           mesh.kind == CHUNK_KIND_MESH && chunk_child(&c, 1, &bank) == CHUNK_OK && bank.kind == CHUNK_KIND_BITMAP;
}

/* a Blob that only looks at the chunk's bytes: not to be freed */
static Blob view(const Chunk *c)
{
    return (Blob){ (uint8_t *)c->data, c->kind == CHUNK_KIND_ABSENT ? 0 : c->size };
}

/* the palette the stage is painted with (its first terrain bank's "!pal", 6-bit); 0 when the file has none */
static int painted_with(const Chunk *root, uint8_t palette6[FAM_PALETTE_BYTES])
{
    Chunk terrain, bank;
    Fsh fsh;
    FshEntry pal;
    uint32_t i;
    uint8_t rgb[FAM_PALETTE_BYTES];
    if (chunk_child(root, FAM_CHILD_TERRAIN, &terrain) != CHUNK_OK || chunk_child(&terrain, 0, &bank) != CHUNK_OK || chunk_bitmaps(&bank, &fsh) != FSH_OK
        || fsh_find(&fsh, "!pal", &i) != FSH_OK || fsh_entry(&fsh, i, &pal) != FSH_OK || fsh_palette_rgb(&pal, rgb) != FSH_OK)
        return 0;
    for (int k = 0; k < FAM_PALETTE_BYTES; ++k) palette6[k] = rgb[k] >> 2;
    return 1;
}

/* The game paints a model with the stage's palette, whatever its own bank says (a CD object's bank says the stage's): *pair again, its pictures' pixels
 * and "!PAL" told in `stage6`, malloc'd into *out; *out stays NULL for a bank that cannot be read or says these colours already. 0 with why in `err`. */
static int in_stage_colours(const Chunk *mesh, const Chunk *bank, const uint8_t stage6[FAM_PALETTE_BYTES], Blob *out, ExchangeError *err)
{
    enum { ENTRIES = 65 };
    ShpiDescEntry e[ENTRIES];
    uint8_t *made[ENTRIES] = { 0 };
    size_t n = 0;
    ShpiHead head;
    ExchangeError unread = { { 0 } };
    if (!shpi_describe(bank->data, bank->size, e, ENTRIES, &n, &unread) || !shpi_describe_head(bank->data, bank->size, &head)) return 1;
    size_t pal = 0;
    while (pal < n && memcmp(e[pal].name, "!PAL", 4) != 0 && memcmp(e[pal].name, "!pal", 4) != 0) ++pal;
    if (pal == n) return 1;
    uint8_t to[FAM_PALETTE_COLOURS];
    int same = 1;
    for (int i = 0; i < FAM_PALETTE_COLOURS; ++i) {
        uint8_t own[3];
        for (int c = 0; c < 3; ++c) own[c] = (uint8_t)(e[pal].type == PALETTE_TYPE ? e[pal].data[3 * i + c] << 2 : e[pal].data[3 * i + c]);
        to[i] = i == FAM_TRANSPARENT ? FAM_TRANSPARENT : fam_palette_index(stage6, own[0], own[1], own[2]);
        for (int c = 0; c < 3; ++c) same &= own[c] >> 2 == stage6[3 * i + c];
    }
    if (same) return 1;
    int ok = 1;
    for (size_t k = 0; ok && k < n; ++k) {
        if (k == pal || e[k].type != BITMAP_TYPE) continue;
        const size_t pixels = (size_t)e[k].width * e[k].height;
        ok = (made[k] = malloc(pixels)) != NULL;
        for (size_t i = 0; ok && i < pixels; ++i) made[k][i] = to[e[k].data[i]];
        if (ok) e[k].data = made[k];
    }
    e[pal].data = stage6, e[pal].type = PALETTE_TYPE;
    Blob banked = { NULL, 0 };
    if (!ok) exchange_fail(err, "out of memory");
    ok = ok && shpi_build_head(&head, e, n, &banked.data, &banked.len, err);
    if (ok) {
        const Blob parts[2] = { view(mesh), banked };
        ok = table_build(parts, 2, out, err);
    }
    blob_free(&banked);
    for (size_t k = 0; k < n; ++k) free(made[k]);
    return ok;
}

int fam_object_add(const uint8_t *fam, size_t len, const uint8_t *pair, size_t pair_len, uint8_t **out, size_t *out_len, ExchangeError *err)
{
    *out = NULL, *out_len = 0;
    Chunk root, objects, one;
    Blob child[FAM_CHILDREN], object[2048];   /* PIECE.OBJECTS */
    if (chunk_open(&root, fam, len) != CHUNK_OK || root.kind != CHUNK_KIND_HEADER || root.count != FAM_CHILDREN ||
        chunk_child(&root, FAM_CHILD_OBJECTS, &objects) != CHUNK_OK || objects.kind != CHUNK_KIND_HEADER)
        return exchange_fail(err, "not a track's art file (FAM)"), 0;
    if (!is_object(pair, pair_len)) return exchange_fail(err, "not a scenery object: a mesh (ORIP) and its bitmaps (SHPI)"), 0;
    const size_t most = limit_of("PIECE.OBJECTS");
    if (objects.count >= most || objects.count >= sizeof object / sizeof object[0])
        return exchange_fail(err, "the track already has %u scenery objects: the game holds at most %zu", objects.count, most), 0;
    for (uint32_t i = 0; i < objects.count; i++) {
        if (chunk_child(&objects, i, &one) != CHUNK_OK) return exchange_fail(err, "scenery object %u cannot be read", i), 0;
        object[i] = view(&one);
    }
    uint8_t stage6[FAM_PALETTE_BYTES];
    Chunk whole, mesh, bank;
    Blob told = { NULL, 0 };
    if (painted_with(&root, stage6) && chunk_open(&whole, pair, pair_len) == CHUNK_OK && chunk_child(&whole, 0, &mesh) == CHUNK_OK &&
        chunk_child(&whole, 1, &bank) == CHUNK_OK && !in_stage_colours(&mesh, &bank, stage6, &told, err))
        return 0;
    object[objects.count] = told.data != NULL ? told : (Blob){ (uint8_t *)pair, pair_len };
    for (uint32_t i = 0; i < FAM_CHILD_OBJECTS; i++) {
        if (chunk_child(&root, i, &one) != CHUNK_OK) {
            blob_free(&told);
            return exchange_fail(err, "not a track's art file (FAM)"), 0;
        }
        child[i] = view(&one);
    }
    Blob table = { NULL, 0 }, made = { NULL, 0 };
    const int tabled = table_build(object, objects.count + 1u, &table, err);
    blob_free(&told);
    if (!tabled) return 0;
    child[FAM_CHILD_OBJECTS] = table;
    const int ok = table_build(child, FAM_CHILDREN, &made, err) && check_size(made.len, "PIECE.FILE_SIZE", err);
    blob_free(&table);
    if (ok) *out = made.data, *out_len = made.len;
    else blob_free(&made);
    return ok;
}
