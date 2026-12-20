/* port (body shine): the envmap pass (shine_draw.h) on a software target: only the texels the class map calls paint or shine change, through the
 * table of the pixel's envmap level; the edge rules of the exe's mapper and of Modern 3D's hold for the pass; Modern 3D's pass is
 * perspective-correct; a recorded draw is the direct one. */
#include "game/gfx/raster_record.h"
#include "game/race/car_envmap.h"
#include "game/race/car_repaint.h"
#include "game/viewer/shine_draw.h"
#include "raster/object_mappers.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { W = 64, H = 48, TEX = 8, START = 50 };

static uint8_t screen_px[W * H];
static uint8_t klass[TEX * TEX];
static const QuadTarget Q = { screen_px, W, 0, 0, W, H };
static const ShineClass CLS = { klass, TEX, TEX };
static uint8_t tex_texels[TEX * TEX] = { 100 };   /* the polygons' texture, as the mapper draws it (no 0xff: every texel drawn) */
static const FshEntry TEXE = { .type = FSH_TYPE_BITMAP, .width = TEX, .height = TEX, .payload = tex_texels, .payload_size = sizeof tex_texels };

static void setup(void)
{
    memset(screen_px, START, sizeof screen_px);
    for (int y = 0; y < TEX; y++)
        for (int x = 0; x < TEX; x++) klass[y * TEX + x] = x < TEX / 2 ? 0 : 255;   /* left half paint, right half matte */
}

/* the envmap image is all sky, and the tables of the envmap are the ones the tests set (env_setup) */
static uint8_t image[CAR_ENVMAP_SIZE * CAR_ENVMAP_SIZE];
static uint8_t paint_tab[CAR_SHINE_LEVELS][256], glass_tab[CAR_SHINE_LEVELS][256], paint_hard[CAR_SHINE_LEVELS][256], glass_hard[CAR_SHINE_LEVELS][256];

/* the envmap pass on the draft's own class codes (car_repaint.h: 0 paint, 1 matte, 2 shine): paint through the paint table, the glass and lamps
 * (shine) through the glass table, matte not at all. The image is all `sample`. */
static EnvShine env_setup(uint8_t sample)
{
    setup();
    memset(image, sample, sizeof image);
    memset(paint_hard, 0, sizeof paint_hard), memset(glass_hard, 0, sizeof glass_hard);
    for (int l = 0; l < CAR_SHINE_LEVELS; l++)
        for (int i = 0; i < 256; i++) {
            paint_tab[l][i] = (uint8_t)(i == START ? 60 + l : i);
            glass_tab[l][i] = (uint8_t)(i == START ? 160 + l : i);
        }
    for (int y = 0; y < TEX; y++)
        for (int x = 0; x < TEX; x++) klass[y * TEX + x] = x < 3 ? REPAINT_DRAFT_PAINT : x < 6 ? REPAINT_DRAFT_SHINE : REPAINT_DRAFT_MATTE;
    return (EnvShine){ .paint = paint_tab, .glass = glass_tab, .image = image, .paint_hard = paint_hard, .glass_hard = glass_hard };
}

/* the paint table adds one to every entry, so a pixel the pass draws once shows START + 1 and twice START + 2; every texel is paint */
static EnvShine env_plus_one(void)
{
    const EnvShine env = env_setup(255);
    for (int l = 0; l < CAR_SHINE_LEVELS; l++)
        for (int i = 0; i < 255; i++) paint_tab[l][i] = (uint8_t)(i + 1);
    for (int i = 0; i < TEX * TEX; i++) klass[i] = REPAINT_DRAFT_PAINT;
    return env;
}

/* every corner's sphere-map uv at the image's centre */
static void centre(int32_t packed[4])
{
    const float c[2] = { 0.5f, 0.5f };
    for (int i = 0; i < 4; i++) packed[i] = car_envmap_pack(c);
}

