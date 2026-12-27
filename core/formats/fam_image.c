/* See fam_image.h. The median cut runs over a histogram of 64 x 64 x 64 cells (the 6-bit colours), so a split is a scan of a box of
 * cells, not a sort of the pixels. */
#include "formats/fam_image.h"

#include <stdlib.h>
#include <string.h>

enum { OPAQUE = 255 };
enum { CELL_LEVELS = 64, CELLS = CELL_LEVELS * CELL_LEVELS * CELL_LEVELS, CHANNELS = 3 };

typedef struct {
    int lo[CHANNELS], hi[CHANNELS];   /* a box of cells: lo inclusive, hi exclusive */
    uint64_t population;
} Box;

static size_t cell_of(uint8_t r, uint8_t g, uint8_t b)
{
    return ((size_t)(r >> 2) * CELL_LEVELS + (g >> 2)) * CELL_LEVELS + (b >> 2);
}

/* the histogram of the colours of `pics` (CELLS counts, calloc'd); NULL when memory runs out */
static uint32_t *histogram_of(const FamPicture *pics, size_t n)
{
    uint32_t *hist = calloc(CELLS, sizeof *hist);
    if (hist == NULL) return NULL;
    for (size_t p = 0; p < n; p++) {
        const size_t count = (size_t)pics[p].width * pics[p].height;
        for (size_t i = 0; i < count; i++) {
            const uint8_t *px = pics[p].rgba + i * 4;
            if (px[3] >= FAM_SEEN_ALPHA) hist[cell_of(px[0], px[1], px[2])]++;   /* a see-through pixel's colour is never shown */
        }
    }
    return hist;
}

/* the cell counts of a box along `axis`, slice by slice; `slices` gets the population of each */
static void slices_along(const uint32_t *hist, const Box *box, int axis, uint64_t slices[CELL_LEVELS])
{
    for (int s = box->lo[axis]; s < box->hi[axis]; s++) slices[s] = 0;
    for (int r = box->lo[0]; r < box->hi[0]; r++)
        for (int g = box->lo[1]; g < box->hi[1]; g++)
            for (int b = box->lo[2]; b < box->hi[2]; b++) {
                const int at[CHANNELS] = { r, g, b };
                slices[at[axis]] += hist[((size_t)r * CELL_LEVELS + g) * CELL_LEVELS + b];
            }
}

/* the axis to cut: the longest side with more than one cell; -1 when no side has one */
static int longest_axis(const Box *box)
{
    int best = -1, best_len = 1;
    for (int axis = 0; axis < CHANNELS; axis++)
        if (box->hi[axis] - box->lo[axis] > best_len) best_len = box->hi[axis] - box->lo[axis], best = axis;
    return best;
}

/* the cut of `box` along `axis` at its population median; the two halves are never empty */
static int median_cut(const uint32_t *hist, const Box *box, int axis, int *cut)
{
    uint64_t slices[CELL_LEVELS] = { 0 };
    slices_along(hist, box, axis, slices);
    uint64_t seen = 0;
    int k = box->lo[axis];
    for (; k < box->hi[axis]; k++) {
        seen += slices[k];
        if (seen * 2 >= box->population) break;
    }
    if (k <= box->lo[axis]) k = box->lo[axis] + 1;
    if (k >= box->hi[axis]) k = box->hi[axis] - 1;
    *cut = k;
    return k > box->lo[axis] && k < box->hi[axis];
}

static uint64_t population_of(const uint32_t *hist, const Box *box)
{
    uint64_t total = 0;
    for (int r = box->lo[0]; r < box->hi[0]; r++)
        for (int g = box->lo[1]; g < box->hi[1]; g++)
            for (int b = box->lo[2]; b < box->hi[2]; b++) total += hist[((size_t)r * CELL_LEVELS + g) * CELL_LEVELS + b];
    return total;
}

