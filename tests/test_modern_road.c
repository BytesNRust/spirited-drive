/* port: EXTRAS' Modern 3D, the near road from its camera-space corners (modern_road.h), and the track drawer handing
 * it the cell instead of 00425718's subdivision (track_draw.h's draw_camera). */
#include "tests/exe_tables_install.h"
#include "game/race/mirror_scene.h"
#include "game/race/track_draw.h"
#include "viewer/modern_road.h"
#include "race/weather.h"
#include "raster/raster_record.h"
#include "test.h"

#include <stdlib.h>
#include <math.h>
#include <string.h>

enum { W = 640, H = 480, TEX = 256, UNTOUCHED = 3 };

static uint8_t screen[W * H];
static uint8_t texels[TEX * TEX];

static FshEntry texture(void)
{
    for (int v = 0; v < TEX; v++)
        for (int u = 0; u < TEX; u++) texels[v * TEX + u] = (uint8_t)(v < 0xff ? v : 0xfe);   /* a row's texel: its v */
    return (FshEntry){ { 0 }, FSH_TYPE_BITMAP, 0, TEX, TEX, { 0 }, texels, sizeof texels };
}

/* a floor 10 below the eye, x -20..20, from z `near_z` to 200; v 0 at the near edge to 255 at the far one */
static void floor_quad(const View *view, const QuadTarget *q, const FshEntry *t, int32_t near_z, int transparent)
{
    static int32_t c[4][3];
    const int32_t corners[4][3] = { { -20, -10, 200 }, { 20, -10, 200 }, { 20, -10, near_z }, { -20, -10, near_z } };
    memcpy(c, corners, sizeof c);
    const int32_t *const cam[4] = { c[0], c[1], c[2], c[3] };
    const int32_t uv[8] = { 0, 255 << 16, 255 << 16, 255 << 16, 255 << 16, 0, 0, 0 };
    modern_road_cell(q, view, t, uv, cam, transparent);
}

/* the texel drawn where the floor's middle depth (z 110) lands is the middle of the texture, as the depth says; the
 * affine mapper would take it 0.9 of the way along the screen's span (v ~232) */
static void test_perspective_correct(void)
{
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    const FshEntry t = texture();
    memset(screen, UNTOUCHED, sizeof screen);
    const QuadTarget q = { screen, W, 0, 0, W, H };
    floor_quad(&view, &q, &t, 20, 0);
    const int y = view.centre_y + (int)(10.0 * view.focal_x / 110.0);
    const int got = screen[y * W + view.centre_x];
    CHECK(abs(got - 127) <= 3);
    /* the near edge's texels at the bottom of the floor, the far edge's at its top */
    const int near_y = view.centre_y + (int)(10.0 * view.focal_x / 20.0) - 1;
    CHECK(screen[near_y * W + view.centre_x] < 8);
    const int far_y = view.centre_y + (int)(10.0 * view.focal_x / 200.0) + 1;
    CHECK(screen[far_y * W + view.centre_x] > 220);
}

/* a floor reaching behind the eye is cut at the near plane, not pushed onto it: drawn down to the screen's bottom
 * (the near plane's line is below it), nothing outside the clip box */
static void test_near_clip_and_box(void)
{
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    const FshEntry t = texture();
    memset(screen, UNTOUCHED, sizeof screen);
    const QuadTarget q = { screen, W, 100, 300, 540, 430 };   /* its top across the floor */
    floor_quad(&view, &q, &t, -50, 0);
    CHECK(screen[429 * W + W / 2] != UNTOUCHED);
    int outside = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if ((x < 100 || x >= 540 || y < 300 || y >= 430) && screen[y * W + x] != UNTOUCHED) outside++;
    CHECK_EQ_INT(outside, 0);
    /* wholly behind the near plane: nothing */
    memset(screen, UNTOUCHED, sizeof screen);
    static int32_t behind[4][3] = { { -20, -10, 5 }, { 20, -10, 5 }, { 20, -10, -40 }, { -20, -10, -40 } };
    const int32_t *const cam[4] = { behind[0], behind[1], behind[2], behind[3] };
    const int32_t uv[8] = { 0 };
    modern_road_cell(&q, &view, &t, uv, cam, 0);
    int drawn = 0;
    for (int i = 0; i < W * H; i++) drawn += screen[i] != UNTOUCHED;
    CHECK_EQ_INT(drawn, 0);
}

/* a transparent texture's 0xff texels leave the screen as it was */
static void test_transparent(void)
{
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    FshEntry t = texture();
    memset(texels, 0xff, sizeof texels);
    memset(screen, UNTOUCHED, sizeof screen);
    const QuadTarget q = { screen, W, 0, 0, W, H };
    floor_quad(&view, &q, &t, 20, 1);
    int drawn = 0;
    for (int i = 0; i < W * H; i++) drawn += screen[i] != UNTOUCHED;
    CHECK_EQ_INT(drawn, 0);
    floor_quad(&view, &q, &t, 20, 0);
    CHECK(screen[(view.centre_y + 20) * W + view.centre_x] == 0xff);
}

typedef struct {
    int camera_calls, uv_calls;
    int32_t uv[8];
    const int32_t *cam0;
} Sink;

static void on_uv(void *user, const FshEntry *t, const int32_t uv[8], const int32_t s[8])
{
    (void)t, (void)uv, (void)s;
    ((Sink *)user)->uv_calls++;
}

static void on_camera(void *user, const View *view, const FshEntry *t, const int32_t uv[8], const int32_t *const cam[4])
{
    (void)view, (void)t;
    Sink *s = user;
    s->camera_calls++;
    memcpy(s->uv, uv, sizeof s->uv);
    s->cam0 = cam[0];
}

/* with draw_camera set, a near cell goes to it whole (its uv as 004255ec's at that level), not subdivided into
 * draw_uv; without it the exe's subdivision runs */
