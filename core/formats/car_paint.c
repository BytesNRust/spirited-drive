#include "formats/car_paint.h"

#include <math.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>

enum { PALETTE_8BIT = 0x24, PALETTE_6BIT = 0x22 };

/* how much of the shading survives: an entry's lightness against the body's main tone, to this power */
static const float SHADE_POWER = 0.7f;
/* a body whose main tone is darker than this (near-black: a ratio to it blows small steps up) is mapped by rank over its ramp
 * to a gentle span of the paint's own tone, 1 at the middle */
static const float DARK_BODY = 56.0f;
static const float RANK_SPAN = 0.32f;   /* the gain is 1 at the main tone's rank and spans this much across the ramp */
/* a dark paint's highlights are lifted by up to this many levels at the shading's top, so black still shows its curves */
static const float DARK_LIFT = 24.0f;
static const float TONE_FLOOR = 0.8f;   /* a bright paint gives up at most this much of its main tone to leave the body's lighter tones room above it */
static const float GIVE_FROM = 190.0f, GIVE_FULL = 230.0f;   /* its brightest channel over which that comes in: none under, all over */

typedef struct {
    const char *name;
    int count;
    uint8_t own[3];
    CarPaint paints[CAR_PAINT_MAX];
} CarPaints;

/* by the race model (race_models.h's car_model_names): TSupra, LDiabl, P911, CZR1, F512TR, DVIPER, ANSX, MRX7; then the Warrior, which no catalogue
 * has: its row starts empty, for the colours we pick in Studio */
static const CarPaints TABLE[CAR_PAINT_ROWS] = {
    { "TSupra", 6, { 164, 24, 24 },
      { { "Super White", { 244, 244, 242 } }, { "Alpine Silver Metallic", { 169, 173, 178 } },
        { "Baltic Blue Metallic", { 60, 107, 142 } }, { "Black", { 20, 20, 20 } }, { "Deep Jewel Green", { 17, 56, 51 } },
        { "Royal Sapphire", { 42, 46, 129 } } } },
    { "LDiabl", 8, { 32, 32, 32 },
      { { "Rosso Diablo", { 138, 6, 0 } }, { "30th Anniversary Lavender", { 181, 126, 220 } },
        { "Giallo Orion", { 235, 166, 40 } }, { "Grigio Antares", { 73, 72, 68 } }, { "Blue Hera", { 9, 26, 48 } },
        { "Verde Hydra", { 8, 24, 21 } }, { "Celeste", { 72, 171, 180 } }, { "Bianco", { 225, 227, 219 } } } },
    { "P911", 8, { 16, 56, 72 },
      { { "Grand Prix White", { 241, 241, 238 } }, { "Black", { 14, 14, 16 } }, { "Guards Red", { 179, 18, 30 } },
        { "Speed Yellow", { 242, 197, 0 } }, { "Riviera Blue", { 45, 139, 197 } },
        { "Ocean Blue Metallic", { 31, 56, 90 } }, { "Polar Silver Metallic", { 179, 179, 179 } },
        { "Amaranth Violet", { 98, 46, 112 } } } },
    { "CZR1", 5, { 8, 32, 32 },
      { { "Arctic White", { 242, 242, 238 } }, { "Black", { 17, 17, 17 } }, { "Competition Yellow", { 242, 210, 27 } },
        { "Admiral Blue Metallic", { 31, 58, 110 } }, { "Torch Red", { 172, 8, 13 } } } },
    { "F512TR", 8, { 188, 8, 16 },
      { { "Nero", { 10, 10, 10 } }, { "Bianco", { 244, 244, 240 } }, { "Argento Metallizzato", { 185, 189, 194 } },
        { "Blu Sera Metallizzato", { 3, 32, 76 } }, { "Giallo", { 197, 172, 39 } },
        { "Oro Chiaro Metallizzato", { 208, 204, 154 } }, { "Verde Chiaro Metallizzat", { 117, 132, 110 } },
        { "Marrone Metallizzato", { 59, 47, 40 } } } },
    { "DVIPER", 4, { 16, 16, 72 },
      { { "Viper Black", { 12, 12, 12 } }, { "Stone White", { 241, 240, 234 } }, { "Dandelion Yellow", { 242, 194, 0 } },
        { "Emerald Green", { 31, 92, 74 } } } },
    { "ANSX", 4, { 196, 196, 196 },
      { { "Berlina Black", { 14, 14, 16 } }, { "Grand Prix White", { 241, 241, 238 } }, { "Formula Red", { 179, 18, 30 } },
        { "Citrous Yellow Metallic", { 230, 217, 74 } } } },
    { "MRX7", 6, { 190, 198, 24 },
      { { "Brilliant Black", { 17, 17, 17 } }, { "Crystal White", { 242, 242, 238 } },
        { "Silver Stone Metallic", { 169, 173, 178 } }, { "Blaze Red", { 200, 40, 30 } },
        { "Brave Blue Pearl", { 8, 10, 98 } }, { "Montego Blue Pearl", { 21, 38, 63 } } } },
    { "Traffc", 0, { 88, 28, 84 },
      { { 0 } } },
};