/* the box with the most pixels that has an axis to cut; -1 when none has */
static int busiest_splittable(const Box *boxes, int count)
{
    int best = -1;
    for (int i = 0; i < count; i++) {
        if (longest_axis(&boxes[i]) < 0 || boxes[i].population < 2) continue;
        if (best < 0 || boxes[i].population > boxes[best].population) best = i;
    }
    return best;
}

/* the box `boxes[i]` split in two, the second half appended at boxes[count]; 0 when it cannot be split */
static int split_box(const uint32_t *hist, Box *boxes, int i, int count)
{
    const int axis = longest_axis(&boxes[i]);
    int cut = 0;
    if (axis < 0 || !median_cut(hist, &boxes[i], axis, &cut)) return 0;
    Box upper = boxes[i];
    upper.lo[axis] = cut;
    boxes[i].hi[axis] = cut;
    boxes[i].population = population_of(hist, &boxes[i]);
    upper.population = population_of(hist, &upper);
    boxes[count] = upper;
    return 1;
}

/* the mean colour of the cells of a box, 6-bit */
static void box_mean(const uint32_t *hist, const Box *box, uint8_t out[CHANNELS])
{
    uint64_t sum[CHANNELS] = { 0, 0, 0 };
    for (int r = box->lo[0]; r < box->hi[0]; r++)
        for (int g = box->lo[1]; g < box->hi[1]; g++)
            for (int b = box->lo[2]; b < box->hi[2]; b++) {
                const uint64_t n = hist[((size_t)r * CELL_LEVELS + g) * CELL_LEVELS + b];
                sum[0] += n * (uint64_t)r, sum[1] += n * (uint64_t)g, sum[2] += n * (uint64_t)b;
            }
    for (int c = 0; c < CHANNELS; c++) out[c] = (uint8_t)((sum[c] + box->population / 2) / (box->population ? box->population : 1));
}

/* the entries kept back from the median cut for the shades of the colours that have none (reserve_shades) */
enum { SHADE_SLOTS = 8, MAX_BOXES = FAM_PIXEL_INDICES - SHADE_SLOTS };

/* the boxes of the median cut: returns how many there are, at most `most` (one per palette entry) */
static int median_cut_boxes(const uint32_t *hist, Box *boxes, int most)
{
    Box whole = { { 0, 0, 0 }, { CELL_LEVELS, CELL_LEVELS, CELL_LEVELS }, 0 };
    whole.population = population_of(hist, &whole);
    boxes[0] = whole;
    int count = 1;
    while (count < most) {
        const int i = busiest_splittable(boxes, count);
        if (i < 0 || !split_box(hist, boxes, i, count)) break;
        count++;
    }
    return count;
}

/* the shade of a 6-bit colour as the race makes it (game/sys/palette.c shade_channel, scale FAM_SHADE_SCALE): the colour the shadow quads and skid marks
 * remap it to is the palette's nearest to this one */
static void shade_of(const uint8_t c[CHANNELS], uint8_t out[CHANNELS])
{
    for (int i = 0; i < CHANNELS; i++) {
        const long product = (long)c[i] * FAM_SHADE_SCALE;
        const int v = (int)(product >> 16) + (int)((product >> 15) & 1);
        out[i] = (uint8_t)(v > 0x3F ? 0x3F : v);
    }
}

/* the squared distance of two 6-bit colours in 8-bit units */
static long distance_of(const uint8_t a[CHANNELS], const uint8_t b[CHANNELS])
{
    long d = 0;
    for (int i = 0; i < CHANNELS; i++) d += (long)((a[i] - b[i]) * 4) * ((a[i] - b[i]) * 4);
    return d;
}

/* The race loads only the first 0x60 colours of a stage's palette (0044c36c: game/viewer/drive_palette.c, TRACK_FIRST) as its own and maps every other
 * texture colour onto them; the entries after them are not in its palette at all. The shades below go in at FAM_SHADE_AT, inside those. */