static void test_track_draw_hands_the_cell(void)
{
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    const FshEntry t = texture();
    static int32_t c[4][3] = { { -200, -10, 400 }, { 200, -10, 400 }, { 200, -10, 20 }, { -200, -10, 20 } };
    const int32_t *const cam[4] = { c[0], c[1], c[2], c[3] };
    int32_t s[8];
    for (int i = 0; i < 4; i++) track_project_near(&(DrawContext){ .view = &view }, c[i], 10, &s[2 * i]);
    Sink sink = { 0 };
    DrawContext ctx = { &view, { 0, 0, W, H }, 0, { 0, 0, 0x1999 },
                        { &sink, on_uv, NULL, NULL, NULL, NULL, NULL, on_camera, NULL }, 10, 0 };
    track_draw_subdivided(&ctx, &t, 1, 0, 0, 0, cam, s, 10);
    CHECK_EQ_INT(sink.camera_calls, 1);
    CHECK_EQ_INT(sink.uv_calls, 0);
    CHECK(sink.cam0 == c[0]);
    /* u_level 1, cell 0: the texture's second half (cells count from the far edge), v the whole height */
    CHECK_EQ_INT(sink.uv[0], (TEX / 2) << 16);
    CHECK_EQ_INT(sink.uv[2], (TEX / 2 + TEX / 2 - 1) << 16);
    CHECK_EQ_INT(sink.uv[1], 0);
    CHECK_EQ_INT(sink.uv[5], (TEX - 1) << 16);
    ctx.sink.draw_camera = NULL;
    sink = (Sink){ 0 };
    track_draw_subdivided(&ctx, &t, 1, 0, 0, 0, cam, s, 10);
    CHECK_EQ_INT(sink.camera_calls, 0);
    CHECK(sink.uv_calls > 1);
}

/* the mirror's 00425ed4 the same: a cell whose far corners (1, 2) are behind its near plane, which the exe drops,
 * goes to draw_camera whole (to be clipped there); without it the exe's drop */
static void test_mirror_draw_hands_the_cell(void)
{
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    const FshEntry t = texture();
    static int32_t c[4][3] = { { -200, -10, 400 }, { -200, -10, 5 }, { 200, -10, 5 }, { 200, -10, 400 } };
    const int32_t *const cam[4] = { c[0], c[1], c[2], c[3] };
    int32_t s[8] = { 0 };   /* the screen points: neither path reads them for this cell */
    Sink sink = { 0 };
    DrawContext ctx = { &view, { 0, 0, W, H }, 0, { 0, 0, 0x1999 },
                        { &sink, on_uv, NULL, NULL, NULL, NULL, NULL, on_camera, NULL }, 10, 0 };
    mirror_draw_subdivided(&ctx, &t, 0, 0, 0, 0, cam, s, 10);
    CHECK_EQ_INT(sink.camera_calls, 1);
    CHECK_EQ_INT(sink.uv_calls, 0);
    CHECK(sink.cam0 == c[0]);
    CHECK_EQ_INT(sink.uv[0], 0);
    CHECK_EQ_INT(sink.uv[2], (TEX - 1) << 16);
    CHECK_EQ_INT(sink.uv[5], (TEX - 1) << 16);
    ctx.sink.draw_camera = NULL;
    sink = (Sink){ 0 };
    mirror_draw_subdivided(&ctx, &t, 0, 0, 0, 0, cam, s, 10);
    CHECK_EQ_INT(sink.camera_calls + sink.uv_calls, 0);   /* the exe: dropped */
}

/* a flat polygon from screen points (tenths of a pixel), at depth 3200 where a tenth of camera x is a tenth of a pixel */
static void flat_at(const View *view, const QuadTarget *q, uint8_t colour, const int32_t tenths[4][2])
{
    static int32_t c[4][3];
    for (int i = 0; i < 4; i++)
        c[i][0] = tenths[i][0] - 10 * view->centre_x, c[i][1] = 10 * view->centre_y - tenths[i][1], c[i][2] = 3200;
    const int32_t *const cam[4] = { c[0], c[1], c[2], c[3] };
    modern_flat(q, view, colour, cam, 4);
}

/* a T junction: one polygon's edge straight from (300, 100) to (300, 300), its neighbours' bent through (300.6, 200)
 * (a road strip of a coarser level beside a finer one). The sliver between them, under a pixel wide, is covered:
 * every polygon reaches EDGE_GROW of a pixel past its outer edges; a lone square still covers its own pixels only */
static void test_t_junction_covered(void)
{
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    CHECK_EQ_INT(view.focal_x, 320);
    const QuadTarget q = { screen, W, 0, 0, W, H };
    memset(screen, UNTOUCHED, sizeof screen);
    const int32_t left[4][2] = { { 2800, 1000 }, { 3000, 1000 }, { 3000, 3000 }, { 2800, 3000 } };
    const int32_t upper[4][2] = { { 3000, 1000 }, { 3200, 1000 }, { 3200, 2000 }, { 3006, 2000 } };
    const int32_t lower[4][2] = { { 3006, 2000 }, { 3200, 2000 }, { 3200, 3000 }, { 3000, 3000 } };
    flat_at(&view, &q, 1, left);
    flat_at(&view, &q, 2, upper);
    flat_at(&view, &q, 2, lower);
    int holes = 0;
    for (int y = 102; y < 298; y++)
        for (int x = 282; x < 318; x++) holes += screen[y * W + x] == UNTOUCHED;
    CHECK_EQ_INT(holes, 0);
    /* a square on pixel edges, 100..200 across and down: its 100 x 100 pixels, none round it */
    memset(screen, UNTOUCHED, sizeof screen);
    const int32_t square[4][2] = { { 1000, 1000 }, { 2000, 1000 }, { 2000, 2000 }, { 1000, 2000 } };
    flat_at(&view, &q, 1, square);
    int drawn = 0;
    for (int i = 0; i < W * H; i++) drawn += screen[i] != UNTOUCHED;
    CHECK_EQ_INT(drawn, 100 * 100);
}