static void test_the_envmap_shines_the_drafts_glass(void)
{
    const EnvShine env = env_setup(255);
    const int32_t screen[8] = { 8, 8, 40, 8, 40, 40, 8, 40 }, uv[8] = { 0, 0, TEX, 0, TEX, TEX, 0, TEX };
    int32_t packed[4];
    centre(packed);
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    CHECK(screen_px[24 * W + 10] >= 60 && screen_px[24 * W + 10] < 60 + CAR_SHINE_LEVELS);    /* paint: the paint table */
    CHECK(screen_px[24 * W + 22] >= 160 && screen_px[24 * W + 22] < 160 + CAR_SHINE_LEVELS);  /* shine (glass, lamps): the glass table */
    CHECK_EQ_INT(screen_px[24 * W + 36], START);                                              /* matte: untouched */
}

/* the body class (REPAINT_DRAFT_BODY: a texel that keeps its colour and shines like the body): it goes through the paint table at the body's
 * gain, not through the glass table at the glass's. The paint table is what dims a dark tone, so a black roof shines as the black paint does */
static void test_the_body_class_shines_through_the_paint_table_at_the_body_gain(void)
{
    const EnvShine env = env_setup(255);
    for (int y = 0; y < TEX; y++)
        for (int x = 6; x < TEX; x++) klass[y * TEX + x] = REPAINT_DRAFT_BODY;
    const int32_t screen[8] = { 8, 8, 40, 8, 40, 40, 8, 40 }, uv[8] = { 0, 0, TEX, 0, TEX, TEX, 0, TEX };
    int32_t packed[4];
    centre(packed);
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    const int lo = (int)floorf(car_envmap_level(255, CAR_ENVMAP_BODY_GAIN));
    for (int x = 33; x < 39; x++) {   /* the texels 6 and 7 of the 32-wide polygon, 4 pixels each */
        const int v = screen_px[24 * W + x];
        CHECK(v == 60 + lo || v == 60 + lo + 1);   /* the paint table's entry at the body's level, never the glass table's (160+) */
    }
}

/* the byte whose paint level falls a third of the way from level 8 to 9, whatever the paint's gain */
static uint8_t between_8_and_9(void)
{
    for (int b = 128; b < 256; b++)
        if (car_envmap_level((uint8_t)b, CAR_ENVMAP_BODY_GAIN) >= 8.25f) return (uint8_t)b;
    return 255;
}

/* where the two levels' entries a pixel falls between are far apart in colour (`hard`), the pixel takes the nearer one, not a dither of both */
static void test_a_hard_step_is_not_dithered(void)
{
    const uint8_t sample = between_8_and_9();
    CHECK(car_envmap_level(sample, CAR_ENVMAP_BODY_GAIN) < 8.75f);
    EnvShine env = env_setup(sample);
    const int32_t screen[8] = { 8, 8, 40, 8, 40, 40, 8, 40 }, uv[8] = { 0, 0, 2, 0, 2, TEX, 0, TEX };
    int32_t packed[4];
    centre(packed);
    int lower = 0, upper = 0;
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    for (int y = 10; y < 38; y++)
        for (int x = 10; x < 38; x++) lower += screen_px[y * W + x] == 68, upper += screen_px[y * W + x] == 69;
    CHECK(lower > 0 && upper > 0);   /* an ordinary step is dithered between the two */
    env_setup(sample);
    memset(paint_hard[8], 1, 256);
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    lower = upper = 0;
    for (int y = 10; y < 38; y++)
        for (int x = 10; x < 38; x++) lower += screen_px[y * W + x] == 68, upper += screen_px[y * W + x] == 69;
    CHECK(lower > 0 && upper == 0);  /* a hard one takes the nearer level (8.29: 8) everywhere */
}

/* a dark sample shades the paint below the neutral: the paint table's entries for levels 1 and 2 (61, 62), where a neutral sample gives the
 * neutral level's entry (64) exactly */