/* the name of each row's own colour (2026-12-09), in the table's order; kept apart so the Studio's table writer (car_table_rewrite.c) still reads the rows */
static const char *const OWN_NAMES[CAR_PAINT_ROWS] = { "Renaissance Red", "Nero / Deep Black", "Aventurine Green", "Polo Green", "Rosso Corsa", "Cobalt Electric", "Sebring Silver", "Competition Yellow", "Phantom Purple" };

/* the table's row of a race model, -1 for one without */
static int row_of(int model)
{
    return model >= 0 && model < CAR_PAINT_MODELS ? model : model == CAR_PAINT_WARRIOR ? CAR_PAINT_MODELS : -1;
}

int car_paint_count(int model)
{
    return row_of(model) >= 0 ? TABLE[row_of(model)].count : 0;
}

const CarPaint *car_paint(int model, int k)
{
    return k >= 0 && k < car_paint_count(model) ? &TABLE[row_of(model)].paints[k] : NULL;
}

static const int BLACK_MAX = 32;   /* a catalogue paint is a black when none of its channels passes this */

const CarPaint *car_paint_black_of(const char *stem)
{
    if (stem == NULL) return NULL;
    for (int model = 0; model < CAR_PAINT_ROWS; model++) {
        if (strcasecmp(TABLE[model].name, stem) != 0) continue;
        const CarPaint *best = NULL;
        int best_top = BLACK_MAX + 1;
        for (int k = 0; k < TABLE[model].count; k++) {
            const uint8_t *c = TABLE[model].paints[k].rgb;
            const int top = c[0] > c[1] ? (c[0] > c[2] ? c[0] : c[2]) : (c[1] > c[2] ? c[1] : c[2]);
            if (top < best_top) best = &TABLE[model].paints[k], best_top = top;
        }
        return best;
    }
    return NULL;
}

const uint8_t *car_paint_default(int model)
{
    return row_of(model) >= 0 ? TABLE[row_of(model)].own : NULL;
}

const char *car_paint_default_name(int model)
{
    return row_of(model) >= 0 ? OWN_NAMES[row_of(model)] : NULL;
}

const char *car_paint_rgb_word(const uint8_t rgb[3])
{
    const int hi = rgb[0] > rgb[1] ? (rgb[0] > rgb[2] ? rgb[0] : rgb[2]) : (rgb[1] > rgb[2] ? rgb[1] : rgb[2]);
    const int lo = rgb[0] < rgb[1] ? (rgb[0] < rgb[2] ? rgb[0] : rgb[2]) : (rgb[1] < rgb[2] ? rgb[1] : rgb[2]);
    const int dark = hi < 140;   /* a hue this dim is "Dark" */
    if (hi < 40) return "Black";
    if (hi - lo < hi * 15 / 100) return hi > 225 ? "White" : hi > 165 ? "Silver" : hi > 100 ? "Grey" : "Dark Grey";
    float h;
    const float d = (float)(hi - lo);
    if (hi == rgb[0]) h = (float)(rgb[1] - rgb[2]) / d + (rgb[1] < rgb[2] ? 6.0f : 0.0f);
    else if (hi == rgb[1]) h = (float)(rgb[2] - rgb[0]) / d + 2.0f;
    else h = (float)(rgb[0] - rgb[1]) / d + 4.0f;
    h *= 60.0f;
    if (h < 15.0f || h >= 345.0f) return dark ? "Dark Red" : "Red";
    if (h < 45.0f) return "Orange";
    if (h < 70.0f) return "Yellow";
    if (h < 165.0f) return dark ? "Dark Green" : "Green";
    if (h < 200.0f) return "Teal";
    if (h < 260.0f) return dark ? "Dark Blue" : "Blue";
    if (h < 300.0f) return "Purple";
    return "Pink";
}

