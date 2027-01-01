/* The Model window's car (editor/model_scene.c): it draws exactly the texels and palette the Preview window shows (M4: the race's painted textures, the race's 6 bits
 * a channel), and in the Preview's night view (M3): by day the file's colours, at night the palette in the track's light and the lamp texels the masks name lit in
 * their fixed colours, only with the switches that light them. A synthetic car (a box with a textured side, mesh_build/shpi_build/cfm_build: no game data) and a
 * mask with head and brake lights; with the CD's P911 in original/ (skipped without) the same from its own masks, and TNFS_MODEL_SHOTS=DIR writes the pictures. */
#include "model_scene.h"
#include "card_backdrop.h"
#include "card_photo.h"
#include "formats/car_brake_lamp.h"
#include "formats/car_mask_codec.h"
#include "formats/car_night.h"
#include "formats/cfm_build.h"
#include "formats/mesh_build.h"
#include "formats/png.h"
#include "formats/shpi_build.h"
#include "raster/shine_class.h"
#include "test.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

enum { W = 320, H = 200, SIDE = 8 };

static char base[256];

/* a box whose texels use every palette entry, as a car's own textures can: blues where the side is, near pairs of greys elsewhere. The tones then
 * have to merge colours to find room */
static int full_palette_box;

/* the box of test_car_scene.c: 6 two-sided quads, the +x one textured with "side" (8 x 8); with `wheel` the other five with "tyr1", a texture with no
 * mask whose texels are all palette index 1 (as a wheel's are low indices: W1, 2026-11-20 test) */