static void test_a_dark_sample_shades_the_paint_below_neutral(void)
{
    const float centre_uv[2] = { 0.5f, 0.5f };
    const int32_t c = car_envmap_pack(centre_uv);
    const int32_t packed[4] = { c, c, c, c };
    const int32_t screen[8] = { 8, 8, 40, 8, 40, 40, 8, 40 }, uv[8] = { 0, 0, TEX, 0, TEX, TEX, 0, TEX };
    EnvShine env = env_setup(0);
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    for (int y = 24; y < 26; y++)
        for (int x = 10; x < 14; x++) CHECK(screen_px[y * W + x] >= 61 && screen_px[y * W + x] <= 62);
    env = env_setup(128);
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    CHECK_EQ_INT(screen_px[24 * W + 10], 64);
}

/* Body shine (Customize): Off leaves the paint, the body class and the glass and lamps (class 128) as drawn, Soft moves each half as far from
 * the neutral level, Full as before */
static void test_the_body_shine_positions_move_paint_and_glass(void)
{
    const int32_t screen[8] = { 8, 8, 40, 8, 40, 40, 8, 40 }, uv[8] = { 0, 0, TEX, 0, TEX, TEX, 0, TEX };
    int32_t packed[4];
    centre(packed);
    static const struct { float cut; int sample, lo, hi; } CASES[] = { { 1.0f, 255, 0, 0 }, { 0.5f, 255, 7, 8 }, { 0.5f, 0, 2, 3 } };
    for (int c = 0; c < 3; c++) {
        EnvShine env = env_setup((uint8_t)CASES[c].sample);   /* Full: the glass's level as it is shined */
        shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
        const int glass_full = screen_px[24 * W + 22];
        env = env_setup((uint8_t)CASES[c].sample);
        env.paint_cut = CASES[c].cut;
        for (int y = 0; y < TEX; y++)
            for (int x = 6; x < TEX; x++) klass[y * TEX + x] = REPAINT_DRAFT_BODY;
        shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
        for (int x = 10; x < 14; x++) {
            const int v = screen_px[24 * W + x];
            if (CASES[c].cut >= 1.0f) CHECK_EQ_INT(v, START);
            else CHECK(v == 60 + CASES[c].lo || v == 60 + CASES[c].hi);
        }
        if (CASES[c].cut >= 1.0f) CHECK_EQ_INT(screen_px[24 * W + 36], START);
        const int glass = screen_px[24 * W + 22];
        if (CASES[c].cut >= 1.0f) CHECK_EQ_INT(glass, START);   /* Off: no reflection on the glass either */
        else {   /* Soft: between the neutral and Full's level (a level moves one step of the table a pixel) */
            const int full = glass_full - 160, half = glass - 160;
            CHECK(half >= (full < CAR_SHINE_NEUTRAL ? full : CAR_SHINE_NEUTRAL) && half <= (full > CAR_SHINE_NEUTRAL ? full : CAR_SHINE_NEUTRAL) + 1);
            CHECK(full != CAR_SHINE_NEUTRAL ? half != full : 1);
        }
    }
}

static void test_a_triangle_and_the_clip(void)
{
    const EnvShine env = env_plus_one();
    const int32_t screen[8] = { 8, 8, 56, 8, 8, 40 }, uv[8] = { 0, 0, TEX, 0, 0, TEX };
    int32_t packed[4];
    centre(packed);
    QuadTarget clipped = Q;
    clipped.clip_left = 20, clipped.clip_right = 30;
    shine_draw_env_affine(&clipped, &CLS, &env, screen, uv, packed, 3, OBJ_TRIANGLE, &TEXE, MAP_OPAQUE);
    CHECK_EQ_INT(screen_px[12 * W + 25], START + 1);
    CHECK_EQ_INT(screen_px[12 * W + 15], START);   /* left of the clip */
    CHECK_EQ_INT(screen_px[12 * W + 35], START);   /* right of it */
    CHECK_EQ_INT(screen_px[38 * W + 50], START);   /* outside the triangle */
}