static float lightness(const float c[3]) { return 0.30f * c[0] + 0.59f * c[1] + 0.11f * c[2]; }

static float luma_of(const uint8_t rgb[3])
{
    const float c[3] = { (float)rgb[0], (float)rgb[1], (float)rgb[2] };
    const float y = lightness(c);
    return y < 1.0f ? 1.0f : y;
}

/* the lightness the heaviest half of the pixels ends on, counted from the darkest entry */
static float main_tone(const float *y, const uint32_t *weight, int n)
{
    int order[CAR_PAINT_ENTRIES];
    uint64_t total = 0;
    for (int i = 0; i < n; i++) {
        int k = i;
        while (k > 0 && y[order[k - 1]] > y[i]) order[k] = order[k - 1], k--;
        order[k] = i;
        total += weight[i];
    }
    if (total == 0) return (y[order[0]] + y[order[n - 1]]) / 2;   /* no pixels counted: the middle of the range */
    uint64_t before = 0;
    for (int k = 0; k < n; k++) {
        before += weight[order[k]];
        if (before * 2 >= total) return y[order[k]];
    }
    return y[order[n - 1]];
}

/* the rank (0..1) of lightness `y` over the ramp, interpolated between its entries */
static float rank_of(const CarPaintPlan *plan, float y)
{
    if (plan->ramp == 0) return 0.5f;
    if (y <= plan->ramp_y[0]) return plan->ramp_t[0];
    for (int i = 1; i < plan->ramp; i++)
        if (y <= plan->ramp_y[i]) {
            const float dy = plan->ramp_y[i] - plan->ramp_y[i - 1];
            return dy > 0 ? plan->ramp_t[i - 1] + (plan->ramp_t[i] - plan->ramp_t[i - 1]) * (y - plan->ramp_y[i - 1]) / dy : plan->ramp_t[i];
        }
    return plan->ramp_t[plan->ramp - 1];
}

static float shade_of(const CarPaintPlan *plan, float y)
{
    if (plan->ranked) {
        const float g = 1.0f + RANK_SPAN * (rank_of(plan, y) - plan->ramp_main);
        return g > 1.0f ? 1.0f + (g - 1.0f) * (plan->room < 1.0f ? plan->room : 1.0f) : g;
    }
    float f = powf(y / plan->main, SHADE_POWER);
    f = f < 0.1f ? 0.1f : f > 4.0f ? 4.0f : f;
    return f > 1.0f ? 1.0f + (f - 1.0f) * (plan->room < 1.0f ? plan->room : 1.0f) : f;
}

