/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see od1_bank.h. Every offset is checked against the buffer before it is read: the files come from outside. */
#include "formats/od1_bank.h"
#include "formats/glass_bake.h"
#include "formats/car_brake_lamp.h"
#include "formats/car_mask_codec.h"
#include "formats/shpi_build.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

enum { ENTRIES_MOST = 256, HEAD = 16, ENTRY = 8, IMAGE_4BPP = 0x40, IMAGE_8BPP = 0x41, CLUT = 0x23, CLUT_ENTRIES = 16, COLOURS_MOST = 250, SIDE_MOST = 256,
       /* BGR555: pure green marks a tail light's lit area, which the PS1 game recolours in the race; ours is a dark red lamp */
       LAMP_KEY = 0x03E0, LAMP_RED = 18 | 2 << 5 | 3 << 10,
       /* pure black is the see-through colour: the glass's black is one step above it */
       GLASS_BLACK = 1 | 1 << 5 | 1 << 10 };

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t le24(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16; }
static uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }

typedef struct {
    uint16_t colour[COLOURS_MOST];
    int count;
} Palette;

/* the palette index of the BGR555 colour `v`, adding it; -1 when the palette is full. The see-through colour is 0xFF. */
static int index_of(Palette *pal, uint32_t v)
{
    if (v == 0) return 0xFF;
    v &= 0x7FFF;
    if (v == LAMP_KEY) return CAR_BRAKE_LAMP_ENTRY;
    for (int i = 0; i < pal->count; i++)
        if (pal->colour[i] == v) return i;
    if (pal->count == COLOURS_MOST) return -1;
    pal->colour[pal->count] = (uint16_t)v;
    return pal->count++;
}

/* the palette index of `v`, or of the nearest colour it has when it is full */
static int nearest_of(Palette *pal, uint32_t v)
{
    const int index = index_of(pal, v);
    if (index >= 0) return index;
    int best = 0, least = 1 << 30;
    for (int i = 0; i < pal->count; i++) {
        int far = 0;
        for (int c = 0; c < 3; c++) {
            const int d = (int)(pal->colour[i] >> (5 * c) & 31) - (int)(v >> (5 * c) & 31);
            far += d * d;
        }
        if (far < least) least = far, best = i;
    }
    return best;
}

/* 1 when the picture is one texel wide and most of it shades of pure blue: a car's middle pillar, a blue stripe down the side window */
static int blue_pillar(const uint8_t *tex, const uint8_t *colours, size_t stride, int w, int h)
{
    if (w != 1 || h < 2) return 0;
    int blue = 0;
    for (int y = 0; y < h; y++) {
        const uint32_t colour = le16(colours + 2 * (tex[HEAD + (size_t)y * stride] & 15));
        blue += (colour & 0x3FF) == 0 && (colour & 0x7C00) != 0;
    }
    return 2 * blue > h;
}