static uint8_t *make_cfm_of(size_t *len, int wheel)
{
    static MeshVertex v[8];
    static MeshUv uv[4] = { { 0, 0 }, { 7, 0 }, { 7, 7 }, { 0, 7 } };
    static MeshDescPolygon p[6];
    static MeshTexture t[4];
    static uint32_t surface[6] = { 0, 1, 2, 3, 4, 5 };
    static MeshDescGroup g[1];
    const int sx[8] = { -1, 1, 1, -1, -1, 1, 1, -1 }, sy[8] = { -1, -1, 1, 1, -1, -1, 1, 1 }, sz[8] = { -1, -1, -1, -1, 1, 1, 1, 1 };
    for (int i = 0; i < 8; i++) v[i] = (MeshVertex){ sx[i] * 2 * 300, sy[i] * 300, sz[i] * 400 };
    const uint32_t face[6][4] = { { 0, 1, 2, 3 }, { 5, 4, 7, 6 }, { 4, 0, 3, 7 }, { 1, 5, 6, 2 }, { 3, 2, 6, 7 }, { 4, 5, 1, 0 } };
    for (int i = 0; i < 6; i++) {
        const int textured = i == 3 || wheel;
        p[i] = (MeshDescPolygon){ .flags = 4 | (textured ? 0x80 : 0), .unknown_1 = (uint8_t)(0x01 | (textured ? 0x10 : 0)),
                                  .texture = (uint8_t)(i == 3 ? 0 : wheel ? 3 : 1 + i % 2), .has_uv = textured };
        for (int k = 0; k < 4; k++) p[i].vertex[k] = face[i][k], p[i].uv[k] = (uint32_t)k;
    }
    memcpy(t[0].label, "side", 4), memcpy(t[0].name, "side", 4);
    memcpy(t[3].label, "tyr1", 4), memcpy(t[3].name, "tyr1", 4);
    t[1].unknown_1[0] = 0x80 | 0x40 << 8;
    t[2].unknown_1[0] = 0x20 << 16 | 0xC0 << 8;
    memcpy(g[0].name, "surface", 7), g[0].polygons = surface, g[0].count = 6;
    MeshDesc d = { 0 };
    d.vertices = v, d.vertex_count = 8, d.uvs = uv, d.uv_count = 4, d.polygons = p, d.polygon_count = 6, d.textures = t, d.texture_count = 4, d.groups = g, d.group_count = 1;
    uint8_t *orip = NULL;
    size_t orip_len = 0;
    ExchangeError err = { { 0 } };
    if (!mesh_build(&d, &orip, &orip_len, &err)) return NULL;
    static uint8_t pal[768], side[SIDE * SIDE], tyre[4 * SIDE * 4 * SIDE];
    for (int i = 0; i < 256; i++) pal[3 * i] = (uint8_t)(i | 3), pal[3 * i + 1] = (uint8_t)(255 - i), pal[3 * i + 2] = (uint8_t)(i / 2 + 1);   /* low bits the race drops */
    pal[3 * 0xfe] = 172, pal[3 * 0xfe + 1] = 252, pal[3 * 0xfe + 2] = 64;   /* the brake lamp's entry in the CD's files: a phosphor green the race never shows */
    for (int i = 0; i < SIDE * SIDE; i++) side[i] = (uint8_t)(40 + i), tyre[i] = 1;
    for (int i = 3 * SIDE; i < 4 * SIDE; i++) side[i] = 0xfe;   /* a row of brake lamp in the paint: the race paints it, not the mask */
    int tyre_side = SIDE;
    if (full_palette_box) {
        for (int i = 0; i < 0xfa; i++) {
            const int grey = i / 4 * 4;
            pal[3 * i] = pal[3 * i + 1] = (uint8_t)grey, pal[3 * i + 2] = (uint8_t)(grey + (i % 2) * 4);
        }
        for (int i = 40; i < 104; i++) pal[3 * i] = (uint8_t)(24 + (i % 2) * 4), pal[3 * i + 1] = 52, pal[3 * i + 2] = 100;
        tyre_side = 4 * SIDE;
        for (int i = 0; i < tyre_side * tyre_side; i++) tyre[i] = (uint8_t)(i % 0xfa);
    }
    const ShpiDescEntry e[3] = { { .name = { '!', 'P', 'A', 'L' }, .type = 0x24, .width = 256, .height = 1, .data = pal, .block_size = SHPI_BLOCK_AUTO },
                                 { .name = { 's', 'i', 'd', 'e' }, .type = 0x7b, .width = SIDE, .height = SIDE, .data = side, .block_size = SHPI_BLOCK_AUTO, .dir_index = 1 },
                                 { .name = { 't', 'y', 'r', '1' }, .type = 0x7b, .width = (uint16_t)tyre_side, .height = (uint16_t)tyre_side, .data = tyre, .block_size = SHPI_BLOCK_AUTO, .dir_index = 2 } };
    uint8_t *shpi = NULL;
    size_t shpi_len = 0;
    if (!shpi_build(e, 3, &shpi, &shpi_len, &err)) return free(orip), NULL;
    const uint8_t *const child[CFM_CHILDREN] = { orip, shpi, orip, shpi };
    const size_t clen[CFM_CHILDREN] = { orip_len, shpi_len, orip_len, shpi_len };
    uint8_t *cfm = NULL;
    const int ok = cfm_build(child, clen, &cfm, len, &err);
    free(orip), free(shpi);
    return ok ? cfm : NULL;
}

static uint8_t *make_cfm(size_t *len) { return make_cfm_of(len, 0); }