/* port (lamp_pool_tint): a lit road cell with a warmth at each corner takes the warm tables where the interpolated warmth and the dither say. No warmth (NULL, or zero at every corner)
 * is the lit tables alone, to the pixel; the SSE four-pixel path and the scalar tail give the same pixels (a one-column clip is all tail) */
static uint8_t lit_tab[16][256], warm_tab[16][256];

static void draw_lit(const View *view, const QuadTarget *q, const FshEntry *t, const float dark[4], const float *heat)
{
    static int32_t c[4][3];
    const int32_t corners[4][3] = { { -20, -10, 200 }, { 20, -10, 200 }, { 20, -10, 20 }, { -20, -10, 20 } };
    memcpy(c, corners, sizeof c);
    const int32_t *const cam[4] = { c[0], c[1], c[2], c[3] };
    const int32_t uv[8] = { 0, 255 << 16, 255 << 16, 255 << 16, 255 << 16, 0, 0, 0 };
    modern_road_cell_lit_warm(q, view, t, uv, cam, 0, lit_tab, dark, heat != NULL ? warm_tab : NULL, heat, 0);
}

static void test_lit_warm(void)
{
    for (int l = 0; l < 16; l++)
        for (int c = 0; c < 256; c++) lit_tab[l][c] = (uint8_t)((c + l) % 200), warm_tab[l][c] = (uint8_t)((c + l + 100) % 200);
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    const FshEntry t = texture();
    static uint8_t plain[W * H], none[W * H], whole[W * H], warm_all[W * H];
    const float dark[4] = { 2.0f, 9.0f, 9.0f, 2.0f }, zero[4] = { 0, 0, 0, 0 }, one[4] = { 1, 1, 1, 1 }, ramp[4] = { 0.2f, 0.9f, 0.9f, 0.2f };
    QuadTarget q = { screen, W, 0, 0, W, H };
    memset(screen, UNTOUCHED, sizeof screen);
    draw_lit(&view, &q, &t, dark, NULL), memcpy(plain, screen, sizeof plain);
    memset(screen, UNTOUCHED, sizeof screen);
    draw_lit(&view, &q, &t, dark, zero), memcpy(none, screen, sizeof none);
    CHECK(memcmp(plain, none, sizeof plain) == 0);   /* no warmth at any corner: the lit tables alone */
    memset(screen, UNTOUCHED, sizeof screen);
    draw_lit(&view, &q, &t, dark, one), memcpy(warm_all, screen, sizeof warm_all);
    CHECK(memcmp(plain, warm_all, sizeof plain) != 0);   /* full warmth: the warm tables */
    int taken = 0;
    for (int i = 0; i < W * H; i++) taken += plain[i] != UNTOUCHED && warm_all[i] != plain[i];
    CHECK(taken > 1000);
    memset(screen, UNTOUCHED, sizeof screen);
    draw_lit(&view, &q, &t, dark, ramp), memcpy(whole, screen, sizeof whole);
    int lit_px = 0, warm_px = 0;   /* a ramp takes some pixels from each */
    for (int i = 0; i < W * H; i++) {
        if (whole[i] == UNTOUCHED) continue;
        lit_px += whole[i] == plain[i], warm_px += whole[i] == warm_all[i];
    }
    CHECK(lit_px > 1000 && warm_px > 1000);
    /* the four-pixel path against the scalar tail: every column drawn alone (a span of one pixel is all tail) */
    memset(screen, UNTOUCHED, sizeof screen);
    for (int x = 0; x < W; x++) {
        q.clip_left = x, q.clip_right = x + 1;
        draw_lit(&view, &q, &t, dark, ramp);
    }
    CHECK(memcmp(screen, whole, sizeof whole) == 0);
}

/* port (`lamp`, steps): with steps the pool grades in even steps, no dither: a cell of one warmth s / steps is the step s block drawn whole (what the full dither of that block gives), a ramp takes
 * each pixel from the lit tables or one of the blocks and the four-pixel path and the scalar tail agree */
static uint8_t step_tab[3][16][256];

static void draw_steps(const View *view, const QuadTarget *q, const FshEntry *t, const float dark[4], const uint8_t (*warm)[256], const float heat[4], int steps)
{
    static int32_t c[4][3];
    const int32_t corners[4][3] = { { -20, -10, 200 }, { 20, -10, 200 }, { 20, -10, 20 }, { -20, -10, 20 } };
    memcpy(c, corners, sizeof c);
    const int32_t *const cam[4] = { c[0], c[1], c[2], c[3] };
    const int32_t uv[8] = { 0, 255 << 16, 255 << 16, 255 << 16, 255 << 16, 0, 0, 0 };
    modern_road_cell_lit_warm(q, view, t, uv, cam, 0, lit_tab, dark, warm, heat, steps);
}