void car_paint_plan(CarPaintPlan *plan, const uint8_t (*rgb)[3], const uint32_t *weight, int n, const uint8_t target[3])
{
    float y[CAR_PAINT_ENTRIES];
    if (n > CAR_PAINT_ENTRIES) n = CAR_PAINT_ENTRIES;
    for (int i = 0; i < n; i++) y[i] = luma_of(rgb[i]);
    plan->main = n > 0 ? main_tone(y, weight, n) : 1.0f;
    plan->ranked = plan->main < DARK_BODY;
    plan->ramp = 0;
    if (plan->ranked) {
        int order[CAR_PAINT_ENTRIES];
        uint64_t total = 0;
        for (int i = 0; i < n; i++) {
            int k = i;
            while (k > 0 && y[order[k - 1]] > y[i]) order[k] = order[k - 1], k--;
            order[k] = i;
            total += weight[i];
        }
        uint64_t before = 0;
        for (int k = 0; k < n; k++) {
            const uint32_t w = weight[order[k]];
            plan->ramp_y[k] = y[order[k]];
            plan->ramp_t[k] = total > 0 ? ((float)before + (float)w / 2.0f) / (float)total : (float)(2 * k + 1) / (float)(2 * n);
            before += w;
        }
        plan->ramp = n;
        plan->ramp_main = rank_of(plan, plan->main);
    }
    float fmax = 1.0f;
    for (int i = 0; i < n; i++) {
        float f = plan->ranked ? 1.0f + RANK_SPAN * (rank_of(plan, y[i]) - plan->ramp_main) : powf(y[i] / plan->main, SHADE_POWER);
        f = f < 0.1f ? 0.1f : f > 4.0f ? 4.0f : f;
        fmax = f > fmax ? f : fmax;
    }
    const float peak = (float)(target[0] > target[1] ? (target[0] > target[2] ? target[0] : target[2])
                                                       : (target[1] > target[2] ? target[1] : target[2]));
    /* a paint already near the top of a channel has no room for the tones above the main one: they would all clip to the same colour (a yellow
     * 242, 197, 0 gave the body's nine lighter tones six levels between them). The main tone gives up some of its brightness, the paint's hue kept,
     * so the lightest tone just reaches the channel's top, but not past TONE_FLOOR of the paint */
    float give = fmax > 1.0f && peak * fmax > 255.0f ? 255.0f / (peak * fmax) : 1.0f;
    give = give < TONE_FLOOR ? TONE_FLOOR : give;
    const float onset = peak <= GIVE_FROM ? 0.0f : peak >= GIVE_FULL ? 1.0f : (peak - GIVE_FROM) / (GIVE_FULL - GIVE_FROM);
    give = 1.0f - (1.0f - give) * onset;
    const float brightest = peak * give;
    const float headroom = brightest > 0 ? 255.0f / brightest : 1.0f;
    plan->room = headroom > 1.0f ? (headroom - 1.0f) / (fmax - 1.0f > 0 ? fmax - 1.0f : 1.0f) : 0.0f;
    plan->lift = brightest < 64.0f ? DARK_LIFT * (64.0f - brightest) / 64.0f : 0.0f;
    for (int c = 0; c < 3; c++) plan->rgb[c] = (uint8_t)((float)target[c] * give + 0.5f);
}

void car_paint_shade(const CarPaintPlan *plan, const uint8_t in[3], uint8_t out[3])
{
    const float y = luma_of(in);
    const float g = shade_of(plan, y);
    const float t = plan->ranked ? rank_of(plan, y) : 0.0f;
    const float up = plan->ranked ? (t > 0.5f ? (2.0f * t - 1.0f) * 1.2f * plan->lift : 0.0f)
                                  : y > plan->main ? (powf(y / plan->main, SHADE_POWER) - 1.0f) * plan->lift : 0.0f;
    for (int c = 0; c < 3; c++) {
        float v = (float)plan->rgb[c] * g + up;
        v = v < 0 ? 0 : v > 255 ? 255 : v;
        out[c] = (uint8_t)(int)(v + 0.5f);
    }
}

void car_paint_recolour(uint8_t *palette, int type, const uint8_t *entries, int n, const uint32_t weight[256],
                        const uint8_t rgb[3])
{
    if (palette == NULL || entries == NULL || n <= 0 || n > CAR_PAINT_ENTRIES || (type != PALETTE_8BIT && type != PALETTE_6BIT)) return;
    const int shift = type == PALETTE_6BIT ? 2 : 0;
    uint8_t colour[CAR_PAINT_ENTRIES][3];
    uint32_t w[CAR_PAINT_ENTRIES];
    for (int i = 0; i < n; i++) {
        const uint8_t *e = palette + 3 * entries[i];
        for (int c = 0; c < 3; c++) colour[i][c] = (uint8_t)(e[c] << shift);
        w[i] = weight[entries[i]];
    }
    CarPaintPlan plan;
    car_paint_plan(&plan, (const uint8_t (*)[3])colour, w, n, rgb);
    for (int i = 0; i < n; i++) {
        uint8_t out[3];
        car_paint_shade(&plan, colour[i], out);
        for (int c = 0; c < 3; c++) palette[3 * entries[i] + c] = (uint8_t)(out[c] >> shift);
    }
}