static int write_file(const char *path, const uint8_t *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) return 0;
    const int ok = fwrite(data, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

/* side_mask.png: the top two rows headlights, the bottom two brake lights, the rest paint (or, `matte`, all matte: nothing shines) */
static int make_mask_of(const char *dir, int matte);

/* the same mask with the fixture's lamp row (row 3, palette entry 0xfe) marked as brake lights too: the mask says where the car's brake lights are */
static int make_mask_lamp_row(const char *dir)
{
    uint8_t mask[SIDE * SIDE], *png = NULL;
    size_t n = 0;
    for (int i = 0; i < SIDE * SIDE; i++)
        mask[i] = i < 2 * SIDE ? CAR_MASK_HEADLIGHT : i >= (SIDE - 2) * SIDE || (i >= 3 * SIDE && i < 4 * SIDE) ? CAR_MASK_BRAKE : CAR_MASK_PAINT;
    if (!car_mask_write(mask, SIDE, SIDE, &png, &n)) return 0;
    char path[400];
    snprintf(path, sizeof path, "%s/side_mask.png", dir);
    const int ok = write_file(path, png, n);
    png_free(png);
    return ok;
}

static int make_mask_of(const char *dir, int matte)
{
    uint8_t mask[SIDE * SIDE], *png = NULL;
    size_t n = 0;
    for (int i = 0; i < SIDE * SIDE; i++)
        mask[i] = matte ? CAR_MASK_MATTE : i < 2 * SIDE ? CAR_MASK_HEADLIGHT : i >= (SIDE - 2) * SIDE ? CAR_MASK_BRAKE : CAR_MASK_PAINT;
    if (!car_mask_write(mask, SIDE, SIDE, &png, &n)) return 0;
    char path[400];
    snprintf(path, sizeof path, "%s/side_mask.png", dir);
    const int ok = write_file(path, png, n);
    png_free(png);
    return ok;
}

static int make_mask(const char *dir) { return make_mask_of(dir, 0); }

/* an envmap PNG of one grey `level` (128 is the neutral: no lift, no shade) */
static int make_envmap(const char *path, uint8_t level)
{
    static uint8_t img[16 * 16 * 4];
    for (int i = 0; i < 16 * 16; i++) img[4 * i] = img[4 * i + 1] = img[4 * i + 2] = level, img[4 * i + 3] = 255;
    uint8_t *png = NULL;
    size_t n = 0;
    const int ok = png_write_rgba(img, 16, 16, &png, &n) == PNG_OK && write_file(path, png, n);
    png_free(png);
    return ok;
}

static uint8_t rgba[W * H * 4];

typedef struct {
    int drawn, lamps;
    long light;   /* the sum of the channels of the pixels drawn */
    uint32_t hash;
} Picture;

static Picture picture(ModelScene *m, const Orbit *o, const CarNightState *night, const char *shot)
{
    Picture p = { 0, 0, 0, 2166136261u };
    CHECK(model_scene_render(m, o, W, H, night, rgba));
    for (size_t i = 0; i < sizeof rgba; i++) p.hash = (p.hash ^ rgba[i]) * 16777619u;
    for (int i = 0; i < W * H; i++)
        if (rgba[4 * i + 3] != 0) p.drawn++, p.light += rgba[4 * i] + rgba[4 * i + 1] + rgba[4 * i + 2];
    p.lamps = model_scene_lamp_pixels(m);
    const char *dir = getenv("TNFS_MODEL_SHOTS");
    if (dir != NULL && shot != NULL) {
        uint8_t *png = NULL;
        size_t n = 0;
        char path[400];
        snprintf(path, sizeof path, "%s/%s.png", dir, shot);
        if (png_write_rgba(rgba, W, H, &png, &n) == PNG_OK) write_file(path, png, n);
        png_free(png);
    }
    return p;
}


#include "editor_model_scene_shine.h"
#include "editor_model_scene_lamps.h"

int main(void)
{
    snprintf(base, sizeof base, "%s/model_scene_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(base) == NULL) return 2;
    test_a_synthetic_car();
    test_the_card_photo();
    test_the_race_colours();
    test_the_body_shine();
    test_the_cds_911();
    test_the_cds_police_shines();
    test_the_shine_tones();
    test_the_merged_texels_come_back();
    test_the_cds_corvette_shines();
    test_a_texture_with_no_mask_keeps_its_colours();
    test_the_brake_lamp_is_the_races();
    test_marked_police_lamps_flash();
    test_unmarked_lamp_texels_stay_dark();
    test_the_cds_brake_lamps();
    test_the_car_is_framed();
    test_the_cds_cars_are_framed();
    test_drawn_pop_up_lids();
    return TEST_REPORT();
}