static void test_lit_steps(void)
{
    for (int l = 0; l < 16; l++)
        for (int c = 0; c < 256; c++) {
            lit_tab[l][c] = (uint8_t)((c + l) % 200);
            for (int s = 0; s < 3; s++) step_tab[s][l][c] = (uint8_t)((c + l + 40 * (s + 1)) % 200);
        }
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    const FshEntry t = texture();
    static uint8_t lit_only[W * H], blocks[3][W * H], ramp_px[W * H], scalar[W * H];
    const float dark[4] = { 2.0f, 9.0f, 9.0f, 2.0f }, ramp[4] = { 0.1f, 0.95f, 0.95f, 0.1f };
    QuadTarget q = { screen, W, 0, 0, W, H };
    memset(screen, UNTOUCHED, sizeof screen);
    draw_lit(&view, &q, &t, dark, NULL), memcpy(lit_only, screen, sizeof lit_only);
    for (int s = 0; s < 3; s++) {   /* a uniform warmth s / 3 is block s whole */
        const float h = (float)(s + 1) / 3.0f, uniform[4] = { h, h, h, h }, full[4] = { 1, 1, 1, 1 };
        memset(screen, UNTOUCHED, sizeof screen);
        draw_steps(&view, &q, &t, dark, step_tab[0], uniform, 3), memcpy(blocks[s], screen, sizeof blocks[s]);
        static uint8_t ref[W * H];
        memset(screen, UNTOUCHED, sizeof screen);
        draw_steps(&view, &q, &t, dark, step_tab[s], full, 0), memcpy(ref, screen, sizeof ref);
        CHECK(memcmp(blocks[s], ref, sizeof ref) == 0);
    }
    memset(screen, UNTOUCHED, sizeof screen);
    draw_steps(&view, &q, &t, dark, step_tab[0], ramp, 3), memcpy(ramp_px, screen, sizeof ramp_px);
    int seen[4] = { 0, 0, 0, 0 }, stray = 0;   /* every pixel is the lit tables' or a block's; all four are in use on the ramp */
    for (int i = 0; i < W * H; i++) {
        if (ramp_px[i] == UNTOUCHED) continue;
        const int is_lit = ramp_px[i] == lit_only[i];
        int hit = is_lit;
        seen[0] += is_lit;
        for (int s = 0; s < 3; s++) seen[s + 1] += ramp_px[i] == blocks[s][i], hit |= ramp_px[i] == blocks[s][i];
        stray += !hit;
    }
    CHECK_EQ_INT(stray, 0);
    CHECK(seen[0] > 100 && seen[1] > 100 && seen[2] > 100 && seen[3] > 100);
    memset(screen, UNTOUCHED, sizeof screen);
    for (int x = 0; x < W; x++) {
        q.clip_left = x, q.clip_right = x + 1;
        draw_steps(&view, &q, &t, dark, step_tab[0], ramp, 3);
    }
    memcpy(scalar, screen, sizeof scalar);
    CHECK(memcmp(scalar, ramp_px, sizeof scalar) == 0);
}

/* a darkness out of the int range (an extrapolated pixel of a polygon that reaches behind the camera: lz * r with r = 1 / IZ_MIN) is level 0 on every path: the four-pixel path (the
 * truncating convert gives the lowest int) and the scalar tail (it was a float to int overflow, undefined; UBSan: "3.38e9 is outside the range of type int") */
static void test_lit_darkness_out_of_range(void)
{
    for (int l = 0; l < 16; l++)
        for (int c = 0; c < 256; c++) lit_tab[l][c] = (uint8_t)((c + l) % 200);
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    const FshEntry t = texture();
    static uint8_t level0[W * H], vector[W * H], tail[W * H];
    const float zero[4] = { 0, 0, 0, 0 }, huge[4] = { 3.38e9f, 3.38e9f, 3.38e9f, 3.38e9f }, nan[4] = { NAN, NAN, NAN, NAN };
    QuadTarget q = { screen, W, 0, 0, W, H };
    memset(screen, UNTOUCHED, sizeof screen);
    draw_lit(&view, &q, &t, zero, NULL), memcpy(level0, screen, sizeof level0);
    memset(screen, UNTOUCHED, sizeof screen);
    draw_lit(&view, &q, &t, huge, NULL), memcpy(vector, screen, sizeof vector);
    CHECK(memcmp(level0, vector, sizeof level0) == 0);
    memset(screen, UNTOUCHED, sizeof screen);
    for (int x = 0; x < W; x++) {   /* every column alone: all scalar tail */
        q.clip_left = x, q.clip_right = x + 1;
        draw_lit(&view, &q, &t, huge, NULL);
    }
    memcpy(tail, screen, sizeof tail);
    CHECK(memcmp(level0, tail, sizeof level0) == 0);
    q.clip_left = 0, q.clip_right = W;
    memset(screen, UNTOUCHED, sizeof screen);
    for (int x = 0; x < W; x++) {
        q.clip_left = x, q.clip_right = x + 1;
        draw_lit(&view, &q, &t, nan, NULL);
    }
    CHECK(memcmp(level0, screen, sizeof level0) == 0);
}

/* the heat a pixel takes stays within its polygon's corners: a sliver under half a pixel tall, a polygon of TR4's road seen nearly edge on (its screen corners as the race
 * drew them, 640 left and 160 up), reaches a pixel past its edges (EDGE_GROW) where the interpolated heat ran to -54 and, with 1 / z extrapolated past 0 there (r = 1 / IZ_MIN), to
 * 3.8e6 (long_TR4, UBSan: "-4.64e9 is outside the range of type int" in warm_pick); its corners' 0.31 .. 0.58 at three steps are blocks 1 and 2 alone */
enum { MARK_LIT = 10, MARK_STEP = 20 };
static uint8_t mark_warm[3][16][256];

static int sliver_strays(const View *view, QuadTarget *q, const float heat[4], int allowed_lo, int allowed_hi, int *drawn)
{
    static const float screen_at[4][3] = { { 957.539185f, 447.177307f, 19910 }, { 962.104187f, 447.54364f, 19941 },
                                           { 961.511414f, 447.494659f, 19809 }, { 956.960999f, 447.125793f, 19778 } };
    static int32_t c[4][3];
    for (int i = 0; i < 4; i++) {   /* the corners back through this view's projection */
        const float z = screen_at[i][2], f = (float)view->focal_x;
        c[i][0] = (int32_t)lroundf((screen_at[i][0] - 640 - (float)view->centre_x) * z / f);
        c[i][1] = (int32_t)lroundf(((float)view->centre_y - (screen_at[i][1] - 160)) * z / f);
        c[i][2] = (int32_t)z;
    }
    const int32_t *const cam[4] = { c[0], c[1], c[2], c[3] };
    const int32_t uv[8] = { 0, 255 << 16, 255 << 16, 255 << 16, 255 << 16, 0, 0, 0 };
    const float dark[4] = { 0, 0, 0, 0 };
    const FshEntry t = texture();
    memset(screen, UNTOUCHED, sizeof screen);
    modern_road_cell_lit_warm(q, view, &t, uv, cam, 0, lit_tab, dark, mark_warm[0], heat, 3);
    int strays = 0;
    *drawn = 0;
    for (int i = 0; i < W * H; i++) {
        if (screen[i] == UNTOUCHED) continue;
        const int step = screen[i] == MARK_LIT ? 0 : screen[i] - MARK_STEP;
        *drawn += 1, strays += step < allowed_lo || step > allowed_hi;
    }
    return strays;
}