/* picture `tex` (of `length` bytes) as 8-bit indexes, malloc'd; with `lamps`, the mask of its marker-colour texels too, NULL when it has none */
static uint8_t *picture(const uint8_t *tex, size_t length, Palette *pal, int near, int *w, int *h, uint8_t **lamps, ExchangeError *err)
{
    if (lamps != NULL) *lamps = NULL;
    if (length < HEAD || tex[0] != IMAGE_4BPP) return exchange_fail(err, "a picture that is not 4bpp"), NULL;
    *w = (int)le16(tex + 4), *h = (int)le16(tex + 6);
    if (*w == 0 || *h == 0) {   /* an empty picture that polygons still name: one see-through pixel */
        uint8_t *none = malloc(1);
        if (none == NULL) return exchange_fail(err, "out of memory"), NULL;
        return *none = 0xFF, *w = *h = 1, none;
    }
    const size_t stride = (((size_t)*w + 3) / 4) * 2;   /* VRAM halfwords */
    if (*w > SIDE_MOST || *h > SIDE_MOST || HEAD + stride * (size_t)*h > length) return exchange_fail(err, "a picture runs out"), NULL;
    size_t at = le24(tex + 1);
    while (at >= HEAD && at + HEAD <= length && tex[at] != CLUT) {
        const size_t len = le24(tex + at + 1);
        if (len == 0 || len > length - at) break;
        at += len;
    }
    if (at < HEAD || at + HEAD + 2 * CLUT_ENTRIES > length || tex[at] != CLUT) return exchange_fail(err, "a picture with no colours"), NULL;
    const uint8_t *colours = tex + at + HEAD;
    uint8_t *out = malloc((size_t)*w * (size_t)*h);
    if (out == NULL) return exchange_fail(err, "out of memory"), NULL;
    uint8_t *mask = lamps != NULL ? malloc((size_t)*w * (size_t)*h) : NULL;
    if (lamps != NULL && mask == NULL) return free(out), exchange_fail(err, "out of memory"), NULL;
    const int pillar = blue_pillar(tex, colours, stride, *w, *h);
    int lit = 0;
    for (int y = 0; y < *h; y++)
        for (int x = 0; x < *w; x++) {
            const uint8_t byte = tex[HEAD + (size_t)y * stride + (size_t)x / 2];
            uint32_t colour = le16(colours + 2 * ((x & 1) ? byte >> 4 : byte & 15));
            if (pillar && (colour & 0x3FF) == 0 && (colour & 0x7C00) != 0) {   /* dark grey, as shaded as the blue */
                const uint32_t level = (colour >> 10 & 31) / 3 > 0 ? (colour >> 10 & 31) / 3 : 1;
                colour = level | level << 5 | level << 10;
            }
            const int index = near ? nearest_of(pal, colour) : index_of(pal, colour);
            if (index < 0) return free(out), free(mask), exchange_fail(err, "more than %d colours", COLOURS_MOST), NULL;
            out[y * *w + x] = (uint8_t)index;
            if (mask != NULL) {
                const int key = (colour & 0x7FFF) == LAMP_KEY;
                mask[y * *w + x] = key ? CAR_MASK_BRAKE : CAR_MASK_BODY, lit |= key;
            }
        }
    if (lit) *lamps = mask;
    else free(mask);
    return out;
}

/* the windows' picture: the car's baked glass in the bank's colours; black without one. Opaque */
static void glass(const uint8_t *rgb, uint8_t out[GLASS_BAKE_SIDE * GLASS_BAKE_SIDE], Palette *pal)
{
    for (int i = 0; i < GLASS_BAKE_SIDE * GLASS_BAKE_SIDE; i++) {
        const uint8_t *p = rgb != NULL ? rgb + 3 * i : (const uint8_t[3]){ 0, 0, 0 };
        const uint32_t v = (uint32_t)(p[0] >> 3 | p[1] >> 3 << 5 | p[2] >> 3 << 10);
        out[i] = (uint8_t)nearest_of(pal, v != 0 ? v : GLASS_BLACK);
    }
}

/* entry `i` of the SHPP's `count` pictures: its bytes and their length up to the next one; 0 when it is past the end */
static int entry_of(const uint8_t *psh, size_t size, uint32_t count, uint32_t i, const uint8_t **tex, size_t *length)
{
    const size_t at = le32(psh + HEAD + ENTRY * i + 4);
    size_t end = size;
    for (uint32_t k = 0; k < count; k++) {
        const size_t next = le32(psh + HEAD + ENTRY * k + 4);
        if (next > at && next < end) end = next;
    }
    if (at >= size) return 0;
    *tex = psh + at, *length = end - at;
    return 1;
}

/* the SHPP's count of pictures; 0 with `err` when the bytes are not one */
static uint32_t pictures_of(const uint8_t *psh, size_t size, ExchangeError *err)
{
    if (psh == NULL || size < HEAD || memcmp(psh, "SHPP", 4) != 0) return exchange_fail(err, "not a SHPP bank"), 0;
    const uint32_t count = le32(psh + 8);
    if (count == 0 || count > ENTRIES_MOST || count > (size - HEAD) / ENTRY) return exchange_fail(err, "not a SHPP bank"), 0;
    return count;
}

