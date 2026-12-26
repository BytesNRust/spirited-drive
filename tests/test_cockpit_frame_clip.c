/* The radar detector's lights are drawn by cockpit_frame after the gauge boxes were presented, each with its own clip
 * rectangle (issue #14): the lights must get the whole screen as their clip, or a live race clips them all away */
#include "game/race/cockpit.h"

#include "test.h"

#include <string.h>

typedef struct {
    int32_t left, right, top, bottom;
    int32_t lights_calls, clip_at_lights[4];
    int32_t presented, presents[4][4];   /* each present's clip */
} Rec;

static int32_t rand_below(void *ctx, int32_t n) { (void)ctx, (void)n; return 0; }
static void none(void *ctx) { (void)ctx; }
static void select_surface(void *ctx, HudSurface s) { (void)ctx, (void)s; }
static void clip(void *ctx, int32_t l, int32_t r, int32_t t, int32_t b)
{
    Rec *rec = ctx;
    rec->left = l, rec->right = r, rec->top = t, rec->bottom = b;
}
static void fill(void *ctx, uint32_t c) { (void)ctx, (void)c; }
static void runs(void *ctx, int32_t r) { (void)ctx, (void)r; }
static void mirror(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }
static void clip_box(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h) { clip(ctx, x, x + w, y, y + h); }
static void shape(void *ctx, const uint8_t *s) { (void)ctx, (void)s; }
static void map(void *ctx, int32_t x, int32_t y) { (void)ctx, (void)x, (void)y; }
static void present(void *ctx)
{
    Rec *rec = ctx;
    if (rec->presented < 4) {
        int32_t *const p = rec->presents[rec->presented];
        p[0] = rec->left, p[1] = rec->right, p[2] = rec->top, p[3] = rec->bottom;
    }
    rec->presented++;
}
static void lights(void *ctx)
{
    Rec *rec = ctx;
    rec->lights_calls++;
    rec->clip_at_lights[0] = rec->left, rec->clip_at_lights[1] = rec->right;
    rec->clip_at_lights[2] = rec->top, rec->clip_at_lights[3] = rec->bottom;
}

static HudState hud;
static RaceState race;
static Cockpit cockpit;
static Car car;

int main(void)
{
    Rec rec;
    memset(&rec, 0, sizeof rec);
    const CockpitFrameOps ops = { &rec, rand_below, none, none, none, select_surface, clip, fill, runs, none, mirror, clip_box,
                                  shape, shape, shape, present, none, none, lights, none, none, map, none };
    int32_t loading = 0, unknown_4b956c = 0;
    uint8_t clear_view = 0;
    const CockpitFrameWords w = { &loading, &clear_view, &unknown_4b956c };
    CockpitFrameInputs in;
    memset(&in, 0, sizeof in);
    in.high = 1, in.unknown_4c5390 = 1, in.width = 640, in.height = 400;
    cockpit_frame(&ops, &hud, &race, &cockpit, &car, &w, &in);
    CHECK_EQ_INT(rec.lights_calls, 1);
    CHECK_EQ_INT(rec.clip_at_lights[0], 0);     /* the speedometer box's clip is not the lights' */
    CHECK_EQ_INT(rec.clip_at_lights[1], 640);
    CHECK_EQ_INT(rec.clip_at_lights[2], 0);
    CHECK_EQ_INT(rec.clip_at_lights[3], 400);
    CHECK_EQ_INT(rec.presented, 2);             /* the two gauge boxes */
    /* a car with a rev bar: its box is brought to the screen too */
    memset(&rec, 0, sizeof rec);
    cockpit.rpm_bar = (RpmBar){ 1, 200, 300 }, cockpit.rpm_bar_w = 100, cockpit.rpm_bar_h = 8;
    cockpit_frame(&ops, &hud, &race, &cockpit, &car, &w, &in);
    CHECK_EQ_INT(rec.presented, 3);
    CHECK_EQ_INT(rec.presents[2][0], 200);
    CHECK_EQ_INT(rec.presents[2][1], 300);
    CHECK_EQ_INT(rec.presents[2][2], 300);
    CHECK_EQ_INT(rec.presents[2][3], 308);
    return TEST_REPORT();
}