static void test_lit_heat_in_range(void)
{
    for (int l = 0; l < 16; l++)
        for (int c = 0; c < 256; c++) {
            lit_tab[l][c] = MARK_LIT;
            for (int s = 0; s < 3; s++) mark_warm[s][l][c] = (uint8_t)(MARK_STEP + 1 + s);
        }
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    QuadTarget q = { screen, W, 0, 0, W, H };
    const float pool[4] = { 0.575373828f, 0.578117669f, 0.312782824f, 0.315129966f };
    int drawn = 0;
    CHECK_EQ_INT(sliver_strays(&view, &q, pool, 1, 2, &drawn), 0);
    CHECK(drawn > 0);
    /* the scalar tail alone (every column on its own) the same */
    int tail_strays = 0, tail_drawn = 0;
    for (int x = 0; x < W; x++) {
        int d = 0;
        q.clip_left = x, q.clip_right = x + 1;
        tail_strays += sliver_strays(&view, &q, pool, 1, 2, &d), tail_drawn += d;
    }
    CHECK_EQ_INT(tail_strays, 0);
    CHECK_EQ_INT(tail_drawn, drawn);
    q.clip_left = 0, q.clip_right = W;
    /* a heat out of the int range at the corners is the last step, a NaN the lit tables: no float to int overflow in warm_pick */
    const float huge[4] = { 3.38e9f, 3.38e9f, 3.38e9f, 3.38e9f }, nan[4] = { NAN, NAN, NAN, NAN };
    CHECK_EQ_INT(sliver_strays(&view, &q, huge, 3, 3, &drawn), 0);
    CHECK(drawn > 0);
    CHECK_EQ_INT(sliver_strays(&view, &q, nan, 0, 0, &drawn), 0);
    CHECK(drawn > 0);
}

/* port (`lamp`): the tables with a colour added brighten toward it and never darken what the plain tables give; a zero add is the plain tables */
static void test_light_tables_add(void)
{
    uint8_t palette[768];
    for (int i = 0; i < 256; i++) palette[3 * i] = (uint8_t)i, palette[3 * i + 1] = (uint8_t)(i / 2), palette[3 * i + 2] = (uint8_t)(i / 4);
    static uint8_t plain[MODERN_FOG_LEVELS][256], zero[MODERN_FOG_LEVELS][256], red[MODERN_FOG_LEVELS][256];
    const float tint[3] = { 0.6f, 0.6f, 0.7f }, none[3] = { 0, 0, 0 }, add[3] = { 60, 0, 0 };
    modern_light_tables(palette, tint, plain);
    modern_light_tables_add(palette, tint, none, zero);
    modern_light_tables_add(palette, tint, add, red);
    CHECK(memcmp(plain, zero, sizeof plain) == 0);
    int brighter = 0, darker = 0;
    for (int l = 0; l < MODERN_FOG_LEVELS; l++)
        for (int c = 0; c < 0xfe; c++) {
            const int a = plain[l][c], b = red[l][c];
            const int sa = palette[3 * a] + palette[3 * a + 1] + palette[3 * a + 2], sb = palette[3 * b] + palette[3 * b + 1] + palette[3 * b + 2];
            brighter += sb > sa, darker += sb < sa;
        }
    CHECK(brighter > 0 && darker == 0);
    CHECK(red[0][0xfe] == 0xfe && red[0][0xff] == 0xff);   /* the shadow and see-through marks stay */
}

/* i193: a tunnel lamp's warm light, a little of it, on a grey texel: the plain nearest colour is a mauve (its red over green and blue, no yellow: the light's hue turned), the
 * hue-keeping tables take the grey; a warm entry still wins where it is near */
static void test_lamp_tables_keep_the_hue(void)
{
    enum { GREY = 10, MAUVE = 11, BASE = 12, AMBER = 13 };
    uint8_t palette[768];
    memset(palette, 0, sizeof palette);
    const uint8_t grey[3] = { 118, 118, 118 }, mauve[3] = { 136, 112, 118 }, base[3] = { 100, 100, 100 }, amber[3] = { 175, 150, 105 };
    memcpy(palette + 3 * GREY, grey, 3), memcpy(palette + 3 * MAUVE, mauve, 3), memcpy(palette + 3 * BASE, base, 3), memcpy(palette + 3 * AMBER, amber, 3);
    static uint8_t plain[MODERN_FOG_LEVELS][256], hue[MODERN_FOG_LEVELS][256], tunnel[MODERN_FOG_LEVELS][256];
    const float one[3] = { 1, 1, 1 }, warm[3] = { 30, 20, 8 }, strong[3] = { 75, 50, 5 };   /* the base plus warm: (130, 120, 108); plus strong: (175, 150, 105) */
    modern_light_tables_add(palette, one, warm, plain);
    CHECK_EQ_INT(plain[0][BASE], MAUVE);   /* the RGB distance: 200 against the grey's 248 */
    modern_light_tables_add_hue(palette, one, warm, hue);
    CHECK_EQ_INT(hue[0][BASE], GREY);
    modern_tunnel_tables_add_hue(palette, one, one, 0.0f, warm, tunnel);
    CHECK_EQ_INT(tunnel[0][BASE], GREY);
    modern_light_tables_add_hue(palette, one, strong, hue);
    CHECK_EQ_INT(hue[0][BASE], AMBER);   /* a warm entry of the light's own order is taken */
    CHECK(hue[0][0xfe] == 0xfe && hue[0][0xff] == 0xff);
}