static int colours_of_4bpp(const uint8_t *tex, size_t length, Od1Picture *out, ExchangeError *err)
{
    Palette pal = { { 0 }, 0 };
    uint8_t *indexes = picture(tex, length, &pal, 0, &out->w, &out->h, NULL, err);
    if (indexes == NULL) return 0;
    const size_t n = (size_t)out->w * (size_t)out->h;
    out->pixels = malloc(n * sizeof *out->pixels);
    if (out->pixels == NULL) return free(indexes), exchange_fail(err, "out of memory"), 0;
    for (size_t k = 0; k < n; k++) {
        const uint32_t colour = indexes[k] == 0xFF ? 0 : indexes[k] == CAR_BRAKE_LAMP_ENTRY ? LAMP_KEY : pal.colour[indexes[k]];
        out->pixels[k] = (uint16_t)(indexes[k] == 0xFF ? 0 : colour | 0x8000);
    }
    free(indexes);
    return 1;
}

/* as picture(), with its 256 colours; rows are whole VRAM halfwords */
static int colours_of_8bpp(const uint8_t *tex, size_t length, Od1Picture *out, ExchangeError *err)
{
    if (length < HEAD) return exchange_fail(err, "a picture runs out"), 0;
    out->w = (int)le16(tex + 4), out->h = (int)le16(tex + 6);
    const size_t stride = ((size_t)out->w + 1) / 2 * 2;
    if (out->w == 0 || out->h == 0 || out->w > SIDE_MOST || out->h > SIDE_MOST || HEAD + stride * (size_t)out->h > length)
        return exchange_fail(err, "a picture runs out"), 0;
    size_t at = le24(tex + 1);
    while (at >= HEAD && at + HEAD <= length && tex[at] != CLUT) {
        const size_t len = le24(tex + at + 1);
        if (len == 0 || len > length - at) break;
        at += len;
    }
    if (at < HEAD || at + HEAD > length || tex[at] != CLUT) return exchange_fail(err, "a picture with no colours"), 0;
    const uint32_t colours = le16(tex + at + 4);   /* as many as it uses: 64 on the disc's wheels */
    if (colours == 0 || colours > 256 || at + HEAD + 2 * colours > length) return exchange_fail(err, "a picture with no colours"), 0;
    out->pixels = malloc((size_t)out->w * (size_t)out->h * sizeof *out->pixels);
    if (out->pixels == NULL) return exchange_fail(err, "out of memory"), 0;
    for (int y = 0; y < out->h; y++)
        for (int x = 0; x < out->w; x++) {
            const uint32_t i = tex[HEAD + (size_t)y * stride + (size_t)x];
            const uint32_t colour = i < colours ? le16(tex + at + HEAD + 2 * i) : 0;
            out->pixels[y * out->w + x] = (uint16_t)(colour == 0 ? 0 : colour | 0x8000);
        }
    return 1;
}

int od1_picture(const uint8_t *psh, size_t size, const char name[4], Od1Picture *out, ExchangeError *err)
{
    const uint32_t count = pictures_of(psh, size, err);
    if (count == 0) return 0;
    for (uint32_t i = 0; i < count; i++) {
        if (memcmp(psh + HEAD + ENTRY * i, name, 4) != 0) continue;
        const uint8_t *tex;
        size_t length;
        if (!entry_of(psh, size, count, i, &tex, &length)) return exchange_fail(err, "a picture past the end"), 0;
        if (!(length > 0 && tex[0] == IMAGE_8BPP ? colours_of_8bpp(tex, length, out, err) : colours_of_4bpp(tex, length, out, err))) return 0;
        out->x = (int16_t)le16(tex + 8), out->y = (int16_t)le16(tex + 10);
        return 1;
    }
    return exchange_fail(err, "no picture of that name"), 0;
}

int od1_bank_lamps(const uint8_t *psh, size_t size, Od1LampFn fn, void *ctx, ExchangeError *err)
{
    const uint32_t count = pictures_of(psh, size, err);
    if (count == 0) return 0;
    Palette pal = { { 0 }, 0 };
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *tex;
        size_t length;
        if (!entry_of(psh, size, count, i, &tex, &length)) return exchange_fail(err, "a picture past the end"), 0;
        int w = 0, h = 0;
        uint8_t *lamps, *pixels = picture(tex, length, &pal, 0, &w, &h, &lamps, err);
        if (pixels == NULL) return 0;
        free(pixels);
        if (lamps == NULL) continue;
        const char *name = (const char *)psh + HEAD + ENTRY * i;
        int named = 1;
        for (int k = 0; k < 4; k++) named &= isalnum((unsigned char)name[k]) != 0;
        const int ok = !named || fn(ctx, name, lamps, w, h);
        free(lamps);
        if (!ok) return 0;
    }
    return 1;
}