/* a small integer hash (xorshift and multiply) of the seed and the slot; the high bits are used, the low ones of a multiply only
 * depend on the low bits of its input */
static uint32_t mix(uint32_t seed, int slot)
{
    uint32_t h = seed * 0x9e3779b1u ^ (uint32_t)(slot + 1) * 0x85ebca6bu;
    h ^= h >> 15;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;
    return h;
}

int car_paint_race_car(int32_t race_model)
{
    return race_model >= 200 && race_model < 400 ? race_model - 200 : race_model >= 100 && race_model < 200 ? race_model - 100 : -1;
}

int car_paint_is_traffic(int32_t race_model)
{
    return race_model >= 0 && race_model < 12;
}

/* common colours of a mid-1990s road (estimates from the names, not EA data) */
static const CarPaint TRAFFIC_PAINTS[] = {
    { "White", { 224, 224, 220 } }, { "Silver", { 166, 170, 176 } }, { "Charcoal", { 70, 72, 76 } }, { "Black", { 20, 20, 22 } },
    { "Red", { 168, 24, 28 } }, { "Maroon", { 100, 24, 40 } }, { "Dark Blue", { 28, 44, 100 } }, { "Light Blue", { 96, 140, 184 } },
    { "Dark Green", { 24, 76, 52 } }, { "Beige", { 184, 166, 132 } }, { "Yellow", { 208, 168, 32 } },
};

const CarPaint *car_paint_traffic(uint32_t seed, int slot, int comeback)
{
    enum { N = (int)(sizeof TRAFFIC_PAINTS / sizeof *TRAFFIC_PAINTS) + 1 };   /* + the car's own colour. 12: coprime with the slot step 5 and the comeback step 7, so no two slots of a race meet */
    uint32_t h = seed * 2654435761u;
    h ^= h >> 16;
    const uint32_t k = (h + (uint32_t)slot * 5u + (uint32_t)comeback * 7u) % (uint32_t)N;
    return k == 0 ? NULL : &TRAFFIC_PAINTS[k - 1];
}

int car_paint_replayed(int saved, int car, int second)
{
    if (saved < 0 || saved == 0xff) return -1;
    if (saved == 1) return second ? 1 : 0;
    if (saved >= 2) return saved - 2 < car_paint_count(car) ? saved : 0;
    return 0;
}

int car_paint_pick(uint32_t seed, int slot, int car, int player_car, int player_paint, int catalogue, int second)
{
    int ids[2 + CAR_PAINT_MAX], n = 0;
    ids[n++] = 0;
    if (second) ids[n++] = 1;
    for (int k = 0; k < catalogue && k < CAR_PAINT_MAX; k++) ids[n++] = 2 + k;
    int count = 0, allowed[2 + CAR_PAINT_MAX];
    for (int i = 0; i < n; i++)
        if (!(car == player_car && ids[i] == player_paint)) allowed[count++] = ids[i];
    if (count == 0) return 0;
    return allowed[(mix(seed, slot) >> 8) % (uint32_t)count];
}

/* a stage set's segment: "AL2", "CL1", "CY3" */
static int stage_segment(const char *track)
{
    if (track == NULL || strlen(track) != 3) return 0;
    const char a = (char)(track[0] & ~0x20), b = (char)(track[1] & ~0x20);   /* either case */
    const int set = (a == 'A' && b == 'L') || (a == 'C' && (b == 'L' || b == 'Y'));
    return set && track[2] >= '1' && track[2] <= '3' ? track[2] - '0' : 0;
}

uint32_t car_paint_seed(CarPaintSeedKeep *keep, const char *track, uint32_t race_seed)
{
    if (keep == NULL) return race_seed;
    const int segment = stage_segment(track);
    if (segment > 1 && keep->have && keep->family[0] == (char)(track[0] & ~0x20) && keep->family[1] == (char)(track[1] & ~0x20)) return keep->seed;
    keep->have = segment != 0;
    if (segment != 0) keep->family[0] = (char)(track[0] & ~0x20), keep->family[1] = (char)(track[1] & ~0x20), keep->family[2] = '\0', keep->seed = race_seed;
    return race_seed;
}