/* port (perf): the exponential fog's curve is read from a table; the depth it gives is the curve's to a hundredth of a fog level, so the level of any pixel is at most one off */
static void test_fog_curve_table_is_within_a_level(void)
{
    WeatherFogShape shapes[3];
    weather_fog_shape(WEATHER_FOG, 0, 1, &shapes[0]);
    shapes[1] = (WeatherFogShape){ 250, 6000, 2600, 0.90f };
    shapes[2] = (WeatherFogShape){ 150, 3000, 1500, 0.95f };
    for (int k = 0; k < 3; k++) {
        const WeatherFogShape sh = shapes[k];
        CHECK(sh.exp > 0);
        ModernStyle st = { 0, NULL, (float)sh.start, (float)sh.end, sh.exp, sh.cap };
        modern_road_set_style(&st);
        double worst = 0;
        for (float z = (float)sh.start - 200.0f; z < (float)sh.end * 3.0f; z += 0.37f) {
            const float want = z <= st.fog_start ? z : st.fog_start + st.fog_cap * (1.0f - expf(-(z - st.fog_start) / st.fog_exp)) * (st.fog_end - st.fog_start);
            const double err = fabs((double)modern_road_fog_depth(z) - (double)want) / (st.fog_end - st.fog_start) * (MODERN_FOG_LEVELS - 1);   /* in fog levels */
            if (err > worst) worst = err;
        }
        CHECK(worst < 0.01);
        /* and the levels the drawing takes, four at a time, are the exact curve's within one, differing on a few in a thousand at most */
        int far = 0, off = 0, all = 0;
        for (int y = 0; y < 4; y++)
            for (float z = (float)sh.start - 300.0f; z < (float)sh.end * 2.0f; z += 1.13f) {
                const float zz[4] = { z, z + 0.3f, z + 0.6f, z + 0.9f };
                int l[4];
                modern_road_fog_levels(zz, 8 + y, y, l);
                for (int j = 0; j < 4; j++, all++) {
                    const float d = zz[j] <= st.fog_start ? zz[j] : st.fog_start + st.fog_cap * (1.0f - expf(-(zz[j] - st.fog_start) / st.fog_exp)) * (st.fog_end - st.fog_start);
                    static const float B[4][4] = { { 0.5f / 16, 8.5f / 16, 2.5f / 16, 10.5f / 16 }, { 12.5f / 16, 4.5f / 16, 14.5f / 16, 6.5f / 16 },
                                                   { 3.5f / 16, 11.5f / 16, 1.5f / 16, 9.5f / 16 }, { 15.5f / 16, 7.5f / 16, 13.5f / 16, 5.5f / 16 } };
                    const float t = fminf(fmaxf((d - st.fog_start) / (st.fog_end - st.fog_start), -1), 2);
                    int want = (int)floorf(t * (MODERN_FOG_LEVELS - 1) + B[y & 3][(8 + y + j) & 3]);
                    want = want < 0 ? 0 : want >= MODERN_FOG_LEVELS ? MODERN_FOG_LEVELS - 1 : want;
                    if (l[j] != want) off++;
                    if (abs(l[j] - want) > 1) far++;
                }
            }
        CHECK_EQ_INT(far, 0);
        CHECK(off * 1000 < all);
        CHECK(modern_road_fog_depth(st.fog_start - 5.0f) == st.fog_start - 5.0f);   /* before the fog: the depth itself */
        CHECK(isnan(modern_road_fog_depth(NAN)));
        CHECK(modern_road_fog_depth(1e30f) <= st.fog_start + st.fog_cap * (st.fog_end - st.fog_start) + 0.001f);
    }
    modern_road_set_style(NULL);
}

/* the new light: its tables are at full light (gray 1), where the plain tunnel tables keep the first level as the texture; a colour of its own must show there too */
static void test_hue_tables_take_the_colour_at_full_light(void)
{
    enum { ORANGE = 10, DIM_BLUE = 11 };
    uint8_t palette[768];
    memset(palette, 0, sizeof palette);
    const uint8_t orange[3] = { 160, 90, 40 }, dim_blue[3] = { 30, 25, 40 };
    memcpy(palette + 3 * ORANGE, orange, 3), memcpy(palette + 3 * DIM_BLUE, dim_blue, 3);
    static uint8_t hue[MODERN_FOG_LEVELS][256], white[MODERN_FOG_LEVELS][256];
    const float full[3] = { 1, 1, 1 }, blue[3] = { 0.17f, 0.25f, 1.0f };
    modern_tunnel_tables_hue(palette, full, blue, full, hue);
    CHECK_EQ_INT(hue[0][ORANGE], DIM_BLUE);
    modern_tunnel_tables_hue(palette, full, full, full, white);
    CHECK_EQ_INT(white[0][ORANGE], ORANGE);   /* white light keeps the texture as it is */
}

/* the new light: the picture is shown through the hour's tint, so the nearest colour is the one nearest as shown. A dusk tunnel's warm light asks the art's palette for a violet grey (the tint's hue taken back);
 * by the art's own distance a teal is nearest, and it showed as teal patches on the asphalt */
static void test_hue_tables_match_as_shown(void)
{
    enum { GREY = 10, TEAL = 11, WARM = 12 };
    uint8_t palette[768];
    memset(palette, 0, sizeof palette);
    const uint8_t grey[3] = { 60, 60, 60 }, teal[3] = { 28, 44, 60 }, warm[3] = { 46, 40, 46 };
    memcpy(palette + 3 * GREY, grey, 3), memcpy(palette + 3 * TEAL, teal, 3), memcpy(palette + 3 * WARM, warm, 3);
    static uint8_t dusk[MODERN_FOG_LEVELS][256], day[MODERN_FOG_LEVELS][256];
    const float full[3] = { 1, 1, 1 }, cast[3] = { 0.667f, 0.667f, 1.0f }, shown[3] = { 0.97f, 0.66f, 0.38f };   /* wanted: (40, 40, 60), shown as (39, 26, 23) */
    modern_tunnel_tables_hue(palette, full, cast, shown, dusk);
    CHECK_EQ_INT(dusk[0][GREY], WARM);   /* shown (45, 26, 17); the teal is shown (27, 29, 23) */
    modern_tunnel_tables_hue(palette, full, full, shown, day);
    CHECK_EQ_INT(day[0][GREY], GREY);
    CHECK(dusk[0][0xfe] == 0xfe && dusk[0][0xff] == 0xff);
}

