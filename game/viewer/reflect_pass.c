#include "game/viewer/reflect_pass.h"

#include "game/race/headlight_pool.h"
#include "game/race/reflector.h"
#include "game/race/track_art.h"

#include <stdlib.h>
#include <string.h>

enum { ENTRIES_MAX = 192, TRANSPARENT_INDEX = 0xff, ROWS_MAX = 16 };

typedef struct {
    const uint8_t *key;   /* the bitmap's payload: the texture is found by it, whichever FshEntry struct is drawn */
    FshEntry copy, thin_copy[2];   /* the same with half and a quarter of the lit texels (reflector_thin) */
    uint8_t *mask, *pixels;
    size_t count;
    int fresh;            /* the copy's pixels are of the palette now */
} Entry;

static Entry entries[ENTRIES_MAX];
static int entry_count;
static int lamps_on, dark_now;
static double lamp_x, lamp_z, head_x, head_z;
static uint8_t made_palette[768];
static int palette_made;
static uint8_t tables[REFLECTOR_LEVELS][256];
static uint8_t row_tables[REFLECTOR_LEVELS][ROWS_MAX][256];   /* the same, a row for each darkness step of the road's per-pixel path */
static int tables_fresh;
static uint8_t ramp[REFLECTOR_FAMILIES][4];   /* each family's entries, dimmest first */
static int ramp_len[REFLECTOR_FAMILIES];

static const TrackArt *registered_art;

void reflect_pass_forget_art(void)
{
    if (registered_art != NULL) reflect_pass_reset();
    registered_art = NULL;
}

int reflect_pass_register_art(const TrackArt *art, const uint8_t *(*mask_for)(const TrackTexture *t))
{
    if (art != NULL && art == registered_art) return -1;
    reflect_pass_reset();
    registered_art = art;
    if (art == NULL || mask_for == NULL) return 0;
    for (int s = 0; s < TRACK_TEXTURE_SLOTS; s++) {   /* a road slot: its variants are the same picture smaller (the mask is the base's, resampled) */
        const TrackTexture *base = &art->slots[s][0];
        const uint8_t *mask = base->present ? mask_for(base) : NULL;
        for (int v = 0; mask != NULL && v < TRACK_TEXTURE_VARIANTS; v++)
            if (art->slots[s][v].present) reflect_pass_add(&art->slots[s][v].bitmap, mask, base->bitmap.width, base->bitmap.height);
    }
    for (int i = 0; i < TRACK_SCENERY_TEXTURES; i++) {
        const TrackTexture *t = &art->scenery[i];
        const uint8_t *mask = t->present ? mask_for(t) : NULL;
        if (mask != NULL) reflect_pass_add(&t->bitmap, mask, t->bitmap.width, t->bitmap.height);
    }
    for (int i = 0; i < art->shade_count; i++) {   /* port (track_shade.h): a lighter copy of a road texture, with the painted one's mask; last, so a full table drops copies, not signs */
        const TrackTexture *base = &art->slots[art->shade_of[i]][0];
        const uint8_t *mask = base->present ? mask_for(base) : NULL;
        for (int v = 0; mask != NULL && v < TRACK_TEXTURE_VARIANTS; v++)
            if (art->shade[i][v].present) reflect_pass_add(&art->shade[i][v].bitmap, mask, base->bitmap.width, base->bitmap.height);
    }
    return reflect_pass_count();
}

void reflect_pass_reset(void)
{
    for (int i = 0; i < entry_count; i++) free(entries[i].mask), free(entries[i].pixels);
    memset(entries, 0, sizeof entries);
    entry_count = 0, lamps_on = 0, palette_made = 0, tables_fresh = 0;
}

int reflect_pass_count(void) { return entry_count; }

int reflect_pass_add(const FshEntry *bitmap, const uint8_t *mask, int mw, int mh)
{
    if (bitmap == NULL || bitmap->payload == NULL || mask == NULL || entry_count >= ENTRIES_MAX || bitmap->width == 0 || bitmap->height == 0) return 0;
    const size_t count = (size_t)bitmap->width * bitmap->height;
    if (bitmap->payload_size < count) return 0;
    for (int i = 0; i < entry_count; i++)
        if (entries[i].key == bitmap->payload) return 0;
    Entry e = { .key = bitmap->payload, .copy = *bitmap, .count = count };
    e.mask = malloc(count), e.pixels = malloc(count * 3);   /* the copy, then the half, then the quarter */
    if (e.mask == NULL || e.pixels == NULL) {
        free(e.mask), free(e.pixels);
        return 0;
    }
    if (mw == bitmap->width && mh == bitmap->height) memcpy(e.mask, mask, count);
    else reflector_mask_scale(mask, mw, mh, e.mask, bitmap->width, bitmap->height);
    size_t shining = 0;
    for (size_t i = 0; i < count; i++) shining += e.mask[i] != 0;
    if (shining == 0) {   /* a mask with nothing in it (a texture we left blank): no second pass for it */
        free(e.mask), free(e.pixels);
        return 0;
    }
    e.copy.payload = e.pixels, e.copy.payload_size = count;
    for (int k = 0; k < 2; k++) e.thin_copy[k] = e.copy, e.thin_copy[k].payload = e.pixels + count * (size_t)(k + 1);
    entries[entry_count++] = e;
    return 1;
}

