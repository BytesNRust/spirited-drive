/* port: the light and fog tables' search for the nearest usable colour is a plain search of every one of them (what the tables were made with before it left a colour as soon as its
 * distance so far reached the best): the tables are the same, for random palettes, usable sets, tints, lamp colours, hue and the tint they are shown through. */
#include "tests/test.h"

#include "game/sys/palette.h"
#include "viewer/modern_road.h"

#include <math.h>
#include <string.h>

typedef uint8_t Table[MODERN_FOG_LEVELS][256];

static uint32_t seed = 12345;
static uint32_t rnd(void) { return seed = seed * 1664525u + 1013904223u; }

static float shown[3] = { 1, 1, 1 };   /* the tint the colours are compared through (modern_tunnel_tables_hue only) */
static float greener = 0;   /* the further cost of a turn to green (the same ones only) */

static int plain_nearest(const uint8_t palette[768], const uint8_t *usable, const float want[3], int weight)
{
    int best = 0;
    float best_d = 1e30f;
    for (int i = 0; i < 0xfe; i++) {
        if (!usable[i]) continue;
        const float r = palette[3 * i] * shown[0], g = palette[3 * i + 1] * shown[1], b = palette[3 * i + 2] * shown[2];
        const float dr = r - want[0], dg = g - want[1], db = b - want[2];
        float d = dr * dr + dg * dg + db * db;
        if (weight) {
            const float rg = (r - g) - (want[0] - want[1]), gb = (g - b) - (want[1] - want[2]);
            d += (float)weight * (rg * rg + gb * gb);
            if (rg < 0) d += greener * rg * rg;
        }
        if (d < best_d) best = i, best_d = d;
    }
    return best;
}

static void plain_light(const uint8_t palette[768], const float tint[3], const float cast[3], int cast_full, const float *add, int weight, Table out)
{
    const uint8_t *const usable = palette_world_usable(), *const emissive = palette_emissive();
    for (int l = 0; l < MODERN_FOG_LEVELS; l++) {
        const float f = 1.0f - (float)l / (MODERN_FOG_LEVELS - 1);
        for (int c = 0; c < 256; c++) {
            if (c >= 0xfe || emissive[c] || (l == 0 && add == NULL && tint[0] == 1.0f && tint[1] == 1.0f && tint[2] == 1.0f)) {
                out[l][c] = (uint8_t)c;
                continue;
            }
            float want[3];
            for (int k = 0; k < 3; k++) {
                float v = palette[3 * c + k] * tint[k] * f * (l > 0 || cast_full ? cast[k] : 1.0f);
                if (add != NULL) v += add[k];
                want[k] = fminf(v, 255.0f) * shown[k];
            }
            out[l][c] = (uint8_t)plain_nearest(palette, usable, want, weight);
        }
    }
}

static void plain_fog(const uint8_t palette[768], const uint8_t rgb[3], Table out)
{
    const uint8_t *const usable = palette_world_usable(), *const emissive = palette_emissive();
    for (int c = 0; c < 256; c++) out[0][c] = (uint8_t)c;
    for (int l = 1; l < MODERN_FOG_LEVELS; l++) {
        const float t = (float)l / (MODERN_FOG_LEVELS - 1);
        for (int c = 0; c < 256; c++) {
            if (emissive[c]) {
                out[l][c] = (uint8_t)c;
                continue;
            }
            float want[3];
            for (int k = 0; k < 3; k++) want[k] = palette[3 * c + k] + (rgb[k] - palette[3 * c + k]) * t;
            out[l][c] = (uint8_t)plain_nearest(palette, usable, want, 0);
        }
    }
}

static void one_round(int kind)
{
    static Table got, want;
    uint8_t palette[768], usable[256], emissive[256], fogc[3];
    for (int i = 0; i < 768; i++) palette[i] = (uint8_t)(rnd() >> 24);
    if (kind == 1)   /* few distinct colours: many ties */
        for (int i = 0; i < 768; i++) palette[i] = (uint8_t)((palette[i] >> 6) * 60);
    for (int i = 0; i < 256; i++) usable[i] = (rnd() >> 24) % 10 < 7, emissive[i] = (rnd() >> 24) % 20 == 0;
    palette_usable_set(usable), palette_emissive_set(emissive);
    float tint[3], cast[3], add[3];
    for (int k = 0; k < 3; k++) tint[k] = 0.3f + (rnd() >> 24) / 300.0f, cast[k] = 0.5f + (rnd() >> 24) / 600.0f, add[k] = (float)((rnd() >> 24) % 60), fogc[k] = (uint8_t)(rnd() >> 24);
    const float neutral[3] = { 1, 1, 1 }, mean = (tint[0] + tint[1] + tint[2]) / 3.0f, grey[3] = { mean, mean, mean };

    modern_light_tables_cast(palette, tint, cast, got), plain_light(palette, tint, cast, 0, NULL, 0, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
    modern_light_tables_add(palette, tint, add, got), plain_light(palette, tint, neutral, 0, add, 0, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
    modern_light_tables_add_hue(palette, tint, add, got), plain_light(palette, tint, neutral, 0, add, 4, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
    modern_tunnel_tables(palette, tint, cast, 0.0f, got), plain_light(palette, grey, cast, 1, NULL, 0, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
    modern_tunnel_tables_add(palette, tint, cast, 0.0f, add, got), plain_light(palette, grey, cast, 1, add, 0, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
    modern_tunnel_tables_add_hue(palette, tint, cast, 0.0f, add, got), plain_light(palette, grey, cast, 1, add, 4, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
    for (int k = 0; k < 3; k++) shown[k] = (rnd() >> 24) / 200.0f;   /* as the picture is shown, a channel all but out among them */
    greener = 6;
    modern_tunnel_tables_hue(palette, tint, cast, shown, got), plain_light(palette, tint, cast, 1, NULL, 2, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
    modern_tables_as_shown(shown);   /* the plain ones the same way */
    modern_light_tables_cast(palette, tint, cast, got), plain_light(palette, tint, cast, 0, NULL, 10, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
    modern_tunnel_tables_add(palette, tint, cast, 0.0f, add, got), plain_light(palette, grey, cast, 1, add, 10, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
    modern_tables_as_shown(NULL);
    for (int k = 0; k < 3; k++) shown[k] = 1.0f;
    greener = 0;
    modern_fog_tables(palette, fogc, got), plain_fog(palette, fogc, want);
    CHECK(memcmp(got, want, sizeof got) == 0);
}

int main(void)
{
    for (int round = 0; round < 12; round++) one_round(round % 2);
    return TEST_REPORT();
}
