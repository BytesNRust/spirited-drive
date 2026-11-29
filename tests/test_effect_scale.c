/* The skid marks' strokes and the tyres' puffs keep their share of the picture
 * at every render scale. No game data. The draw functions only: that the viewer
 * hands them its render scale is not tested here. */
#include "game/gfx/quad.h"
#include "game/race/puffs.h"
#include "game/race/skid_marks.h"
#include "game/race/view.h"

#include <stdio.h>
#include <string.h>

enum { BASE_W = 320, BASE_H = 200, MOST_SCALE = 3, FOV = 96, SHADED = 7, CAMERA_SHIFT_TEST = 9, SIDE_PART = 8,
       DROP = 100, NEWEST = 5, SCREEN_WORDS = 27, SHAPE_SIDE = 8 };

static uint8_t pixels[BASE_W * MOST_SCALE * BASE_H * MOST_SCALE];
static int failures;

static void check(int ok, const char *what, int scale, int got, int want)
{
    if (ok) return;
    printf("FAIL %s at scale %d: %d, want %d\n", what, scale, got, want);
    failures++;
}

static QuadTarget surface(int scale)
{
    memset(pixels, 0, sizeof pixels);
    return (QuadTarget){ pixels, BASE_W * scale, 0, 0, BASE_W * scale - 1, BASE_H * scale - 1 };
}

static int drawn_in_row(const QuadTarget *t, int y)
{
    int n = 0;
    for (int x = 0; x <= t->clip_right; x++) n += t->pixels[y * t->pitch + x] != 0;
    return n;
}

/* A front tyre pair's two newest marks, running away from the camera at `depth`:
 * the pixels of both strokes across the row half way along them. */
static int stroke_pixels(int scale, int32_t depth)
{
    static View view;
    static SkidMarks marks;
    static uint8_t remap[256];
    memset(remap, SHADED, sizeof remap);
    view_init(&view, 0, 0, BASE_W * scale, BASE_H * scale, FOV, FOV);
    const int32_t at[3] = { 0, 0, 0 }, matrix[9] = { 0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x10000 };
    const ModelView mv = { &view, at, matrix, 0, 0 };
    const QuadTarget target = surface(scale);
    const SkidView v = { &target, remap, &mv, 1, 0, scale };
    const SkidRing ring = { 0, 0xfff, 0x100 };
    memset(&marks, 0, sizeof marks);
    skid_reset(&marks);
    for (int k = 0; k < 2; k++) {
        int32_t *mark = marks.marks[NEWEST - k];
        const int32_t z = depth - k * (depth / 5);
        mark[SKID_NODE] = 0;
        mark[SKID_FRONT_ON] = 1;
        mark[SKID_FRONT] = z / SIDE_PART, mark[SKID_FRONT + 3] = -(z / SIDE_PART);
        mark[SKID_POINT + 1] = -(DROP << CAMERA_SHIFT_TEST);
        mark[SKID_POINT + 2] = z << CAMERA_SHIFT_TEST;
    }
    skid_draw(&v, &ring, &marks, NEWEST, 0, 0, 0, NULL, NULL);
    const int32_t y = (marks.marks[NEWEST][SCREEN_WORDS + 1] + marks.marks[NEWEST - 1][SCREEN_WORDS + 1]) / 2;
    if (y < 0 || y >= BASE_H * scale) return -1;
    return drawn_in_row(&target, y);
}

static void check_strokes(const char *what, int32_t depth)
{
    const int one = stroke_pixels(1, depth);
    check(one > 0, what, 1, one, 1);
    for (int scale = 2; scale <= MOST_SCALE; scale++) {
        /* each of the two strokes covers its width and one: the rasterizer takes both edges */
        const int got = stroke_pixels(scale, depth), want = (one - 2) * scale + 2;
        check(got == want, what, scale, got, want);
    }
}

typedef void (*Puff)(const PuffView *v, int32_t x, int32_t y, int32_t size);

static int32_t first_shape(void *ctx, int32_t n)
{
    (void)ctx, (void)n;
    return 0;
}

/* One puff of an 8 x 8 shape: the pixels across its middle row. */
static int puff_pixels(Puff puff, int scale, int32_t size)
{
    static uint8_t shape[0x10 + SHAPE_SIDE * SHAPE_SIDE];
    static uint8_t row[256];
    static const uint8_t *blend[PUFF_BLEND_ROWS];
    memset(shape, 0, sizeof shape);
    shape[0] = 0x7b;
    shape[4] = SHAPE_SIDE, shape[6] = SHAPE_SIDE;
    shape[8] = SHAPE_SIDE / 2, shape[10] = SHAPE_SIDE / 2;
    memset(shape + 0x10, 1, SHAPE_SIDE * SHAPE_SIDE);
    memset(row, SHADED, sizeof row);
    for (int i = 0; i < PUFF_BLEND_ROWS; i++) blend[i] = row;
    const QuadTarget target = surface(scale);
    const PuffView v = { &target, blend, { shape, shape, shape, shape }, { shape, shape, shape, shape }, 1, scale,
                         NULL, first_shape };
    const int x = BASE_W * scale / 2, y = BASE_H * scale / 2;
    puff(&v, x, y, size);
    return drawn_in_row(&target, y);
}

static void check_puffs(const char *what, Puff puff, int32_t size, int want_at_one)
{
    for (int scale = 1; scale <= MOST_SCALE; scale++) {
        const int got = puff_pixels(puff, scale, size);
        check(got == want_at_one * scale, what, scale, got, want_at_one * scale);
    }
}

/* The dust trail's grit sits beside its puff: the offset in pixels goes with the render scale. */
static void check_offsets(void)
{
    for (int scale = 0; scale <= MOST_SCALE; scale++) {
        const PuffView v = { .scale = scale };
        const int want = -7 * (scale > 1 ? scale : 1), got = puff_pixels_at_scale(&v, -7);
        check(got == want, "puff offset", scale, got, want);
    }
}

int main(void)
{
    check_offsets();
    check_strokes("skid stroke", 1000);
    check_strokes("skid stroke at the widest", 400);
    check_strokes("skid stroke at one pixel", 12000);
    check_puffs("smoke puff", puff_smoke, 0x20000, 2 * SHAPE_SIDE);
    check_puffs("dirt puff", puff_dirt, 0x8000, SHAPE_SIDE / 2);
    check_puffs("dirt puff at the most", puff_dirt, 0x40000, SHAPE_SIDE);
    printf("effect scale: %s\n", failures == 0 ? "ok" : "FAIL");
    return failures != 0;
}
