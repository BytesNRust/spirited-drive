/* The mirror's pictures (drive_mirror.h). The sky's horizon lies on the road's in every mirror height, and the sky
 * strip is drawn at the render scale.
 * port: a mirror on the dash (the Warrior's, by the wheel) is not widened on a wide screen; one at the windshield's
 * top is (drive_mirror.h). */
#include "tests/exe_tables_install.h"
#include "viewer/drive_mirror.h"
#include "viewer/gen_sky_race.h"
#include "viewer/ported_view.h"
#include "viewer/view_spray_mirror.h"
#include "race/horizon.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the weather's hooks (ported_view.c, not built here): clear */
int ported_view_mirror_weather(const TrackArt *art) { (void)art; return 0; }
int ported_view_mirror_weather_on(void) { return 0; }
int view_spray_mirror_begin(const QuadTarget *t, const uint8_t *p, const ModelView *v, const RaceState *r, int (*s)(const int32_t[3], int32_t[3], int32_t[2])) { (void)t, (void)p, (void)v, (void)r, (void)s; return 0; }
void view_spray_mirror_row(int32_t node, int far_side) { (void)node, (void)far_side; }
int ported_view_mirror_light_begin(void) { return 0; }
const FshEntry *ported_view_sky_in_palette(void) { return NULL; }
uint8_t ported_view_light_at(uint32_t node, int point, uint8_t *tunnel) { (void)node, (void)point; *tunnel = 0; return 255; }
void ported_view_mirror_light_end(void) {}
const FshEntry *gen_sky_race_mirror(int mirror, const FshEntry *horz, const uint8_t palette[768], int width, int height, int covered) { (void)mirror, (void)horz, (void)palette, (void)width, (void)height, (void)covered; return NULL; }
void ported_view_mirror_sinks(void (**uv)(void *, const FshEntry *, const int32_t[8], const int32_t[8]),
                              void (**full)(void *, const FshEntry *, const int32_t[8]),
                              void (**full_alt)(void *, const FshEntry *, const int32_t[8]),
                              void (**camera)(void *, const View *, const FshEntry *, const int32_t[8], const int32_t *const[4]))
{
    (void)uv, (void)full, (void)full_alt, (void)camera;
}
void ported_view_mirror_sky(int mirror, const TrackArt *art, const QuadTarget *target, const View *view, const int32_t matrix[9])
{
    (void)mirror, (void)art, (void)target, (void)view, (void)matrix;
}

static void start(DriveMirror *m, int32_t top)
{
    static Cockpit c;
    memset(&c, 0, sizeof c);
    c.dash_points[0].x = 450, c.dash_points[0].y = top;
    c.dash_points[1].x = 590, c.dash_points[1].y = top + 40;
    CHECK(drive_mirror_start(m, &c));
}

/* a sky told apart by rows: the fill above the strip, the strip above its horizon row, and from it down */
enum { SKY_W = 640, SKY_H = 124, SKY_HORIZON = 61, ABOVE = 10, STRIP = 20, BELOW = 30 };

/* the first row of the mirror's picture, down its middle column, in `colour`; -1 none */
static int32_t first_row(const QuadTarget *t, uint8_t colour)
{
    for (int32_t y = 0; y < t->clip_bottom; y++)
        if (t->pixels[y * t->pitch + t->clip_right / 2] == colour) return y;
    return -1;
}

/* One sky pass of `m` at `zoom`, on a level road: the horizon's row against the road's, and the strip's height. */
typedef struct {
    int32_t road, sky, top;     /* the rows: the road's horizon, the sky's, the strip's first */
} Horizons;

static Horizons sky_pass(DriveMirror *m, int32_t zoom, int16_t track_number, int32_t pitch)
{
    static uint8_t pixels[SKY_W * SKY_H];
    memset(pixels, ABOVE, SKY_W);
    memset(pixels + SKY_W, STRIP, SKY_W * (SKY_HORIZON - 1));
    memset(pixels + SKY_W * SKY_HORIZON, BELOW, SKY_W * (SKY_H - SKY_HORIZON));
    static TrackArt art;
    art.has_horizon = 1;
    art.horizon = (FshEntry){ .type = FSH_TYPE_BITMAP, .width = SKY_W, .height = SKY_H, .misc = { 0, SKY_HORIZON }, .payload = pixels,
                              .payload_size = sizeof pixels };
    static const uint8_t nodes[0x20000];   /* a track of no segments: every node's property 0 */
    static const Tri tri = { .data = nodes, .size = sizeof nodes };
    static TrackRender track;
    static RaceState race;
    static int32_t rows_again;
    race.frontend_track = track_number, race.chase.angles[0] = pitch;
    const DriveMirrorWorld w = { .tri = &tri, .art = &art, .race = &race, .track = &track, .rows_again = &rows_again };
    drive_mirror_zoom(m, zoom);
    DriveMirrorFrame f;
    CHECK(drive_mirror_begin(m, &w, &f));
    const MirrorFrameOps ops = drive_mirror_ops(&f);
    ops.view(ops.ctx, 1);
    ops.sky(ops.ctx);
    const int32_t road = horizon_line(&m->view, 11, f.yaw + 0x800000, m->matrix);
    return (Horizons){ road, first_row(&f.target, BELOW), first_row(&f.target, STRIP) };
}

