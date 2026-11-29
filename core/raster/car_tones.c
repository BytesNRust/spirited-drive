/* port: see car_tones.h. */
#include "raster/car_tones.h"
#include "raster/car_shine.h"

#include <string.h>

enum {
    FIRST_KEPT = 0xfa,      /* the police lights, the brake lamp and the transparent entry */
    PAINT_SPREAD = 40,      /* a colour (8 bits) is a paint's when its channels spread this far ... */
    DARK_SPREAD = 24,       /* ... or, darker, this far and at least half of its brightest channel: a grey with a faint tint is not */
    SERVED = 324,           /* a wanted tone is there already when a colour of the family is within this weighted distance (six levels a channel) */
    MAX_WANTS = 1024
};

/* the envmap's lifts (car_shine.h) the lower to upper levels of a panel's reflection ask for */
static const float LIFTS[] = { 0.18f, 0.36f, 0.50f, 0.64f };

typedef struct {
    uint8_t of[3], rgb[3];   /* the paint's colour and the lift of it wanted, 8 bits */
    uint64_t weight;
    uint32_t error;          /* the weighted distance to the nearest colour of the family, 0 when served */
} Want;

typedef struct {
    Want want[MAX_WANTS];
    int count;
} Wants;

static uint32_t distance(const uint8_t a[3], const uint8_t b[3])
{
    const int r = a[0] - b[0], g = a[1] - b[1], bl = a[2] - b[2];
    return (uint32_t)(2 * r * r + 4 * g * g + 3 * bl * bl);
}

static int is_paint(const uint8_t *c)
{
    const int hi = c[0] > c[1] ? (c[0] > c[2] ? c[0] : c[2]) : (c[1] > c[2] ? c[1] : c[2]);
    const int lo = c[0] < c[1] ? (c[0] < c[2] ? c[0] : c[2]) : (c[1] < c[2] ? c[1] : c[2]);
    return hi - lo >= PAINT_SPREAD || (hi - lo >= DARK_SPREAD && 2 * (hi - lo) >= hi);
}

/* the colour as the race shows it: 6 bits a channel */
static void screen_tone(const float want[3], uint8_t out[3])
{
    for (int k = 0; k < 3; k++) {
        int six = (int)(want[k] / 4.0f + 0.5f);
        if (six > 63) six = 63;
        if (six < 0) six = 0;
        out[k] = (uint8_t)(six << 2 | six >> 4);
    }
}

static void add_want(Wants *w, const uint8_t of[3], const uint8_t rgb[3], uint32_t weight)
{
    for (int i = 0; i < w->count; i++)
        if (memcmp(w->want[i].rgb, rgb, 3) == 0) {
            w->want[i].weight += weight;
            return;
        }
    if (w->count >= MAX_WANTS) return;
    Want *n = &w->want[w->count++];
    memcpy(n->of, of, 3), memcpy(n->rgb, rgb, 3);
    n->weight = weight;
    n->error = 0;
}

static uint32_t nearest_of_family(const uint8_t palette[768], const uint8_t there[256], const Want *w)
{
    uint32_t best = UINT32_MAX;
    for (int e = 0; e < FIRST_KEPT; e++) {
        if (!there[e] || !car_shine_same_family(w->of, palette + 3 * e)) continue;
        const uint32_t d = distance(w->rgb, palette + 3 * e);
        if (d < best) best = d;
    }
    return best;
}

static void collect_wants(const uint8_t palette[768], const uint32_t paint[256], const uint8_t there[256], Wants *w)
{
    w->count = 0;
    for (int e = 0; e < FIRST_KEPT; e++) {
        const uint8_t *c = palette + 3 * e;
        if (paint[e] == 0 || !is_paint(c)) continue;
        for (size_t s = 0; s < sizeof LIFTS / sizeof *LIFTS; s++) {
            float lifted[3];
            uint8_t rgb[3];
            car_envmap_want(c, LIFTS[s], lifted);
            screen_tone(lifted, rgb);
            add_want(w, c, rgb, paint[e]);
        }
    }
    for (int i = 0; i < w->count; i++) {
        const uint32_t d = nearest_of_family(palette, there, &w->want[i]);
        w->want[i].error = d <= SERVED ? 0 : d;
    }
}

/* The entries that stay and count as colours of the picture: the used ones, the kept ones and those the shine already takes, at any level, for a
 * used one (a highlight, a shade, a glass colour). The rest hold nothing anybody sees and take the tones. */