/* of two colours as far from the wanted one, the one turned to green loses: on grey asphalt it is the one the eye picks out */
static void test_hue_tables_avoid_a_turn_to_green(void)
{
    enum { GREY = 10, TEAL = 11, WARM = 12 };
    uint8_t palette[768];
    memset(palette, 0, sizeof palette);
    const uint8_t grey[3] = { 100, 100, 100 }, teal[3] = { 44, 50, 50 }, warm[3] = { 56, 50, 46 };
    memcpy(palette + 3 * GREY, grey, 3), memcpy(palette + 3 * TEAL, teal, 3), memcpy(palette + 3 * WARM, warm, 3);
    static uint8_t got[MODERN_FOG_LEVELS][256];
    const float half[3] = { 0.5f, 0.5f, 0.5f }, white[3] = { 1, 1, 1 };
    modern_tunnel_tables_hue(palette, half, white, white, got);   /* wanted: (50, 50, 50) */
    CHECK_EQ_INT(got[0][GREY], WARM);
}

/* City 3's tunnel at night, node 340: the tyre marks of the amber road want a dark brown and showed as olive grey patches; of the screen's own two nearest, the brown is the amber's */
static void test_hue_tables_keep_a_dark_mark_in_the_amber(void)
{
    enum { MARK = 10, OLIVE = 11, BROWN = 12 };
    uint8_t palette[768];
    memset(palette, 0, sizeof palette);
    const uint8_t mark[3] = { 48, 48, 48 }, olive[3] = { 97, 77, 32 }, brown[3] = { 81, 52, 28 };
    memcpy(palette + 3 * MARK, mark, 3), memcpy(palette + 3 * OLIVE, olive, 3), memcpy(palette + 3 * BROWN, brown, 3);
    static uint8_t got[MODERN_FOG_LEVELS][256];
    const float light[3] = { 2.2059f, 2.2059f, 2.2059f }, amber[3] = { 1.0f, 0.6667f, 0.25f }, night[3] = { 0.40f, 0.44f, 0.52f };
    modern_tunnel_tables_hue(palette, light, amber, night, got);   /* wanted, as shown: (42, 31, 14); the olive is (39, 34, 17), the brown (32, 23, 15) */
    CHECK_EQ_INT(got[0][MARK], BROWN);
}

/* the new light on the open road: a dark asphalt grey had a violet of the car's own colours nearest (Alpine 3, Coastal 3: patches of it on the road); matched as shown the grey farther off is taken. Every
 * plain table does it while it is asked for, and none once it is not: the old light's are as they were */
static void test_plain_tables_as_shown(void)
{
    enum { ROAD = 10, VIOLET = 11, GREY = 12 };
    uint8_t palette[768];
    memset(palette, 0, sizeof palette);
    const uint8_t road[3] = { 134, 134, 134 }, violet[3] = { 56, 55, 76 }, grey[3] = { 81, 81, 81 };
    memcpy(palette + 3 * ROAD, road, 3), memcpy(palette + 3 * VIOLET, violet, 3), memcpy(palette + 3 * GREY, grey, 3);
    static uint8_t got[MODERN_FOG_LEVELS][256], tunnel[MODERN_FOG_LEVELS][256];
    const float half[3] = { 0.5f, 0.5f, 0.5f }, white[3] = { 1, 1, 1 }, dawn[3] = { 1.0f, 0.85f, 0.8f };   /* wanted: (67, 67, 67) */
    modern_light_tables(palette, half, got);
    CHECK_EQ_INT(got[0][ROAD], VIOLET);
    CHECK(modern_tables_as_shown(white));
    CHECK(!modern_tables_as_shown(white));   /* the same: the tables made with it stand */
    modern_light_tables(palette, half, got), modern_tunnel_tables(palette, half, white, 0.0f, tunnel);
    CHECK_EQ_INT(got[0][ROAD], GREY);
    CHECK_EQ_INT(tunnel[0][ROAD], GREY);
    CHECK(modern_tables_as_shown(dawn));
    CHECK(modern_tables_as_shown(NULL));
    CHECK(!modern_tables_as_shown(NULL));
    modern_light_tables(palette, half, got), modern_tunnel_tables(palette, half, white, 0.0f, tunnel);
    CHECK_EQ_INT(got[0][ROAD], VIOLET);
    CHECK_EQ_INT(tunnel[0][ROAD], VIOLET);
}

/* Coastal 2 by day (node 1073): a dark tyre mark wants (27, 24, 24) and the palette has no such grey: the nearest was a teal, then a brown, then a plum nearly black. The road's own grey is taken, lighter as it is */
static void test_plain_tables_keep_a_dark_mark_grey(void)
{
    enum { MARK = 10, TEAL = 11, BROWN = 12, PLUM = 13 };
    uint8_t palette[768];
    memset(palette, 0, sizeof palette);
    const uint8_t colours[4][3] = { { 40, 36, 36 }, { 24, 28, 32 }, { 40, 32, 28 }, { 16, 12, 16 } };
    memcpy(palette + 3 * MARK, colours, sizeof colours);
    static uint8_t got[MODERN_FOG_LEVELS][256];
    const float tint[3] = { 0.665f, 0.667f, 0.667f }, white[3] = { 1, 1, 1 };
    modern_light_tables(palette, tint, got);
    CHECK_EQ_INT(got[0][MARK], TEAL);
    modern_tables_as_shown(white);
    modern_light_tables(palette, tint, got);
    CHECK_EQ_INT(got[0][MARK], MARK);
    modern_tables_as_shown(NULL);
}

/* port (engine 2, a tunnel mouth's asphalt): a cell drawn over another by a weight at each corner keeps that share of its pixels, scattered with no pattern (the generated sky's blue noise); weight 0 leaves what was there, weight 1 is the whole
 * cell, and a replayed (recorded) cell is the same picture */
