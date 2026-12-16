/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The car's own palette (CarImportIn.own_ramp): the paint's shades first, then a median cut of the pictures' and the tyres' colours, and the
 * donor's last six entries (police lights, the car slot's colour, clear). The tyres' bitmaps are refitted to it. A palette is 6-bit (0x22,
 * the CD's near banks and !xxx) or 8-bit (0x24, its far banks); the work is done in 6 bits. See car_import.h. */
#include "formats/car_import_internal.h"
#include "formats/png.h"

#include <stdlib.h>
#include <string.h>

enum { CUBE = 1 << 18, OWN = 250, CLEAR_UNDER = 128 };

typedef struct { uint8_t c[3]; uint32_t n; } Colour;
typedef struct { size_t from, to; int widest; uint64_t score; } Box;

static int key(int r, int g, int b) { return r << 12 | g << 6 | b; }

static int cmp_r(const void *a, const void *b) { return ((const Colour *)a)->c[0] - ((const Colour *)b)->c[0]; }
static int cmp_g(const void *a, const void *b) { return ((const Colour *)a)->c[1] - ((const Colour *)b)->c[1]; }
static int cmp_b(const void *a, const void *b) { return ((const Colour *)a)->c[2] - ((const Colour *)b)->c[2]; }

static void score(const Colour *c, Box *b)
{
    int lo[3] = { 64, 64, 64 }, hi[3] = { -1, -1, -1 };
    uint64_t n = 0;
    for (size_t i = b->from; i < b->to; i++) {
        for (int k = 0; k < 3; k++) lo[k] = c[i].c[k] < lo[k] ? c[i].c[k] : lo[k], hi[k] = c[i].c[k] > hi[k] ? c[i].c[k] : hi[k];
        n += c[i].n;
    }
    b->widest = 0;
    for (int k = 1; k < 3; k++) if (hi[k] - lo[k] > hi[b->widest] - lo[b->widest]) b->widest = k;
    const uint64_t spread = b->to - b->from < 2 ? 0 : (uint64_t)(hi[b->widest] - lo[b->widest]);
    b->score = spread * spread * n;
}

/* up to `want` colours of the `count` in `c` into `out` (3 bytes each); how many */
static int median_cut(Colour *c, size_t count, int want, uint8_t *out)
{
    static int (*const BY[3])(const void *, const void *) = { cmp_r, cmp_g, cmp_b };
    Box box[OWN];
    int boxes = count > 0;
    box[0] = (Box){ 0, count, 0, 0 };
    if (boxes) score(c, &box[0]);
    while (boxes > 0 && boxes < want) {
        int w = 0;
        for (int i = 1; i < boxes; i++) if (box[i].score > box[w].score) w = i;
        Box *b = &box[w];
        if (b->score == 0) break;
        qsort(c + b->from, b->to - b->from, sizeof *c, BY[b->widest]);
        uint64_t half = 0, seen = 0;
        for (size_t i = b->from; i < b->to; i++) half += c[i].n;
        size_t at = b->from;
        while (at + 1 < b->to && seen * 2 < half) seen += c[at++].n;
        if (at == b->from) at++;
        box[boxes] = (Box){ at, b->to, 0, 0 };
        b->to = at;
        score(c, b), score(c, &box[boxes]);
        boxes++;
    }
    for (int i = 0; i < boxes; i++) {
        uint64_t sum[3] = { 0 }, n = 0;
        for (size_t k = box[i].from; k < box[i].to; k++) {
            for (int j = 0; j < 3; j++) sum[j] += (uint64_t)c[k].c[j] * c[k].n;
            n += c[k].n;
        }
        for (int j = 0; j < 3; j++) out[3 * i + j] = (uint8_t)((sum[j] + n / 2) / n);
    }
    return boxes;
}

static int count_picture(const SetFile *f, const char *name, uint32_t *histogram, ExchangeError *err)
{
    PngImage img;
    const PngResult r = png_read(f->data, f->size, &img);
    if (r != PNG_OK) { exchange_fail(err, "%s: %s", name, png_result_str(r)); return 0; }
    for (size_t i = 0; i < (size_t)img.width * img.height; i++) {
        const uint8_t *c = img.indexed ? img.palette + 3 * img.pixels[i] : img.pixels + 4 * i;
        if (img.indexed || c[3] >= CLEAR_UNDER) histogram[key(c[0] >> 2, c[1] >> 2, c[2] >> 2)]++;
    }
    png_free(img.pixels);
    return 1;
}

/* the colours of the pictures the materials name */
static int count_pictures(const ObjModel *obj, const FileSet *pngs, uint32_t *histogram, ExchangeError *err)
{
    for (uint32_t m = 0; m < obj->material_count; m++) {
        const SetFile *f = obj->materials[m].texture[0] && pngs != NULL ? fileset_find(pngs, obj->materials[m].texture) : NULL;
        if (f == NULL) continue;   /* the bank's own step says what is missing */
        if (!count_picture(f, obj->materials[m].texture, histogram, err)) return 0;
    }
    return 1;
}

/* !PAL and !xxx are palettes by name: 25 of the CD's high banks type their !xxx 0x7b, as a bitmap */
static int is_bitmap(const ShpiDescEntry *e)
{
    return e->type == 0x7b && memcmp(e->name, "!PAL", 4) != 0 && memcmp(e->name, "!xxx", 4) != 0;
}