/* a square through pixel centres on its diagonal: every pixel inside is brightened once (the table adds one: twice would show as +2) */
static void test_the_diagonal_is_drawn_once(void)
{
    const EnvShine env = env_plus_one();
    const int32_t screen[8] = { 8, 8, 40, 8, 40, 40, 8, 40 }, uv[8] = { 0, 0, TEX, 0, TEX, TEX, 0, TEX };
    int32_t packed[4];
    centre(packed);
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    int twice = 0, missed = 0;
    for (int y = 9; y < 39; y++)
        for (int x = 9; x < 39; x++) {
            twice += screen_px[y * W + x] == START + 2;
            missed += screen_px[y * W + x] == START;
        }
    CHECK_EQ_INT(twice, 0);
    CHECK_EQ_INT(missed, 0);
}

/* two polygons meeting on a 45 degree edge through pixel centres: the exe's mapper draws those pixels for each, so the pass reaches them
 * for each too (it follows each polygon's own draw, which overwrites the other's) and never leaves a gap, whichever way each winds */
static void test_a_shared_edge_between_polygons_leaves_no_gap(void)
{
    for (int flip = 0; flip < 2; flip++) {
        const EnvShine env = env_plus_one();
        const int32_t a[8] = { 8, 8, 40, 8, 8, 40 }, b[8] = { 40, 8, 40, 40, 8, 40 }, bf[8] = { 40, 8, 8, 40, 40, 40 };
        const int32_t uv[8] = { 0, 0, TEX, 0, 0, TEX };
        int32_t packed[4];
        centre(packed);
        shine_draw_env_affine(&Q, &CLS, &env, a, uv, packed, 3, OBJ_TRIANGLE, &TEXE, MAP_OPAQUE);
        shine_draw_env_affine(&Q, &CLS, &env, flip ? bf : b, uv, packed, 3, OBJ_TRIANGLE, &TEXE, MAP_OPAQUE);
        int missed = 0;
        for (int y = 9; y < 39; y++)
            for (int x = 9; x < 39; x++) missed += screen_px[y * W + x] == START;
        CHECK_EQ_INT(missed, 0);
    }
}

/* the exe's mapper has no pixel-centre offset: a pixel is the polygon's when its (x, y) lies in the closed outline, so a quad from (8,8) to (40,40)
 * fills 8..40 on both axes. The pass keeps to those pixels, no more (a pixel past them was not redrawn by the polygon, and shining it again
 * would brighten it twice: a light line down a seam) and no fewer (a dark dot) */
static void test_the_exe_path_keeps_to_the_mappers_pixels(void)
{
    const EnvShine env = env_plus_one();
    const int32_t screen[8] = { 8, 8, 40, 8, 40, 40, 8, 40 }, uv[8] = { 0, 0, TEX, 0, TEX, TEX, 0, TEX };
    int32_t packed[4];
    centre(packed);
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    CHECK(screen_px[8 * W + 8] != START);     /* the corner pixel */
    CHECK(screen_px[40 * W + 40] != START);   /* the far corner pixel */
    CHECK(screen_px[20 * W + 8] != START && screen_px[20 * W + 40] != START);
    CHECK(screen_px[8 * W + 20] != START && screen_px[40 * W + 20] != START);
    CHECK_EQ_INT(screen_px[20 * W + 7], START);   /* one pixel out is not */
    CHECK_EQ_INT(screen_px[20 * W + 41], START);
    CHECK_EQ_INT(screen_px[7 * W + 20], START);
    CHECK_EQ_INT(screen_px[41 * W + 20], START);
}

/* two quads side by side meeting on x = 24: the mapper draws column 24 for each, the later one over the earlier one's, and the pass follows each
 * draw, so the column is shined once. The test resets the column between the two draws, as the exe's draw does before each polygon's pass */