static int mixed_px(const View *view, const QuadTarget *q, const FshEntry *t, const float mix[4], int y0, int y1)
{
    static int32_t c[4][3];
    const int32_t corners[4][3] = { { -20, -10, 200 }, { 20, -10, 200 }, { 20, -10, 20 }, { -20, -10, 20 } };
    memcpy(c, corners, sizeof c);
    const int32_t *const cam[4] = { c[0], c[1], c[2], c[3] };
    const int32_t uv[8] = { 0, 255 << 16, 255 << 16, 255 << 16, 255 << 16, 0, 0, 0 };
    const float dark[4] = { 2.0f, 9.0f, 9.0f, 2.0f };
    memset(screen, UNTOUCHED, sizeof screen);
    modern_road_cell_lit_mix(q, view, t, uv, cam, 0, lit_tab, dark, NULL, NULL, 0, mix);
    int n = 0;
    for (int i = y0 * W; i < y1 * W; i++) n += screen[i] != UNTOUCHED;
    return n;
}

static void test_lit_mix(void)
{
    for (int l = 0; l < 16; l++)
        for (int c = 0; c < 256; c++) lit_tab[l][c] = (uint8_t)(10 + (c + l) % 200);
    static View view;
    view_init(&view, 0, 0, W, H, 90, 90);
    const FshEntry t = texture();
    const float dark[4] = { 2.0f, 9.0f, 9.0f, 2.0f }, zero[4] = { 0, 0, 0, 0 }, one[4] = { 1, 1, 1, 1 }, half[4] = { 0.5f, 0.5f, 0.5f, 0.5f }, ramp[4] = { 0, 0, 0.5f, 0.5f };
    const QuadTarget q = { screen, W, 0, 0, W, H };
    static uint8_t whole[W * H], direct[W * H];
    memset(screen, UNTOUCHED, sizeof screen);
    draw_lit(&view, &q, &t, dark, NULL), memcpy(whole, screen, sizeof whole);
    int all = 0;
    for (int i = 0; i < W * H; i++) all += whole[i] != UNTOUCHED;
    CHECK(all > 10000);
    CHECK_EQ_INT(mixed_px(&view, &q, &t, zero, 0, H), 0);
    CHECK_EQ_INT(mixed_px(&view, &q, &t, one, 0, H), all);
    CHECK(memcmp(screen, whole, sizeof whole) == 0);
    const int n = mixed_px(&view, &q, &t, half, 0, H);
    CHECK(n > all * 48 / 100 && n < all * 52 / 100);
    int inside = 0, alone = 0, repeated = 0;   /* no chequer: few pixels differ from all four beside them (an ordered dither at a half: every one), and the pattern is not the one four pixels along */
    for (int y = 1; y < H - 1; y++)
        for (int x = 1; x < W - 5; x++) {
            const int i = y * W + x;
            if (whole[i] == UNTOUCHED || whole[i - 1] == UNTOUCHED || whole[i + 4] == UNTOUCHED || whole[i - W] == UNTOUCHED || whole[i + W] == UNTOUCHED) continue;
            const int on = screen[i] != UNTOUCHED;
            inside++;
            alone += on != (screen[i - 1] != UNTOUCHED) && on != (screen[i + 1] != UNTOUCHED) && on != (screen[i - W] != UNTOUCHED) && on != (screen[i + W] != UNTOUCHED);
            repeated += on == (screen[i + 4] != UNTOUCHED);
        }
    CHECK(inside > 10000 && alone * 100 < inside * 40);
    CHECK(repeated * 100 < inside * 70);
    int other = 0;   /* and the ones it keeps are the whole cell's own */
    for (int i = 0; i < W * H; i++) other += screen[i] != UNTOUCHED && screen[i] != whole[i];
    CHECK_EQ_INT(other, 0);
    /* a ramp: none at the far edge (the top rows), about half at the near one */
    mixed_px(&view, &q, &t, ramp, 0, H);
    int top = -1, bottom = 0, far_kept = 0, far_all = 0, near_kept = 0, near_all = 0;
    for (int i = 0; i < W * H; i++)
        if (whole[i] != UNTOUCHED) bottom = i / W;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (whole[y * W + x] == UNTOUCHED) continue;
            if (top < 0) top = y;
            if (y < top + 3) far_all++, far_kept += screen[y * W + x] != UNTOUCHED;
            if (y > bottom - 12) near_all++, near_kept += screen[y * W + x] != UNTOUCHED;
        }
    CHECK(far_all > 0 && far_kept * 10 < far_all);
    CHECK(near_all > 0 && near_kept * 100 > near_all * 38 && near_kept * 100 < near_all * 55);
    /* recorded and replayed */
    memcpy(direct, screen, sizeof direct);
    struct RasterRecorder *const rec = calloc(1, sizeof *rec);
    CHECK(rec != NULL);
    if (rec == NULL) return;
    raster_record_begin(rec, screen);
    mixed_px(&view, &q, &t, ramp, 0, H);
    CHECK(rec->count == 1);
    raster_active = NULL;   /* as raster_record_end, which would also draw it: the bands here are the test's own */
    raster_record_replay(rec, 0, H / 2), raster_record_replay(rec, H / 2, H);
    CHECK(memcmp(screen, direct, sizeof direct) == 0);
    free(rec);
}

int main(void)
{
    exe_tables_for_test();
    test_lit_mix();
    test_fog_curve_table_is_within_a_level();
    test_light_tables_add();
    test_lamp_tables_keep_the_hue();
    test_hue_tables_take_the_colour_at_full_light();
    test_hue_tables_match_as_shown();
    test_hue_tables_avoid_a_turn_to_green();
    test_hue_tables_keep_a_dark_mark_in_the_amber();
    test_plain_tables_as_shown();
    test_plain_tables_keep_a_dark_mark_grey();
    test_lit_warm();
    test_lit_steps();
    test_lit_darkness_out_of_range();
    test_lit_heat_in_range();
    test_t_junction_covered();
    test_perspective_correct();
    test_near_clip_and_box();
    test_transparent();
    test_track_draw_hands_the_cell();
    test_mirror_draw_hands_the_cell();
    return TEST_REPORT();
}