static void entries_there(const uint8_t palette[768], const uint32_t uses[256], const uint8_t keep[256], uint8_t there[256])
{
    uint8_t usable[256], emissive[256] = { 0 }, paint[CAR_SHINE_LEVELS][256], glass[CAR_SHINE_LEVELS][256];
    memset(usable, 1, sizeof usable);
    usable[0xff] = 0;
    for (int e = FIRST_KEPT; e < 0xfe; e++) emissive[e] = 1;   /* the police lights flash, they do not shine */
    car_shine_tables(palette, usable, emissive, paint, glass);
    for (int e = 0; e < 256; e++) there[e] = uses[e] != 0 || keep[e];
    for (int l = 0; l < CAR_SHINE_LEVELS; l++)
        for (int e = 0; e < FIRST_KEPT; e++)
            if (uses[e] != 0) there[paint[l][e]] = there[glass[l][e]] = 1;
}

/* how much of the wants' distance the colour `rgb` would take off; `apply` takes it off */
static uint64_t gain_of(Wants *w, const uint8_t rgb[3], int apply)
{
    uint64_t gain = 0;
    for (int i = 0; i < w->count; i++) {
        Want *n = &w->want[i];
        if (n->error == 0 || !car_shine_same_family(n->of, rgb)) continue;
        const uint32_t d = distance(n->rgb, rgb), left = d <= SERVED ? 0 : d;
        if (left >= n->error) continue;
        gain += (uint64_t)(n->error - left) * n->weight;
        if (apply) n->error = left;
    }
    return gain;
}

/* the tones worth having, the most useful first */
static int pick_tones(Wants *w, uint8_t tone[CAR_TONES_ENTRIES][3])
{
    int n = 0;
    while (n < CAR_TONES_ENTRIES) {
        int best = -1;
        uint64_t best_gain = 0;
        for (int i = 0; i < w->count; i++) {
            const uint64_t g = gain_of(w, w->want[i].rgb, 0);
            if (g > best_gain) best_gain = g, best = i;
        }
        if (best < 0) break;
        memcpy(tone[n], w->want[best].rgb, 3);
        gain_of(w, tone[n++], 1);
    }
    return n;
}

static int channel_gap(const uint8_t a[3], const uint8_t b[3])
{
    int most = 0;
    for (int k = 0; k < 3; k++) {
        const int d = a[k] > b[k] ? a[k] - b[k] : b[k] - a[k];
        if (d > most) most = d;
    }
    return most;
}

/* Merges the pair of used colours that changes the picture least (the texels moved times their distance); the merged entry, or -1 when no two are
 * near enough. An entry that took another's texels stays where it is, so no texel moves twice. */
static int merge_one(const uint8_t palette[768], const uint32_t uses[256], const uint8_t keep[256], uint8_t remap[256], uint8_t took[256])
{
    int from = -1, into = -1;
    uint64_t best = UINT64_MAX;
    for (int a = 0; a < FIRST_KEPT; a++) {
        if (uses[a] == 0 || keep[a] || took[a] || remap[a] != a) continue;
        for (int b = 0; b < FIRST_KEPT; b++) {
            if (b == a || uses[b] == 0 || remap[b] != b || channel_gap(palette + 3 * a, palette + 3 * b) > CAR_TONES_MERGE_GAP) continue;
            const uint64_t cost = (uint64_t)uses[a] * distance(palette + 3 * a, palette + 3 * b);
            if (cost < best) best = cost, from = a, into = b;
        }
    }
    if (from >= 0) remap[from] = (uint8_t)into, took[into] = 1;
    return from;
}

void car_tones_make(const uint8_t palette[768], const uint32_t uses[256], const uint32_t paint[256], const uint8_t keep[256], CarTones *out)
{
    memcpy(out->palette, palette, sizeof out->palette);
    for (int e = 0; e < 256; e++) out->remap[e] = (uint8_t)e;
    out->tones = out->merged = 0;
    uint8_t there[256];
    entries_there(palette, uses, keep, there);
    Wants wants;
    collect_wants(palette, paint, there, &wants);
    uint8_t tone[CAR_TONES_ENTRIES][3];
    const int wanted = pick_tones(&wants, tone);
    int place[CAR_TONES_ENTRIES], places = 0;
    for (int e = 0; e < FIRST_KEPT && places < wanted; e++)
        if (!there[e]) place[places++] = e;
    uint8_t took[256] = { 0 };
    while (places < wanted) {
        const int freed = merge_one(palette, uses, keep, out->remap, took);
        if (freed < 0) break;
        place[places++] = freed;
        out->merged++;
    }
    for (int i = 0; i < places; i++) memcpy(out->palette + 3 * place[i], tone[i], 3);
    out->tones = places;
}