static void test_the_columns_both_polygons_cover_are_shined_once_each_after_their_own_draw(void)
{
    const EnvShine env = env_plus_one();
    const int32_t left[8] = { 8, 8, 24, 8, 24, 40, 8, 40 }, right[8] = { 24, 8, 40, 8, 40, 40, 24, 40 }, uv[8] = { 0, 0, TEX, 0, TEX, TEX, 0, TEX };
    int32_t packed[4];
    centre(packed);
    shine_draw_env_affine(&Q, &CLS, &env, left, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    for (int y = 8; y <= 40; y++) screen_px[y * W + 24] = START;   /* the right quad's own draw over the shared column */
    shine_draw_env_affine(&Q, &CLS, &env, right, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    for (int y = 9; y < 40; y++) CHECK_EQ_INT(screen_px[y * W + 24], START + 1);
    for (int y = 9; y < 40; y++) CHECK_EQ_INT(screen_px[y * W + 23], START + 1);   /* the left's own, not the right's reach */
}

/* a floor 10 below the eye from z 200 to 20, v 0 .. TEX over it: paint where v < TEX / 2. Perspective-correct, the boundary is at depth 110 */
static void test_camera_pass_is_perspective_correct(void)
{
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    shine_draw_set_view(&view);
    const EnvShine env = env_plus_one();
    for (int y = 0; y < TEX; y++)
        for (int x = 0; x < TEX; x++) klass[y * TEX + x] = y < TEX / 2 ? 0 : 255;
    const int32_t far_l[3] = { -20, -10, 200 }, far_r[3] = { 20, -10, 200 }, near_r[3] = { 20, -10, 20 }, near_l[3] = { -20, -10, 20 };
    const int32_t *const cam[4] = { far_l, far_r, near_r, near_l };
    const int32_t uv[8] = { 0, 0, TEX << 16, 0, TEX << 16, TEX << 16, 0, TEX << 16 };
    int32_t packed[4];
    centre(packed);
    shine_draw_env_camera(&Q, &CLS, &env, uv, cam, packed, 4);
    int boundary = -1;
    for (int y = 0; y < H; y++)
        if (screen_px[y * W + view.centre_x] == START + 1) boundary = y;   /* the last painted row: the nearest of the paint half */
    const int expect = view.centre_y - (int)((double)-10 * view.focal_x / 110);
    CHECK(boundary > 0);
    CHECK(abs(boundary - expect) <= 2);
}

static void test_a_polygon_behind_the_eye_draws_nothing(void)
{
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    shine_draw_set_view(&view);
    const EnvShine env = env_plus_one();
    const int32_t a[3] = { -20, -10, -5 }, b[3] = { 20, -10, -5 }, c[3] = { 0, 10, -50 };
    const int32_t *const cam[4] = { a, b, c, c };
    const int32_t uv[8] = { 0, 0, TEX << 16, 0, 0, TEX << 16, 0, 0 };
    int32_t packed[4];
    centre(packed);
    shine_draw_env_camera(&Q, &CLS, &env, uv, cam, packed, 3);
    for (int i = 0; i < W * H; i++) CHECK(screen_px[i] == START);
}

static void test_recorded_is_the_direct_draw(void)
{
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    shine_draw_set_view(&view);
    const EnvShine env = env_setup(200);
    for (int i = 0; i < TEX * TEX; i++) klass[i] = (uint8_t)((i % 3) == 0 ? 255 : 0);
    const int32_t screen[8] = { 5, 6, 58, 12, 50, 44, 9, 40 }, uv[8] = { 0, 0, TEX, 1, TEX, TEX, 1, TEX };
    const int32_t a[3] = { -20, -10, 200 }, b[3] = { 20, -10, 200 }, c[3] = { 20, -10, 20 }, d[3] = { -20, -10, 20 };
    const int32_t *const cam[4] = { a, b, c, d };
    const int32_t uv16[8] = { 0, 0, TEX << 16, 0, TEX << 16, TEX << 16, 0, TEX << 16 };
    int32_t packed[4];
    centre(packed);
    static uint8_t direct[W * H];
    for (int i = 0; i < W * H; i++) screen_px[i] = (uint8_t)(i * 7 % 3 == 0 ? START : 20);
    uint8_t before[W * H];
    memcpy(before, screen_px, sizeof before);
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    shine_draw_env_camera(&Q, &CLS, &env, uv16, cam, packed, 4);
    memcpy(direct, screen_px, sizeof direct);
    CHECK(memcmp(direct, before, sizeof before) != 0);
    memcpy(screen_px, before, sizeof before);
    struct RasterRecorder *rec = malloc(sizeof *rec);
    raster_record_begin(rec, screen_px);
    shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
    shine_draw_env_camera(&Q, &CLS, &env, uv16, cam, packed, 4);
    CHECK(memcmp(screen_px, before, sizeof before) == 0);   /* nothing drawn until the flush */
    raster_record_end(rec);
    CHECK(memcmp(screen_px, direct, sizeof direct) == 0);
    free(rec);
}

/* W3 (our test, 2026-11-20: thin light lines along the polygons' edges in Studio's Model with Shine on, not in the race): on the exe's path
 * the pass must shine exactly the pixels the exe's mapper drew for the same polygon. Each pixel it shines past them lies on a neighbour already
 * drawn and shined, which this shines a second time (a light seam); each it misses stays dark. Slanted quads and triangles at random, drawn by
 * the mapper itself (obj_draw_quad, obj_draw_triangle) */
static uint32_t rng = 12345u;
static int rand_in(int lo, int hi)
{
    rng = rng * 1103515245u + 12345u;
    return lo + (int)((rng >> 16) % (uint32_t)(hi - lo + 1));
}

static void test_the_exe_pass_covers_exactly_the_mappers_pixels(void)
{
    static uint8_t texels[TEX * TEX], drawn[W * H];
    uint8_t shade[256];
    for (int i = 0; i < TEX * TEX; i++) texels[i] = (uint8_t)(i % 5 == 0 ? 0xff : 100);   /* holes a transparent or shade mode skips */
    memset(shade, 7, sizeof shade);
    const FshEntry tex = { .type = FSH_TYPE_BITMAP, .width = TEX, .height = TEX, .payload = texels, .payload_size = sizeof texels };
    const QuadTarget mapper = { drawn, W, 0, 0, W, H };
    static const ObjShape SHAPES[3] = { OBJ_TRIANGLE, OBJ_QUAD, OBJ_QUAD_TRIS };
    static const MapMode MODES[3] = { MAP_OPAQUE, MAP_TRANSPARENT, MAP_SHADE };
    int extra = 0, missed = 0, shapes = 0, clipped = 0;
    for (int n = 0; n < 360; n++) {
        const ObjShape shape = SHAPES[n % 3];
        const MapMode mode = MODES[(n / 3) % 3];
        const int corners = shape == OBJ_TRIANGLE ? 3 : 4;
        int32_t screen[8], uv[8] = { 0, 0, TEX - 1, 0, TEX - 1, TEX - 1, 0, TEX - 1 };
        const int cx = rand_in(-4, W + 4), cy = rand_in(-4, H + 4);   /* some across the clip */
        for (int i = 0; i < corners; i++) {   /* a convex outline: corners round the centre in order, each at its own radius */
            const double a = (i + rand_in(0, 40) / 100.0) * 2 * 3.14159265358979 / corners, r = rand_in(7, 14);
            screen[2 * i] = cx + (int32_t)lround(r * cos(a)), screen[2 * i + 1] = cy + (int32_t)lround(r * sin(a));
        }
        if (corners == 3) uv[4] = 0;   /* (0,0) (TEX-1,0) (0,TEX-1) */
        if (corners == 4 && n % 7 == 0) screen[2] = screen[0], screen[3] = screen[1];   /* a quad drawn as a triangle: corner 1 is corner 0 */
        const EnvShine env = env_plus_one();
        static uint8_t on_ff[W * H];   /* drawn twice, over 0 and over 0xff: a pixel is the mapper's when either changed (it may write 0 or 0xff) */
        const QuadTarget mapper_ff = { on_ff, W, 0, 0, W, H };
        memset(drawn, 0, sizeof drawn), memset(on_ff, 0xff, sizeof on_ff);
        for (int pass = 0; pass < 2; pass++) {
            const QuadTarget *t = pass ? &mapper_ff : &mapper;
            switch (shape) {
            case OBJ_TRIANGLE: obj_draw_triangle(t, &tex, uv, screen, mode, shade); break;
            case OBJ_QUAD: obj_draw_quad(t, &tex, uv, screen, mode, shade); break;
            default: obj_draw_quad_tris(t, &tex, uv, screen, mode, shade); break;
            }
        }
        int32_t packed[4];
        centre(packed);
        shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, corners, shape, &tex, mode);
        int area = 0;
        for (int i = 0; i < W * H; i++) {
            const int by_mapper = drawn[i] != 0 || on_ff[i] != 0xff, by_pass = screen_px[i] != START;
            area += by_mapper, extra += by_pass && !by_mapper, missed += by_mapper && !by_pass;
        }
        shapes += area > 0;
        for (int i = 0; i < corners; i++) clipped += screen[2 * i] < 0 || screen[2 * i] >= W || screen[2 * i + 1] < 0 || screen[2 * i + 1] >= H;
    }
    CHECK(shapes > 250 && clipped > 50);   /* the cases were met: drawn, and across the clip */
    CHECK_EQ_INT(extra, 0);
    CHECK_EQ_INT(missed, 0);
}

/* soft edges: a place whose four texels agree gives the class's table at any pixel; at a paint | matte border the dither shares the pixels by the weights, and a paint | glass border only ever gives
 * a shined table */
static void test_soft_edges_share_a_border_by_weight(void)
{
    enum { CW = 8, CH = 4 };
    uint8_t map[CW * CH];
    for (int y = 0; y < CH; y++)
        for (int x = 0; x < CW; x++) map[y * CW + x] = x < 4 ? 0 : 1;   /* paint | matte (REPAINT_DRAFT_MATTE) */
    ShineClass cls = { map, CW, CH };
    int on = 0, total = 0;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) {
            CHECK_EQ_INT(shine_draw_soft_pick(&cls, 1.5f, 1.5f, x, y), 1);   /* inside the paint: always its table */
            CHECK_EQ_INT(shine_draw_soft_pick(&cls, 6.5f, 1.5f, x, y), 0);   /* inside the matte: never */
            on += shine_draw_soft_pick(&cls, 4.0f, 1.5f, x, y) == 1, total++;   /* on the border: half the weight: half the pixels of the dither's pattern */
        }
    CHECK_EQ_INT(on, total / 2);
    for (int y = 0; y < CH; y++)
        for (int x = 0; x < CW; x++) map[y * CW + x] = x < 4 ? 0 : 2;   /* paint | glass (REPAINT_DRAFT_SHINE) */
    int paint = 0, glass = 0;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) {
            const int pick = shine_draw_soft_pick(&cls, 4.0f, 1.5f, x, y);
            CHECK(pick == 1 || pick == 2);   /* never unshined: both sides are shined */
            paint += pick == 1, glass += pick == 2;
        }
    CHECK_EQ_INT(paint, 8);
    CHECK_EQ_INT(glass, 8);
}