static void sky_meets_the_road(DriveMirror *m, int32_t zoom, const char *what)
{
    const Horizons h = sky_pass(m, zoom, 0, 0);
    const int32_t road = h.road, sky = h.sky, top = h.top;
    if (sky < road - 1 || sky > road + 1) printf("%s at %d: road %d, sky %d\n", what, zoom >> 16, road, sky);
    CHECK(sky >= road - 1 && sky <= road + 1);
    /* the strip 256 columns wide at the picture's own size, 0.4 of its rows; `zoom` times that over more pixels */
    const int32_t times = zoom > 0 ? zoom >> 16 : 1, above = SKY_HORIZON * 256 * times / SKY_W;
    if (top > 0) {
        if (sky - top < above - 2 || sky - top > above + 2) printf("%s at %d: strip %d rows above, %d wanted\n", what, times, sky - top, above);
        CHECK(sky - top >= above - 2 && sky - top <= above + 2);
    }
}

static void sky_on_every_mirror(void)
{
    static DriveMirror m;
    static const int32_t zooms[] = { 0, 2 << 16, 3 << 16 };
    for (int z = 0; z < 3; z++) {
        start(&m, 60);
        sky_meets_the_road(&m, zooms[z], "cockpit");
        drive_mirror_free(&m);
        CHECK(drive_mirror_start_own(&m, 100));
        sky_meets_the_road(&m, zooms[z], "own 100%");
        drive_mirror_free(&m);
        CHECK(drive_mirror_start_own(&m, 150));
        sky_meets_the_road(&m, zooms[z], "bumper");
        drive_mirror_free(&m);
    }
    /* what the exe moves by rows goes as many times as far over more pixels: a slope's offset, and the low strip of
     * Burnt Sienna (track 5) */
    static const struct { int16_t track; int32_t pitch; const char *what; } moved[] = {
        { 0, 0xff4000, "downhill" }, { 0, 0x00c000, "uphill" }, { 5, 0, "low strip" },
    };
    for (size_t i = 0; i < sizeof moved / sizeof moved[0]; i++) {
        start(&m, 60);
        const Horizons once = sky_pass(&m, 0, moved[i].track, moved[i].pitch);
        const Horizons twice = sky_pass(&m, 2 << 16, moved[i].track, moved[i].pitch);
        if (abs(twice.sky - 2 * once.sky) > 2) printf("%s: sky %d once, %d twice\n", moved[i].what, once.sky, twice.sky);
        CHECK(once.sky > 0 && abs(twice.sky - 2 * once.sky) <= 2);
        drive_mirror_free(&m);
    }
    /* the exe's cockpit mirror is as high as the sky pass takes it to be, at every window size */
    const ViewRow *row = &race_view_rows[1][4];
    for (int size = 0; size < VIEW_SIZES; size++)
        if (race_view_layouts[1][row->layouts[size]].height != 0)
            CHECK_EQ_INT(race_view_layouts[1][row->layouts[size]].height, row->unknown_14[3]);
}

int main(void)
{
    exe_tables_for_test();
    sky_on_every_mirror();
    static DriveMirror roof, dash;
    start(&roof, 60);
    start(&dash, 250);
    drive_mirror_widen(&roof, 1);
    drive_mirror_widen(&dash, 1);
    CHECK_EQ_INT(roof.on_dash, 0);
    CHECK(roof.extra > 0);
    CHECK_EQ_INT(dash.on_dash, 1);
    CHECK_EQ_INT(dash.extra, 0);
    drive_mirror_free(&dash);
    start(&dash, 250);   /* one made after the screen widened (a cockpit reloaded) stays as it is too */
    CHECK_EQ_INT(dash.extra, 0);
    drive_mirror_widen(&roof, 0);
    drive_mirror_widen(&dash, 0);
    drive_mirror_free(&roof);
    drive_mirror_free(&dash);

    /* the bumper view's own mirror: the mirror camera's layout's size by a percentage whatever the car, never widened
     * nor on a dash; its layout as large, the same field (the focal length scaled with it) */
    static DriveMirror own;
    drive_mirror_widen(&roof, 1);   /* the screen wide */
    CHECK(drive_mirror_start_own(&own, 150));
    const ViewLayout *l = &race_view_layouts[1][race_view_rows[1][4].layouts[0]];
    CHECK_EQ_INT(own.width, l->width * 3 / 2);
    CHECK_EQ_INT(own.height, l->height * 3 / 2);
    CHECK_EQ_INT(own.own, 1);
    CHECK_EQ_INT(own.wide_layout.width, own.width);
    CHECK_EQ_INT(own.wide_layout.height, own.height);
    CHECK_EQ_INT(own.wide_layout.unknown_20, own.width);
    CHECK_EQ_INT(own.wide_layout.y, l->y * 3 / 2);   /* the horizon as far down the picture */
    drive_mirror_free(&own);
    CHECK(drive_mirror_start_own(&own, 100));
    CHECK_EQ_INT(own.width, l->width);
    CHECK_EQ_INT(own.height, l->height);
    CHECK(own.width > 0 && own.height > 0);
    CHECK_EQ_INT(own.extra, 0);
    CHECK_EQ_INT(own.on_dash, 0);
    CHECK_EQ_INT(own.first_segment, -1);
    drive_mirror_widen(&roof, 0);
    drive_mirror_free(&own);
    CHECK(own.picture == NULL);
    return TEST_REPORT();
}
