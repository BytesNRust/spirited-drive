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
    int32_t yaw;               /* the view's this frame */
    int line, rear, rear_body[2];
    FshEntry mirror_art;       /* the same picture cut with a second marker: the rear-view mirror's sky */
    uint8_t *mirror_texels;
    int mirror_marker, mirror_width, mirror_row;   /* the mirror's picture: 0 wide until it has drawn */
    uint32_t *rear_plane;
} sky;

/* the race's mask file; 0 when this race takes no generated sky */
static int mask_path(char *path, size_t size)
{
    const char *const dir = getenv("TNFS_SKY_MASKS");
    if (dir == NULL || sky.track[0] == 0 || port_settings_profile() != PROFILE_RESTOMOD) return 0;
    snprintf(path, size, "%s/%s.pgm", dir, sky.track);
    return 1;
}

void gen_sky_race_start(const char *track, int time)
{
    snprintf(sky.track, sizeof sky.track, "%s", track != NULL ? track : "");
    sky.hour = time == LIGHT_TIME_DAWN ? GEN_SKY_DAWN : time == LIGHT_TIME_DUSK ? GEN_SKY_DUSK : time == LIGHT_TIME_NIGHT ? GEN_SKY_NIGHT : GEN_SKY_DAY;
    sky.state = 0, sky.painted = 0, sky.source = NULL, sky.mirror_width = 0;
}

int gen_sky_race_tint(float tint[3])
{
    char path[1024];
    if (!mask_path(path, sizeof path)) return 0;
    size_t size = 0;
    uint8_t *const file = platform_read_file(path, &size);
    if (file == NULL) return 0;
    platform_free_file(file);
    if (!gen_sky_tint(sky.hour, tint)) return 0;
    port_log("generated sky: the light's tint %.2f %.2f %.2f\n", tint[0], tint[1], tint[2]);
    return 1;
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
    char path[1024];
    if (!mask_path(path, sizeof path)) return 0;
    size_t size = 0;
    uint8_t *const file = platform_read_file(path, &size);
    if (file == NULL) return 0;
    const uint8_t *const land = mask_texels(file, size, horz->width, horz->height);
    const size_t n = (size_t)horz->width * horz->height;
    uint8_t *const texels = land != NULL ? malloc(n) : NULL;
    const int marker = texels != NULL ? gen_sky_cut(horz->payload, land, n, texels, 255) : -1;
    uint8_t *const behind = marker > 0 ? malloc(n) : NULL;   /* under 0xff: the 2D layer's copy of the mirror takes that one as nothing drawn */
    const int mirror_marker = behind != NULL ? gen_sky_cut(horz->payload, land, n, behind, marker - 1) : -1;
    platform_free_file(file);
    if (sky.cover == NULL) sky.cover = malloc((size_t)GEN_SKY_CLOUD_SIDE * GEN_SKY_CLOUD_SIDE);
    if (mirror_marker < 0 || sky.cover == NULL) {
        port_log("generated sky: %s not used: the horizon picture is %dx%d\n", path, horz->width, horz->height);
        free(texels);
        free(behind);
        return 0;
    }
    free(sky.texels);
    sky.texels = texels, sky.marker = marker, sky.art = *horz, sky.art.payload = texels;
    free(sky.mirror_texels);
    sky.mirror_texels = behind, sky.mirror_marker = mirror_marker, sky.mirror_art = *horz, sky.mirror_art.payload = behind;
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
    uint32_t *plane;
    int first, rows;
} PaintJob;

enum { BAND_ROWS = 16 };

static void paint_band(void *ctx, int index)
{
    const PaintJob *job = ctx;
    const int first = job->first + index * BAND_ROWS;
    gen_sky_paint(&job->shot, job->plane, first, first + BAND_ROWS < job->rows ? first + BAND_ROWS : job->rows);
}

const FshEntry *gen_sky_race_mirror(const FshEntry *horz, int width, int height)
{
    int marker;
    if (gen_sky_race_art(horz, &marker) == NULL) return NULL;
    sky.mirror_width = width, sky.mirror_row = height / 2;
    return &sky.mirror_art;
}

static void paint(const GenSkyShot *shot, uint32_t *plane, int first, int last)
{
    PaintJob job = { *shot, plane, first, last };
    platform_parallel_for((last - first + BAND_ROWS - 1) / BAND_ROWS, paint_band, &job, platform_cpu_count());
}

void gen_sky_race_paint(int width, int height, int line, int32_t yaw, const int32_t body[2], const int32_t rear_body[2])
{
    sky.painted = 0;
    if (sky.state <= 0) return;
    if (width != sky.width || height != sky.height) {
        free(sky.plane);
        free(sky.rear_plane);
        sky.plane = malloc((size_t)width * height * sizeof *sky.plane);
        sky.rear_plane = malloc((size_t)width * height * sizeof *sky.rear_plane);
        sky.width = width, sky.height = height;
    }
    if (sky.plane == NULL || sky.rear_plane == NULL) return;
    sky.yaw = yaw, sky.line = line, sky.rear = rear_body != NULL;
    if (sky.rear) sky.rear_body[0] = rear_body[0], sky.rear_body[1] = rear_body[1];
    const GenSkyShot shot = { sky.hour, width, height, line, yaw, body != NULL, body != NULL ? body[0] : 0, body != NULL ? body[1] : 0, sky.cover };
    paint(&shot, sky.plane, 0, height);
    sky.painted = 1;
}

/* the mirror's sky: the one behind, on the rows where the mirror shows and level with its middle; `next` when it does not show */
static const PlatformOverlay *behind(const uint8_t *pixels, int width, int height, const PlatformOverlay *next)
{
    static GenSkyUnder under;
    static PlatformOverlay overlay;
    GenSkyBox box;
    if (sky.mirror_width <= 0 || !gen_sky_find(pixels, width, height, (uint8_t)sky.mirror_marker, &box)) return next;
    const int shown = box.right - box.left + 1;
    const int line = box.top + (int)((int64_t)sky.mirror_row * shown / sky.mirror_width);
    const GenSkyShot shot = { sky.hour, width, height, line, sky.yaw + (1 << 23), sky.rear, sky.rear_body[0], sky.rear_body[1] + line - sky.line,
                              sky.cover };
    paint(&shot, sky.rear_plane, box.top, box.bottom + 1);
    under = (GenSkyUnder){ pixels, sky.rear_plane, width, height, (uint8_t)sky.mirror_marker, next, width / 2 + box.left + shown / 2 };
    overlay = gen_sky_under(&under);
    return &overlay;
}

const PlatformOverlay *gen_sky_race_overlay(const uint8_t *pixels, int width, int height, const PlatformOverlay *next)
{
    static GenSkyUnder under;
    static PlatformOverlay overlay;
    if (!sky.painted || width != sky.width || height != sky.height) return next;
    under = (GenSkyUnder){ pixels, sky.plane, width, height, (uint8_t)sky.marker, behind(pixels, width, height, next), 0 };
    overlay = gen_sky_under(&under);
    return &overlay;
}