/* soft edges on the exe's pass too (the Studio's Preview draws with it): paint left of the texture's middle, matte right; far from the border the pixels are as without soft edges, and
 * across the border the shined ones reach into the matte half by the dither */
static void test_soft_edges_on_the_exe_pass(void)
{
    const EnvShine env = env_plus_one();
    for (int y = 0; y < TEX; y++)
        for (int x = 0; x < TEX; x++) klass[y * TEX + x] = x < TEX / 2 ? REPAINT_DRAFT_PAINT : REPAINT_DRAFT_MATTE;
    const int32_t screen[8] = { 8, 8, 40, 8, 40, 40, 8, 40 }, uv[8] = { 0, 0, TEX, 0, TEX, TEX, 0, TEX };
    int32_t packed[4];
    centre(packed);
    int hard_in_matte = 0, hard_gap = 0, soft_in_matte = 0, soft_gap = 0;
    for (int soft = 0; soft < 2; soft++) {
        shine_draw_set_soft(soft);
        memset(screen_px, START, sizeof screen_px);
        shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
        for (int y = 9; y < 40; y++) {
            CHECK_EQ_INT(screen_px[y * W + 10], START + 1);   /* deep in the paint: shined */
            CHECK_EQ_INT(screen_px[y * W + 38], START);       /* deep in the matte: not */
            for (int x = 20; x <= 28; x++) {   /* the border column of the quad is 24 */
                const int shined = screen_px[y * W + x] == START + 1;
                if (x >= 24 && soft) soft_in_matte += shined;
                else if (x >= 24) hard_in_matte += shined;
                else if (soft) soft_gap += !shined;
                else hard_gap += !shined;
            }
        }
    }
    shine_draw_set_soft(0);
    CHECK_EQ_INT(hard_in_matte, 0);   /* without: the border is a straight cut */
    CHECK_EQ_INT(hard_gap, 0);
    CHECK(soft_in_matte > 0);   /* with: the shine reaches into the matte half by the dither (the paint side's gaps depend on where the mapper samples the texel, not asserted) */
    (void)soft_gap;
}

