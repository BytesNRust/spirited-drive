#include "game/viewer/shade_shown.h"

#include "game/race/hud_colours.h"
#include "game/sys/palette.h"
#include "viewer/modern_road.h"

#include <stddef.h>
#include <string.h>

/* a table and all it was made from */
typedef struct {
    uint8_t table[256], full[256], palette[768], usable[256];
    float shown[3];
    int made;
} Kept;

static int stands(const Kept *k, const uint8_t palette[768], const uint8_t full[256], const float shown[3])
{
    return k->made && memcmp(k->palette, palette, sizeof k->palette) == 0 && memcmp(k->shown, shown, sizeof k->shown) == 0 && memcmp(k->usable, palette_world_usable(), sizeof k->usable) == 0
        && (full == NULL || memcmp(k->full, full, sizeof k->full) == 0);
}

static const uint8_t *make(Kept *k, const uint8_t palette[768], const uint8_t full[256], const float shown[3], const float want[256][3])
{
    modern_match_shown(palette, want, shown, k->table);
    memcpy(k->palette, palette, sizeof k->palette), memcpy(k->shown, shown, sizeof k->shown), memcpy(k->usable, palette_world_usable(), sizeof k->usable);
    if (full != NULL) memcpy(k->full, full, sizeof k->full);
    k->made = 1;
    return k->table;
}

const uint8_t *shade_shown(const uint8_t palette[768])
{
    static Kept kept;
    const float *const shown = modern_tables_shown();
    if (shown == NULL) return NULL;
    if (stands(&kept, palette, NULL, shown)) return kept.table;
    float want[256][3];
    for (int i = 0; i < 256; i++)
        for (int c = 0; c < 3; c++) want[i][c] = (float)palette[3 * i + c] * (float)HUD_SHADE_SCALE / 65536.0f;
    return make(&kept, palette, NULL, shown, (const float (*)[3])want);
}

const uint8_t *shade_shown_half(const uint8_t palette[768], const uint8_t full[256], int seen)
{
    static Kept kept[2];
    static const float as_is[3] = { 1, 1, 1 };
    const float *const tint = modern_tables_shown(), *const shown = seen ? as_is : tint;
    if (tint == NULL) return NULL;
    Kept *const k = &kept[seen != 0];
    if (stands(k, palette, full, shown)) return k->table;
    float want[256][3];
    for (int i = 0; i < 256; i++)
        for (int c = 0; c < 3; c++) want[i][c] = (float)(palette[3 * i + c] + palette[3 * full[i] + c]) / 2.0f;
    return make(k, palette, full, shown, (const float (*)[3])want);
}