enum { FAM_SHADE_AT = 0x58 };

/* The shadow of a car is the road's pixels each turned into the palette's nearest entry to the colour darkened by 0.6, and a palette cut for the pictures alone
 * has no dark yellow: a yellow line under a car went green. So the entries kept back take, one at a time, the shade of the entry whose own shade is
 * farthest from every entry, while it is farther than FAM_SHADE_BAR: the same hue, darker, exactly (a CD stage's palette has them). `count` entries are
 * in use; the shades are put in at FAM_SHADE_AT, the entries from there on moving up, and a texture that holds their colour (editor/art/road_rim.py) is what
 * keeps the race from taking them for the cars' paint. */
static void reserve_shades(uint8_t palette6[FAM_PALETTE_BYTES], int count)
{
    uint8_t picks[SHADE_SLOTS][CHANNELS];
    int picked = 0;
    for (int slot = 0; slot < SHADE_SLOTS && count + picked < FAM_PIXEL_INDICES; slot++) {
        long worst = FAM_SHADE_BAR;
        int pick = -1;
        uint8_t shade[CHANNELS], pick_shade[CHANNELS];
        for (int i = 0; i < count; i++) {
            shade_of(palette6 + 3 * i, shade);
            long nearest = -1;
            for (int j = 0; j < count; j++) {   /* the entries so far and the shades already picked */
                const long d = distance_of(shade, palette6 + 3 * j);
                if (nearest < 0 || d < nearest) nearest = d;
            }
            for (int j = 0; j < picked; j++) {
                const long d = distance_of(shade, picks[j]);
                if (nearest < 0 || d < nearest) nearest = d;
            }
            if (nearest > worst) worst = nearest, pick = i, memcpy(pick_shade, shade, sizeof pick_shade);
        }
        if (pick < 0) break;
        memcpy(picks[picked++], pick_shade, CHANNELS);
    }
    if (picked == 0) return;
    const int at = count < FAM_SHADE_AT ? count : FAM_SHADE_AT;
    memmove(palette6 + 3 * (at + picked), palette6 + 3 * at, (size_t)(count - at) * CHANNELS);
    for (int i = 0; i < picked; i++) memcpy(palette6 + 3 * (at + i), picks[i], CHANNELS);
}

/* the cut's entries from 0, at most `most`: how many it made, 0 when memory runs out */
/* the histogram of `pics` and, with them, of `seen` */
static uint32_t *histogram_of_both(const FamPicture *pics, size_t n, const FamPicture *seen, size_t seen_count)
{
    uint32_t *hist = histogram_of(pics, n);
    uint32_t *more = seen_count > 0 ? histogram_of(seen, seen_count) : NULL;
    if (hist == NULL || (seen_count > 0 && more == NULL)) { free(hist); free(more); return NULL; }
    for (size_t cell = 0; more != NULL && cell < CELLS; cell++) hist[cell] += more[cell];
    free(more);
    return hist;
}

static int cut_into(const uint32_t *hist, int most, uint8_t palette6[FAM_PALETTE_BYTES])
{
    memset(palette6, 0, FAM_PALETTE_BYTES);
    Box *boxes = malloc(sizeof *boxes * MAX_BOXES);
    if (boxes == NULL) return 0;
    const int count = median_cut_boxes(hist, boxes, most);
    for (int i = 0; i < count; i++) box_mean(hist, &boxes[i], palette6 + 3 * i);
    free(boxes);
    return count;
}

int fam_palette_cut(const FamPicture *pics, size_t n, int colours, uint8_t palette6[FAM_PALETTE_BYTES])
{
    uint32_t *hist = histogram_of(pics, n);
    const int count = hist != NULL ? cut_into(hist, colours < MAX_BOXES ? colours : MAX_BOXES, palette6) : 0;
    free(hist);
    return count != 0;
}

/* the entries a palette keeps back for its accents */
enum { ACCENT_SLOTS = 8 };