/* a picture of the second bank, beside the first's of its name */
typedef struct {
    uint8_t *pixels;
    int w, h, first;
    char name[4];
} Second;

/* the pictures of `other` that the first bank has by name, as indexes; -1 when one is of another size or cannot be read */
static int second_pictures(const uint8_t *other, size_t size, const ShpiDescEntry *first, uint32_t first_n, Palette *pal, Second out[ENTRIES_MOST])
{
    ExchangeError ignored = { { 0 } };
    const uint32_t count = pictures_of(other, size, &ignored);
    if (count == 0) return -1;
    int n = 0;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *entry = other + HEAD + ENTRY * i, *tex;
        size_t length;
        uint32_t k = 0;
        while (k < first_n && memcmp(first[k].name, entry, 4) != 0) k++;
        if (k == first_n) continue;
        Second *s = &out[n];
        if (!entry_of(other, size, count, i, &tex, &length) || (s->pixels = picture(tex, length, pal, 1, &s->w, &s->h, NULL, &ignored)) == NULL) return -1;
        n++;
        s->first = (int)k, memcpy(s->name, entry, 4);
        if (s->w != first[k].width || s->h != first[k].height) return -1;
    }
    return n;
}

int od1_bank_pair(const uint8_t *psh, size_t size, const uint8_t *other, size_t other_size, Od1SkinFn fn, void *ctx, const uint8_t *baked, uint8_t **out, size_t *out_size,
                  ExchangeError *err)
{
    const uint32_t count = pictures_of(psh, size, err);
    if (count == 0) return 0;
    ShpiDescEntry entries[ENTRIES_MOST + 3];
    uint8_t glazed[GLASS_BAKE_SIDE * GLASS_BAKE_SIDE];
    uint8_t *pixels[ENTRIES_MOST] = { 0 }, palette[SHPI_PALETTE_BYTES] = { 0 }, own[SHPI_PALETTE_BYTES];
    Second second[ENTRIES_MOST] = { { 0 } };
    Palette pal = { { 0 }, 0 };
    memset(entries, 0, sizeof entries);
    int ok = 1, second_n = 0;
    for (uint32_t i = 0; i < count && ok; i++) {
        const uint8_t *entry = psh + HEAD + ENTRY * i, *tex;
        size_t length;
        int w = 0, h = 0;
        if (!entry_of(psh, size, count, i, &tex, &length)) ok = (exchange_fail(err, "a picture past the end"), 0);
        else ok = (pixels[i] = picture(tex, length, &pal, 0, &w, &h, NULL, err)) != NULL;
        ShpiDescEntry *e = &entries[i + 2];
        memcpy(e->name, entry, 4);
        e->type = 0x7b, e->width = (uint16_t)w, e->height = (uint16_t)h, e->data = pixels[i];
        e->block_size = SHPI_BLOCK_AUTO, e->dir_index = i + 2;
    }
    if (ok) {
        glass(baked, glazed, &pal);
        ShpiDescEntry *g = &entries[count + 2];
        memcpy(g->name, OD1_GLASS_PICTURE, 4);
        g->type = 0x7b, g->width = g->height = GLASS_BAKE_SIDE, g->data = glazed;
        g->block_size = SHPI_BLOCK_AUTO, g->dir_index = count + 2;
        /* after the car's own colours and the glass, so that the car is the same with a second bank or without */
        if (other != NULL) second_n = second_pictures(other, other_size, entries + 2, count, &pal, second);
        for (int i = 0; i < pal.count; i++)
            for (int c = 0; c < 3; c++) palette[3 * i + c] = (uint8_t)(((pal.colour[i] >> (5 * c)) & 31) << 3);
        /* 0xFA..0xFF as the PC's own cars have them: the lights and the see-through index */
        static const uint8_t FIXED[6 * 3] = { 48, 8, 16, 164, 56, 72, 148, 64, 72, 140, 56, 64, 172, 252, 64, 0, 0, 252 };
        memcpy(palette + 3 * 0xFA, FIXED, sizeof FIXED);
        /* the lamp's marker takes the entry the race lights and unlights by its index, as on the PC's own cars */
        for (int c = 0; c < 3; c++) palette[3 * CAR_BRAKE_LAMP_ENTRY + c] = (uint8_t)(((LAMP_RED >> (5 * c)) & 31) << 3);
        memcpy(entries[0].name, "!PAL", 4);
        entries[0].type = 0x24, entries[0].width = 256, entries[0].height = 3, entries[0].misc[0] = 256;
        entries[0].data = palette, entries[0].block_size = SHPI_BLOCK_AUTO;
        /* !xxx: the player's own colours, which the car loader asks for: the same, 6 bits a channel */
        for (int i = 0; i < SHPI_PALETTE_BYTES; i++) own[i] = (uint8_t)(palette[i] >> 2);
        entries[1] = entries[0];
        memcpy(entries[1].name, "!xxx", 4);
        entries[1].type = 0x22, entries[1].misc[0] = 0, entries[1].data = own, entries[1].dir_index = 1;
        ok = shpi_build(entries, count + 3, out, out_size, err);
    }
    for (int i = 0; ok && fn != NULL && i < second_n; i++) {
        const Second *s = &second[i];
        if (memcmp(s->pixels, pixels[s->first], (size_t)s->w * (size_t)s->h) != 0) ok = fn(ctx, s->name, s->pixels, s->w, s->h, palette);
        if (!ok) free(*out), *out = NULL;
    }
    for (int i = 0; i < ENTRIES_MOST; i++) free(second[i].pixels);
    for (uint32_t i = 0; i < count; i++) free(pixels[i]);
    return !ok ? 0 : second_n < 0 ? 2 : 1;
}

