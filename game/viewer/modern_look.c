/* port: EXTRAS' Texture Filter and Fog for a track (modern_look.h). */
#include "viewer/modern_look.h"

#include "game/sys/palette.h"

#include <string.h>

/* the farthest road is about 857 deep a segment drawn (24000 at 0x1c, 43000 at ultra's): the fog whole a little
 * before it, so the last strip melts into the horizon instead of ending; from a tenth of the way, a haze over the middle distance */
static const float FOG_END_PER_SEGMENT = 780.0f, FOG_START_SHARE = 0.1f;

/* a colour's grey (Rec. 601 luma) */
static int grey_of(const int c[3])
{
    return (299 * c[0] + 587 * c[1] + 114 * c[2] + 500) / 1000;
}

/* the fog's colour from the horizon art's rows [from, to): their average (the see-through 0xff left out) lifted
 * `lift` percent of the way to white and then to its grey; a night average as it is; the no-horizon grey with none */
static void fog_from_rows(const TrackArt *art, int from, int to, int lift, uint8_t rgb[3])
{
    const FshEntry *h = &art->horizon;
    uint32_t sum[3] = { 0 }, count = 0;
    if (art->has_horizon && h->payload != NULL) {
        if (from < 0) from = 0;
        if (to > h->height) to = h->height;
        for (int y = from; y < to; y++)
            for (int x = 0; x < h->width; x++) {
                const size_t at = (size_t)y * h->width + x;
                if (at >= h->payload_size || h->payload[at] == 0xff) continue;
                for (int k = 0; k < 3; k++) sum[k] += art->palette[3 * h->payload[at] + k];
                count++;
            }
    }
    if (count == 0) {
        rgb[0] = rgb[1] = rgb[2] = MODERN_LOOK_NO_HORIZON;
        return;
    }
    int c[3];
    for (int k = 0; k < 3; k++) c[k] = (int)((sum[k] + count / 2) / count);
    if (grey_of(c) < MODERN_LOOK_NIGHT) {
        for (int k = 0; k < 3; k++) rgb[k] = (uint8_t)c[k];
        return;
    }
    for (int k = 0; k < 3; k++) c[k] += ((255 - c[k]) * lift + 50) / 100;
    const int grey = grey_of(c);
    for (int k = 0; k < 3; k++) rgb[k] = (uint8_t)(c[k] + ((grey - c[k]) * MODERN_LOOK_GREY_PERCENT) / 100);
}

void modern_look_fog_colour(const TrackArt *art, uint8_t rgb[3])
{
    const int height = art->horizon.height;
    fog_from_rows(art, height > MODERN_LOOK_FOOT_ROWS ? height - MODERN_LOOK_FOOT_ROWS : 0, height, MODERN_LOOK_LIFT_PERCENT, rgb);
}

void modern_look_fog_colour_sampled(const TrackArt *art, int lift_percent, uint8_t rgb[3])
{
    const int line = art->horizon.misc[1];
    fog_from_rows(art, line - MODERN_LOOK_BAND_ABOVE, line + MODERN_LOOK_BAND_BELOW, lift_percent < 0 ? 0 : lift_percent > 100 ? 100 : lift_percent, rgb);
}

void modern_look_set_sample(ModernLook *look, int on, int lift_percent)
{
    look->sample = on != 0;
    look->lift = lift_percent;
}

void modern_look_set_dark(ModernLook *look, int dark) { look->dark = dark != 0; }

void modern_look_weather_fog(const ModernLook *look, const uint8_t rgb[3], uint8_t out[3])
{
    for (int k = 0; k < 3; k++) out[k] = look->dark ? MODERN_LOOK_DARK : rgb[k];
}

/* the look's fog tables for the art's palette and the colour: kept while neither moved; made again in the rows of the entries that moved when only entries the searches cannot pick did (the brake lamp's flip) */
static void look_tables(ModernLook *look, const TrackArt *art, const uint8_t rgb[3])
{
    if (look->made && memcmp(look->palette, art->palette, sizeof look->palette) == 0 && memcmp(look->rgb, rgb, 3) == 0) return;
    uint8_t rows[256];
    const int patch = look->made && memcmp(look->rgb, rgb, 3) == 0 && modern_tables_patchable(look->palette, art->palette, look->usable, palette_world_usable(), rows);
    if (patch) modern_tables_rows_only(rows);
    modern_fog_tables(art->palette, rgb, look->tables);
    modern_tables_rows_only(NULL);
    memcpy(look->palette, art->palette, sizeof look->palette);
    memcpy(look->usable, palette_world_usable(), sizeof look->usable);
    memcpy(look->rgb, rgb, 3);
    look->made = 1;
}

const ModernStyle *modern_look_style(ModernLook *look, const TrackArt *art, int filter, int fog, int32_t segments)
{
    if (!filter && !fog) return NULL;
    look->style = (ModernStyle){ filter != 0, NULL, 0, 0, 0, 0 };
    if (!fog) return &look->style;
    uint8_t rgb[3];
    if (look->dark) rgb[0] = rgb[1] = rgb[2] = MODERN_LOOK_DARK;
    else if (look->sample) modern_look_fog_colour_sampled(art, look->lift, rgb);
    else modern_look_fog_colour(art, rgb);
    look_tables(look, art, rgb);
    look->style.fog = (const uint8_t (*)[256])look->tables;
    look->style.fog_end = FOG_END_PER_SEGMENT * (float)segments;
    look->style.fog_start = look->style.fog_end * FOG_START_SHARE;
    return &look->style;
}

const ModernStyle *modern_look_fixed_fog(ModernLook *look, const TrackArt *art, int filter, const uint8_t rgb[3], float start,
                                         float end)
{
    look->style = (ModernStyle){ filter != 0, NULL, 0, 0, 0, 0 };
    look_tables(look, art, rgb);
    look->style.fog = (const uint8_t (*)[256])look->tables;
    look->style.fog_start = start;
    look->style.fog_end = end;
    return &look->style;
}