/* the rule: soft edges only from render scale 2; at 1 the picture is byte for byte the straight cut, with the setting on */
static void test_soft_edges_need_render_scale_2(void)
{
    const EnvShine env = env_plus_one();
    for (int y = 0; y < TEX; y++)
        for (int x = 0; x < TEX; x++) klass[y * TEX + x] = x < TEX / 2 ? REPAINT_DRAFT_PAINT : REPAINT_DRAFT_MATTE;
    const int32_t screen[8] = { 8, 8, 40, 8, 40, 40, 8, 40 }, uv[8] = { 0, 0, TEX, 0, TEX, TEX, 0, TEX };
    int32_t packed[4];
    centre(packed);
    static uint8_t picture[3][sizeof screen_px];   /* off; on at scale 1; on at scale 2 */
    const int soft[3] = { 0, 1, 1 }, scale[3] = { 2, 1, 2 };
    for (int i = 0; i < 3; i++) {
        shine_draw_set_soft(soft[i]);
        shine_draw_set_render_scale(scale[i]);
        memset(screen_px, START, sizeof screen_px);
        shine_draw_env_affine(&Q, &CLS, &env, screen, uv, packed, 4, OBJ_QUAD, &TEXE, MAP_OPAQUE);
        memcpy(picture[i], screen_px, sizeof screen_px);
    }
    shine_draw_set_soft(0);
    shine_draw_set_render_scale(0);
    CHECK(memcmp(picture[0], picture[1], sizeof screen_px) == 0);   /* scale 1: identical to soft off */
    CHECK(memcmp(picture[0], picture[2], sizeof screen_px) != 0);   /* scale 2: soft */
}

int main(void)
{
    test_the_envmap_shines_the_drafts_glass();
    test_the_body_class_shines_through_the_paint_table_at_the_body_gain();
    test_a_dark_sample_shades_the_paint_below_neutral();
    test_a_hard_step_is_not_dithered();
    test_the_body_shine_positions_move_paint_and_glass();
    test_a_triangle_and_the_clip();
    test_the_diagonal_is_drawn_once();
    test_a_shared_edge_between_polygons_leaves_no_gap();
    test_the_exe_path_keeps_to_the_mappers_pixels();
    test_the_columns_both_polygons_cover_are_shined_once_each_after_their_own_draw();
    test_camera_pass_is_perspective_correct();
    test_a_polygon_behind_the_eye_draws_nothing();
    test_recorded_is_the_direct_draw();
    test_the_exe_pass_covers_exactly_the_mappers_pixels();
    test_soft_edges_share_a_border_by_weight();
    test_soft_edges_on_the_exe_pass();
    test_soft_edges_need_render_scale_2();
    return TEST_REPORT();
}