/* A median cut shares the entries out by area, and a sign or a flag covers too little of a stage to have one: its yellow came out tan and its red
 * orange. So the entries after the cut's take, one at a time, the saturated colour farthest from every entry, weighted by its pixels (ACCENT_WEIGHT
 * at most), while it is farther than ACCENT_BAR (squared, 8-bit). Returns the entries now in use. */
enum { ACCENT_CHROMA = 20, ACCENT_PIXELS = 8, ACCENT_WEIGHT = 256, ACCENT_BAR = 900, FILL_BAR = 192 };

/* the sky's fill colour (8-bit RGB) as an entry of its own when none is near: it covers the top of the screen, flat, where a grey in place of a dull mauve shows.
 * Returns the entries now in use. */
static int add_fill(const uint8_t *fill, uint8_t palette6[FAM_PALETTE_BYTES], int count)
{
    uint8_t c[CHANNELS];
    for (int i = 0; i < CHANNELS; i++) c[i] = (uint8_t)(fill[i] > 253 ? 63 : (fill[i] + 2) / 4);
    for (int j = 0; j < count; j++)
        if (distance_of(c, palette6 + 3 * j) <= FILL_BAR) return count;
    memcpy(palette6 + 3 * count, c, CHANNELS);
    return count + 1;
}

static int add_accents(const uint32_t *hist, uint8_t palette6[FAM_PALETTE_BYTES], int count, int slots)
{
    for (int slot = 0; slot < slots; slot++) {
        uint64_t best = 0;
        uint8_t pick[CHANNELS];
        for (size_t cell = 0; cell < CELLS; cell++) {
            if (hist[cell] < ACCENT_PIXELS) continue;
            const uint8_t c[CHANNELS] = { (uint8_t)(cell / (CELL_LEVELS * CELL_LEVELS)), (uint8_t)(cell / CELL_LEVELS % CELL_LEVELS), (uint8_t)(cell % CELL_LEVELS) };
            const int hi = c[0] > c[1] ? (c[0] > c[2] ? c[0] : c[2]) : (c[1] > c[2] ? c[1] : c[2]);
            const int lo = c[0] < c[1] ? (c[0] < c[2] ? c[0] : c[2]) : (c[1] < c[2] ? c[1] : c[2]);
            if (hi - lo < ACCENT_CHROMA) continue;
            long nearest = -1;
            for (int j = 0; j < count; j++) {
                const long d = distance_of(c, palette6 + 3 * j);
                if (nearest < 0 || d < nearest) nearest = d;
            }
            const uint64_t score = (uint64_t)nearest * (hist[cell] < ACCENT_WEIGHT ? hist[cell] : ACCENT_WEIGHT);
            if (nearest > ACCENT_BAR && score > best) best = score, memcpy(pick, c, sizeof pick);
        }
        if (best == 0) break;
        memcpy(palette6 + 3 * count++, pick, CHANNELS);
    }
    return count;
}

/* at most `entries` in use: the median cut's, the accents and the shades kept back, all of them from `pics` and `seen`; 0 when it cannot */
static int cut_with_accents(const FamPicture *pics, size_t n, const FamPicture *seen, size_t seen_count, int entries, const uint8_t *fill,
                            uint8_t palette6[FAM_PALETTE_BYTES])
{
    uint32_t *hist = histogram_of_both(pics, n, seen, seen_count);
    int count = hist != NULL ? cut_into(hist, entries - ACCENT_SLOTS - SHADE_SLOTS, palette6) : 0;
    const int ok = count != 0;
    if (ok) {
        const int filled = fill != NULL ? add_fill(fill, palette6, count) : count;   /* in one of the accents' places */
        count = add_accents(hist, palette6, filled, ACCENT_SLOTS - (filled - count));
        reserve_shades(palette6, count);
    }
    free(hist);
    return ok;
}