static uint8_t *owned_bytes(CarImportBank *bank, size_t n, ExchangeError *err)
{
    if (!ci_grow((void **)&bank->owned, bank->owned_count + 1, sizeof *bank->owned, err)) return NULL;
    uint8_t *p = malloc(n ? n : 1);
    if (p == NULL) { exchange_fail(err, "out of memory"); return NULL; }
    return bank->owned[bank->owned_count++] = p;
}

static uint8_t nearest(const uint8_t *pal, const uint8_t c[3])
{
    int best = 0, best_d = 1 << 30;
    for (int i = 0; i < OWN && best_d > 0; i++) {
        const int r = pal[3 * i] - c[0], g = pal[3 * i + 1] - c[1], b = pal[3 * i + 2] - c[2];
        const int d = r * r + g * g + b * b;
        if (d < best_d) best_d = d, best = i;
    }
    return (uint8_t)best;
}

int ci_bank_own_palette(CarImportBank *bank, const CarImportIn *in, const ObjModel *obj, const FileSet *pngs, const FileSet *more,
                        ExchangeError *err)
{
    ShpiDescEntry *pal = NULL, *xxx = NULL;
    for (size_t i = 0; i < bank->count; i++) {
        if (memcmp(bank->entry[i].name, "!PAL", 4) == 0) pal = &bank->entry[i];
        if (memcmp(bank->entry[i].name, "!xxx", 4) == 0) xxx = &bank->entry[i];
    }
    if (pal == NULL || (pal->type != 0x22 && pal->type != 0x24)) { exchange_fail(err, "the donor's bank has no !PAL of type 0x22 or 0x24"); return 0; }
    const int shift = pal->type == 0x24 ? 2 : 0;
    uint8_t was[SHPI_PALETTE_BYTES];
    for (int i = 0; i < SHPI_PALETTE_BYTES; i++) was[i] = (uint8_t)(pal->data[i] >> shift & 63);
    uint32_t *histogram = calloc(CUBE, sizeof *histogram);
    Colour *colours = NULL;
    int ok = histogram != NULL && count_pictures(obj, pngs, histogram, err);
    if (histogram == NULL) exchange_fail(err, "out of memory");
    for (size_t i = 0; ok && more != NULL && i < more->count; i++) ok = count_picture(&more->file[i], more->file[i].name, histogram, err);
    for (size_t i = 0; ok && i < bank->count; i++) {
        const ShpiDescEntry *e = &bank->entry[i];
        for (size_t k = 0; is_bitmap(e) && k < (size_t)e->width * e->height; k++)
            if (e->data[k] < OWN) histogram[key(was[3 * e->data[k]], was[3 * e->data[k] + 1], was[3 * e->data[k] + 2])]++;
    }
    size_t count = 0;
    for (int i = 0; ok && i < CUBE; i++) count += histogram[i] != 0;
    if (ok && (colours = malloc((count ? count : 1) * sizeof *colours)) == NULL) exchange_fail(err, "out of memory"), ok = 0;
    for (int i = 0, n = 0; ok && i < CUBE; i++)
        if (histogram[i]) colours[n++] = (Colour){ { (uint8_t)(i >> 12), (uint8_t)(i >> 6 & 63), (uint8_t)(i & 63) }, histogram[i] };
    uint8_t *own = ok ? owned_bytes(bank, SHPI_PALETTE_BYTES, err) : NULL;
    ok = own != NULL;
    if (ok) {
        memset(own, 0, SHPI_PALETTE_BYTES);
        memcpy(own, in->own_ramp, CAR_IMPORT_RAMP * 3);
        median_cut(colours, count, OWN - CAR_IMPORT_RAMP, own + CAR_IMPORT_RAMP * 3);
    }
    for (size_t i = 0; ok && i < bank->count; i++) {   /* the tyres, refitted */
        ShpiDescEntry *e = &bank->entry[i];
        if (!is_bitmap(e)) continue;
        const size_t size = (size_t)e->width * e->height;
        uint8_t *px = owned_bytes(bank, size, err);
        if (!(ok = px != NULL)) break;
        for (size_t k = 0; k < size; k++) px[k] = e->data[k] < OWN ? nearest(own, was + 3 * e->data[k]) : e->data[k];
        e->data = px;
    }
    /* !xxx: the player's colours, 768 bytes in 6 bits whatever the donor typed it. A donor's of 256 bytes is no palette: the rest is ours */
    if (ok && xxx != NULL) {
        uint8_t *x = owned_bytes(bank, SHPI_PALETTE_BYTES, err);
        if ((ok = x != NULL)) {
            const int whole = (size_t)xxx->width * xxx->height == SHPI_PALETTE_BYTES;
            memcpy(x, whole ? xxx->data : own, SHPI_PALETTE_BYTES);
            memcpy(x, in->own_ramp, CAR_IMPORT_RAMP * 3);
            xxx->type = 0x22, xxx->width = 256, xxx->height = 3, xxx->data = x;
            xxx->block_size = SHPI_BLOCK_AUTO;
        }
    }
    if (ok) {   /* back to the donor's depth, its own last six entries as they were */
        for (int i = 0; i < OWN * 3; i++) own[i] = (uint8_t)(own[i] << shift);
        memcpy(own + OWN * 3, pal->data + OWN * 3, SHPI_PALETTE_BYTES - OWN * 3);
        pal->data = own;
    }
    free(histogram), free(colours);
    return ok;
}