int od1_bank(const uint8_t *psh, size_t size, uint8_t **out, size_t *out_size, ExchangeError *err)
{
    return od1_bank_pair(psh, size, NULL, 0, NULL, NULL, NULL, out, out_size, err) != 0;
}

/* the loading screens: 640 x 240, drawn with each line twice; "LOADING..." is painted from line 183 down, in the bottom right */
enum { IMAGE_16BPP = 0x42, LOAD_W = 640, PHOTO_X = 81, PHOTO_W = 478, PHOTO_Y = 46, PHOTO_LINES = 137 };

uint8_t *od1_photo_rgb(const uint8_t *psh, size_t size, int *w, int *h, ExchangeError *err)
{
    const uint32_t count = pictures_of(psh, size, err);
    if (count == 0) return NULL;
    for (uint32_t i = 0; i < count; i++) {
        if (memcmp(psh + HEAD + ENTRY * i, "load", 4) != 0) continue;
        const uint8_t *tex;
        size_t length;
        if (!entry_of(psh, size, count, i, &tex, &length) || length < HEAD || tex[0] != IMAGE_16BPP || le16(tex + 4) != LOAD_W ||
            le16(tex + 6) < PHOTO_Y + PHOTO_LINES || length < HEAD + (size_t)2 * LOAD_W * le16(tex + 6))
            return exchange_fail(err, "not a loading screen"), NULL;
        uint8_t *rgb = malloc((size_t)PHOTO_W * PHOTO_LINES * 2 * 3);
        if (rgb == NULL) return exchange_fail(err, "out of memory"), NULL;
        for (int y = 0; y < PHOTO_LINES * 2; y++)
            for (int x = 0; x < PHOTO_W; x++) {
                const uint32_t v = le16(tex + HEAD + 2 * ((size_t)(PHOTO_Y + y / 2) * LOAD_W + PHOTO_X + x));
                uint8_t *out = rgb + 3 * ((size_t)y * PHOTO_W + x);
                for (int c = 0; c < 3; c++) {
                    const uint32_t five = v >> (5 * c) & 31;
                    out[c] = (uint8_t)(five << 3 | five >> 2);
                }
            }
        *w = PHOTO_W, *h = PHOTO_LINES * 2;
        return rgb;
    }
    return exchange_fail(err, "no loading screen"), NULL;
}
