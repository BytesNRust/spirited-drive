#include "viewer/gen_sky_race.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/race/terrain_light.h"
#include "game/race/light_synth.h"
#include "game/race/weather.h"
#include "platform/platform.h"
#include "sys/port_profile.h"
#include "sys/port_log.h"
#include "sys/port_settings.h"
#include "viewer/drive_light.h"
#include "viewer/gen_sky.h"

static struct {
    char track[16];
    GenSkyHour hour;
    int state;                 /* 0 not asked yet, 1 on, -1 off for this race */
    const uint8_t *source;     /* the picture that was cut */
    FshEntry art;
    uint8_t *texels, *cover;
    uint32_t *plane;
    int marker, width, height, painted;
} sky;

void gen_sky_race_start(const char *track, int time)
{
    snprintf(sky.track, sizeof sky.track, "%s", track != NULL ? track : "");
    sky.hour = time == LIGHT_TIME_DAWN ? GEN_SKY_DAWN : time == LIGHT_TIME_DUSK ? GEN_SKY_DUSK : time == LIGHT_TIME_NIGHT ? GEN_SKY_NIGHT : GEN_SKY_DAY;
    sky.state = 0, sky.painted = 0, sky.source = NULL;
}

/* the mask's texels after its P5 header, NULL without a file of this size */
static const uint8_t *mask_texels(const uint8_t *file, size_t size, int width, int height)
{
    int w = 0, h = 0, used = 0;
    char head[64] = { 0 };
    memcpy(head, file, size < sizeof head - 1 ? size : sizeof head - 1);
    if (sscanf(head, "P5 %d %d 255%n", &w, &h, &used) != 2 || used == 0 || w != width || h != height || size < (size_t)used + 1 + (size_t)w * h) return NULL;
    return file + used + 1;
}

static int cut(const FshEntry *horz)
{
    const char *const dir = getenv("TNFS_SKY_MASKS");
    if (dir == NULL || sky.track[0] == 0 || port_settings_profile() != PROFILE_RESTOMOD) return 0;
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.pgm", dir, sky.track);
    size_t size = 0;
    uint8_t *const file = platform_read_file(path, &size);
    if (file == NULL) return 0;
    const uint8_t *const land = mask_texels(file, size, horz->width, horz->height);
    const size_t n = (size_t)horz->width * horz->height;
    uint8_t *const texels = land != NULL ? malloc(n) : NULL;
    const int marker = texels != NULL ? gen_sky_cut(horz->payload, land, n, texels) : -1;
    platform_free_file(file);
    if (sky.cover == NULL) sky.cover = malloc((size_t)GEN_SKY_CLOUD_SIDE * GEN_SKY_CLOUD_SIDE);
    if (marker < 0 || sky.cover == NULL) {
        port_log("generated sky: %s not used: the horizon picture is %dx%d\n", path, horz->width, horz->height);
        free(texels);
        return 0;
    }
    free(sky.texels);
    sky.texels = texels, sky.marker = marker, sky.art = *horz, sky.art.payload = texels;
    gen_sky_clouds(sky.hour, sky.cover);
    port_log("generated sky: %s, hour %d, marker %d\n", sky.track, (int)sky.hour, marker);
    return 1;
}

const FshEntry *gen_sky_race_art(const FshEntry *horz, int *marker)
{
    if (sky.state == 0 || (sky.state > 0 && sky.source != horz->payload)) sky.state = cut(horz) ? 1 : -1, sky.source = horz->payload;
    if (sky.state < 0) return NULL;
    *marker = sky.marker;
    return &sky.art;
}

int gen_sky_race_sun(int32_t way[3])
{
    if (sky.state <= 0 || port_weather() != WEATHER_CLEAR) return 0;
    float azimuth = 0.0f, elevation = 0.0f;
    if (sky.hour == GEN_SKY_NIGHT) elevation = 0.21f;   /* the moon: low in the sky, 12 degrees */
    else if (!drive_light_sun(&azimuth, &elevation)) {   /* no made shadows: the hour's own sun */
        TerrainLightSun sun;
        terrain_light_sun_shadowed(sky.hour == GEN_SKY_DAWN ? LIGHT_SYNTH_DAWN : sky.hour == GEN_SKY_DUSK ? LIGHT_SYNTH_DUSK : LIGHT_SYNTH_DAY, &sun);
        azimuth = sun.azimuth, elevation = sun.elevation;
    }
    gen_sky_sun_way(azimuth, elevation, way);
    return 1;
}

typedef struct {
    GenSkyShot shot;
    int rows;
} PaintJob;

enum { BAND_ROWS = 16 };

static void paint_band(void *ctx, int index)
{
    const PaintJob *job = ctx;
    const int first = index * BAND_ROWS;
    gen_sky_paint(&job->shot, sky.plane, first, first + BAND_ROWS < job->rows ? first + BAND_ROWS : job->rows);
}

void gen_sky_race_paint(int width, int height, int line, int32_t yaw, const int32_t body[2])
{
    sky.painted = 0;
    if (sky.state <= 0) return;
    if (width != sky.width || height != sky.height) {
        free(sky.plane);
        sky.plane = malloc((size_t)width * height * sizeof *sky.plane);
        sky.width = width, sky.height = height;
    }
    if (sky.plane == NULL) return;
    PaintJob job = { { sky.hour, width, height, line, yaw, body != NULL, body != NULL ? body[0] : 0, body != NULL ? body[1] : 0, sky.cover }, height };
    platform_parallel_for((height + BAND_ROWS - 1) / BAND_ROWS, paint_band, &job, platform_cpu_count());
    sky.painted = 1;
}

const PlatformOverlay *gen_sky_race_overlay(const uint8_t *pixels, int width, int height, const PlatformOverlay *next)
{
    static GenSkyUnder under;
    static PlatformOverlay overlay;
    if (!sky.painted || width != sky.width || height != sky.height) return next;
    under = (GenSkyUnder){ pixels, sky.plane, width, height, (uint8_t)sky.marker, next };
    overlay = gen_sky_under(&under);
    return &overlay;
}