void reflect_pass_frame(int on, double x, double z, double hx, double hz, int dark, const uint8_t palette[768])
{
    lamps_on = on != 0, dark_now = dark != 0;
    lamp_x = x, lamp_z = z, head_x = hx, head_z = hz;
    if (palette != NULL && (!palette_made || memcmp(made_palette, palette, sizeof made_palette) != 0)) {   /* the bitmaps are remapped in place to the screen palette: remake the copies and tables */
        memcpy(made_palette, palette, sizeof made_palette);
        palette_made = 1, tables_fresh = 0;
        for (int i = 0; i < entry_count; i++) entries[i].fresh = 0;
    }
}

int reflect_pass_active(void) { return entry_count > 0 && lamps_on && dark_now && palette_made && (ramp_len[0] | ramp_len[1] | ramp_len[2]) != 0; }

int reflect_pass_gain(double x, double z, double height)
{
    const double dx = x - lamp_x, dz = z - lamp_z;
    const double forward = dx * head_x + dz * head_z - (CONE_LAMP_FORWARD_CM / 100.0), lateral = dx * head_z - dz * head_x;
    return reflector_gain(forward, lateral, height, reflect_pass_active());
}

const FshEntry *reflect_pass_copy(const FshEntry *t)
{
    if (t == NULL || t->payload == NULL) return NULL;
    for (int i = 0; i < entry_count; i++) {
        Entry *e = &entries[i];
        if (e->key != t->payload) continue;
        if (!e->fresh) {
            for (size_t k = 0; k < e->count; k++) e->pixels[k] = e->mask[k] ? t->payload[k] : TRANSPARENT_INDEX;
            const size_t w = e->copy.width ? e->copy.width : 1;
            for (size_t k = 0; k < e->count; k++) {   /* the thinned copies: a chessboard of the lit texels, and every other texel of every other row */
                const size_t x = k % w, y = k / w;
                e->pixels[e->count + k] = ((x + y) & 1) == 0 ? e->pixels[k] : TRANSPARENT_INDEX;
                e->pixels[2 * e->count + k] = (x & 1) == 0 && (y & 1) == 0 ? e->pixels[k] : TRANSPARENT_INDEX;
            }
            e->copy.type = TRACK_TEXTURE_TRANSPARENT_TYPE;   /* the draw is told so as well */
            e->thin_copy[0].type = e->thin_copy[1].type = TRACK_TEXTURE_TRANSPARENT_TYPE;
            e->fresh = 1;
        }
        return &e->copy;
    }
    return NULL;
}

const FshEntry *reflect_pass_thin_copy(const FshEntry *copy, int thin)
{
    if (copy == NULL || thin < 1) return copy;
    for (int i = 0; i < entry_count; i++)
        if (&entries[i].copy == copy) return &entries[i].thin_copy[thin > 1 ? 1 : 0];
    return copy;
}

static void add_entry(ReflectorFamily family, uint8_t entry)
{
    if (entry != 0 && ramp_len[family] < 4) ramp[family][ramp_len[family]++] = entry;
}

void reflect_pass_set_entries(const uint8_t street[3], uint8_t window, uint8_t brake_lit, uint8_t position, uint8_t headlight, uint8_t reverse)
{
    uint8_t before[sizeof ramp];
    int before_len[REFLECTOR_FAMILIES];
    memcpy(before, ramp, sizeof ramp), memcpy(before_len, ramp_len, sizeof ramp_len);
    memset(ramp, 0, sizeof ramp), memset(ramp_len, 0, sizeof ramp_len);
    add_entry(REFLECTOR_RED, position), add_entry(REFLECTOR_RED, brake_lit);
    if (street != NULL) add_entry(REFLECTOR_WARM, street[2]), add_entry(REFLECTOR_WARM, street[1]), add_entry(REFLECTOR_WARM, street[0]);
    else add_entry(REFLECTOR_WARM, window);
    add_entry(REFLECTOR_WHITE, headlight), add_entry(REFLECTOR_WHITE, reverse);
    for (int f = 0; f < REFLECTOR_FAMILIES; f++)   /* a family with none borrows the first family that has */
        if (ramp_len[f] == 0)
            for (int o = 0; o < REFLECTOR_FAMILIES && ramp_len[f] == 0; o++)
                if (ramp_len[o] > 0) memcpy(ramp[f], ramp[o], sizeof ramp[f]), ramp_len[f] = ramp_len[o];
    if (memcmp(before, ramp, sizeof ramp) != 0 || memcmp(before_len, ramp_len, sizeof ramp_len) != 0) tables_fresh = 0;
}

const uint8_t *reflect_pass_table(int level)
{
    if (level < 1) level = 1;
    if (level >= REFLECTOR_LEVELS) level = REFLECTOR_LEVELS - 1;
    if (!tables_fresh) {
        for (int l = 1; l < REFLECTOR_LEVELS; l++)
            for (int c = 0; c < 256; c++) {
                const ReflectorFamily f = reflector_family(made_palette + 3 * c);
                tables[l][c] = ramp_len[f] > 0 ? ramp[f][reflector_step(l, ramp_len[f])] : (uint8_t)c;
            }
        tables_fresh = 1;
    }
    return tables[level];
}

const uint8_t (*reflect_pass_rows(int level, int rows))[256]
{
    const uint8_t *t = reflect_pass_table(level);
    if (level < 1) level = 1;
    if (level >= REFLECTOR_LEVELS) level = REFLECTOR_LEVELS - 1;
    for (int r = 0; r < ROWS_MAX && r < (rows > 0 ? rows : 1); r++) memcpy(row_tables[level][r], t, 256);
    return row_tables[level];
}