int fam_palette_make(const FamPicture *pics, size_t n, uint8_t palette6[FAM_PALETTE_BYTES])
{
    return cut_with_accents(pics, n, NULL, 0, FAM_PIXEL_INDICES, NULL, palette6);
}

int fam_palette_make_stage(const FamPicture *pics, size_t n, const FamPicture *seen, size_t seen_count, const uint8_t *fill, uint8_t palette6[FAM_PALETTE_BYTES])
{
    if (!cut_with_accents(pics, n, seen, seen_count, FAM_STAGE_COLOURS, fill, palette6)) return 0;
    /* the entries past the race's share repeat the first: the nearest entry of a colour is never one of them */
    for (int i = FAM_STAGE_COLOURS; i < FAM_PIXEL_INDICES; i++) memcpy(palette6 + 3 * i, palette6, CHANNELS);
    return 1;
}

uint8_t fam_palette_index(const uint8_t palette6[FAM_PALETTE_BYTES], uint8_t r, uint8_t g, uint8_t b)
{
    int best = 0;
    long best_d = -1;
    for (int i = 0; i < FAM_PIXEL_INDICES; i++) {
        const long dr = (long)(palette6[3 * i] << 2) - r, dg = (long)(palette6[3 * i + 1] << 2) - g, db = (long)(palette6[3 * i + 2] << 2) - b;
        const long d = dr * dr + dg * dg + db * db;
        if (best_d < 0 || d < best_d) best_d = d, best = i;
    }
    return (uint8_t)best;
}

uint8_t *fam_indices(const FamPicture *pic, const uint8_t palette6[FAM_PALETTE_BYTES])
{
    const size_t count = (size_t)pic->width * pic->height;
    uint8_t *out = malloc(count ? count : 1);
    if (out == NULL) return NULL;
    for (size_t i = 0; i < count; i++) {
        const uint8_t *px = pic->rgba + i * 4;
        out[i] = px[3] >= FAM_SEEN_ALPHA ? fam_palette_index(palette6, px[0], px[1], px[2]) : FAM_TRANSPARENT;
    }
    return out;
}

uint8_t *fam_resample(const FamPicture *src, uint32_t width, uint32_t height)
{
    uint8_t *out = malloc((size_t)width * height * 4);
    if (out == NULL) return NULL;
    for (uint32_t y = 0; y < height; y++) {
        uint32_t y0 = (uint32_t)((uint64_t)y * src->height / height), y1 = (uint32_t)((uint64_t)(y + 1) * src->height / height);
        if (y1 <= y0) y1 = y0 + 1;
        for (uint32_t x = 0; x < width; x++) {
            uint32_t x0 = (uint32_t)((uint64_t)x * src->width / width), x1 = (uint32_t)((uint64_t)(x + 1) * src->width / width);
            if (x1 <= x0) x1 = x0 + 1;
            uint64_t sum[4] = { 0, 0, 0, 0 }, weighted[3] = { 0, 0, 0 };
            for (uint32_t sy = y0; sy < y1; sy++)
                for (uint32_t sx = x0; sx < x1; sx++) {
                    const uint8_t *px = src->rgba + ((size_t)sy * src->width + sx) * 4;
                    for (int c = 0; c < 4; c++) sum[c] += px[c];
                    for (int c = 0; c < 3; c++) weighted[c] += (uint64_t)px[c] * px[3];
                }
            const uint64_t count = (uint64_t)(x1 - x0) * (y1 - y0);
            uint8_t *to = out + ((size_t)y * width + x) * 4;
            for (int c = 0; c < 4; c++) to[c] = (uint8_t)((sum[c] + count / 2) / count);
            if (sum[3] != OPAQUE * count && sum[3] != 0)   /* some see-through texels: the colour is the seen ones' (an opaque box keeps the plain mean) */
                for (int c = 0; c < 3; c++) to[c] = (uint8_t)((weighted[c] + sum[3] / 2) / sum[3]);
        }
    }
    return out;
}
