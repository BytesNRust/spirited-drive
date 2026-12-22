/* The wide screen's pure calculations (port glue, no original counterpart). */
#include "tests/exe_tables_install.h"
#include "game/viewer/screen_layout.h"
#include "game/race/horizon.h"
#include "test.h"

#include <math.h>
#include <string.h>

static void same_layout(const ViewLayout *a, const ViewLayout *b, int row)
{
    CHECK(memcmp(&a[row], &b[row], sizeof *a) == 0);
}

int main(void)
{
    exe_tables_for_test();
    CHECK_EQ_INT(screen_width(SCREEN_4_3), 640);
    CHECK_EQ_INT(screen_width(SCREEN_16_9), 854);
    CHECK_EQ_INT(screen_width(SCREEN_21_9), 1120);
    CHECK_EQ_INT(screen_width(SCREEN_16_10), 768);
    CHECK_EQ_INT(screen_menu_left(640), 0);
    CHECK_EQ_INT(screen_menu_left(854), 107);
    CHECK_EQ_INT(screen_menu_left(1120), 240);

    /* a dash with wide art keeps its size about the centre: past the original's 640 columns there is no column of it */
    screen_dash_extend(1);
    CHECK_EQ_INT(screen_dash_x(1120, 240), 0);
    CHECK_EQ_INT(screen_dash_x(1120, 560), 320);
    CHECK_EQ_INT(screen_dash_x(1120, 879), 639);
    CHECK_EQ_INT(screen_dash_x(1120, 239), -1);
    CHECK_EQ_INT(screen_dash_x(1120, 880), 640);
    CHECK_EQ_INT(screen_dash_columns(1120)[0], -1);
    CHECK_EQ_INT(screen_dash_columns(1120)[1119], 640);
    CHECK_EQ_INT(screen_dash_x(640, 100), 100);
    screen_dash_extend(0);
    CHECK_EQ_INT(screen_dash_columns(1120)[0], 0);   /* off again: the sides stretched, the kept columns remade */
    CHECK_EQ_INT(screen_dash_columns(1120)[1119], 639);

    /* the field of view's zoom on a dash with wide art (the frame's width over the art's 1344): wider shrinks it until the whole art shows at +10, narrower grows it until
     * -10; past them as at them */
    CHECK(screen_dash_zoom_for(1120, 0) == 1.0);
    CHECK(fabs(screen_dash_zoom_for(1120, 10) - 1120.0 / 1344) < 1e-9);
    CHECK(fabs(screen_dash_zoom_for(1120, 5) - (1 + (1120.0 / 1344 - 1) / 2)) < 1e-9);
    CHECK(screen_dash_zoom_for(1120, 20) == screen_dash_zoom_for(1120, 10));
    CHECK(fabs(screen_dash_zoom_for(1120, -10) - 1.24) < 1e-9);
    CHECK(fabs(screen_dash_zoom_for(1120, -5) - 1.12) < 1e-9);
    CHECK(screen_dash_zoom_for(1120, -20) == screen_dash_zoom_for(1120, -10));
    CHECK(screen_dash_zoom_for(1344, 10) == 1.0);
    CHECK(fabs(screen_dash_zoom_for(854, 10) - 0.83) < 1e-9);   /* a narrower screen does not shrink the dash down to the art's width: a floor */
    CHECK(fabs(screen_dash_zoom_for(768, 10) - 0.83) < 1e-9);
    CHECK(screen_dash_zoom_for(640, -10) == 1.0);
    /* zoomed about the frame's bottom middle: the dash's columns and lines follow, and a point goes back where it came from */
    screen_dash_extend(1);
    CHECK_EQ_INT(screen_dash_columns(1120)[660], 420);
    screen_dash_zoom(1.25);
    CHECK_EQ_INT(screen_dash_x(1120, 660), 400);
    CHECK_EQ_INT(screen_dash_columns(1120)[660], 400);   /* the kept columns remade */
    CHECK_EQ_INT(screen_dash_y(479), 479 - DASH_DROP);
    CHECK_EQ_INT(screen_dash_y(230), 280 - DASH_DROP);
    CHECK_EQ_INT(screen_dash_rest_columns(1120)[660], 640);
    CHECK_EQ_INT(screen_dash_rest_row(230), 280);
    CHECK(fabs(screen_dash_frame_x(1120, screen_dash_rest_x(1120, 700.25)) - 700.25) < 1e-9);
    CHECK(fabs(screen_dash_frame_y(screen_dash_rest_y(300.25)) - 300.25) < 1e-9);
    screen_dash_zoom(1120.0 / 1344);
    CHECK_EQ_INT(screen_dash_x(1120, 660), 440);
    CHECK_EQ_INT(screen_dash_rest_columns(1120)[0], -112);   /* the art's first column */
    CHECK_EQ_INT(screen_dash_rest_columns(1120)[1119], 1231);
    CHECK_EQ_INT(screen_dash_y(0), HUD_BAR_HEIGHT);
    screen_dash_zoom(1.0);
    CHECK_EQ_INT(screen_dash_columns(1120)[660], 420);
    screen_dash_extend(0);

    CHECK_EQ_INT(screen_fov_x(70, 640), 70);
    CHECK_EQ_INT(screen_fov_x(70, 854), 86);
    CHECK_EQ_INT(screen_fov_y(70, 384, 448, 0), 78);  /* 78.49: the plan's 79 contradicts its own rounding */
    CHECK_EQ_INT(screen_fov_y(70, 480, 480, 5), 75);
    /* the near plane brought in by the focal lengths' ratio for a wider field, never pushed out */
    CHECK_EQ_INT(screen_near_scale(70, 70), 65536);
    CHECK_EQ_INT(screen_near_scale(70, 90), 45889);   /* tan 35 / tan 45 */
    CHECK_EQ_INT(screen_near_scale(90, 70), 65536);
    /* the flat horizon's rows keep the 640's zoom whatever the width past it, the exe's formula below it */
    CHECK_EQ_INT(screen_horizon_scale(0x10000, 640), 0x10000);
    CHECK_EQ_INT(screen_horizon_scale(0x10000, 320), 0x10000);
    CHECK_EQ_INT(screen_horizon_scale(0x8000, 1120), 18725);       /* x 640 / 1120 */
    CHECK_EQ_INT(screen_horizon_scale(0x10000, 854), 49114);
    CHECK_EQ_INT(screen_horizon_scale(0x10000, 1120), 37449);
    for (int w = 640; w <= 1120; w += 160) {  /* what horizon_tables makes of it: 2 screen rows per bitmap row, as at 640 */
        static HorizonTables t;
        horizon_tables(&t, w, 96, screen_horizon_scale(0x10000, w));
        CHECK(t.scale >= 0x1fff0 && t.scale <= 0x20010);
    }

    const ViewLayout *orig = race_view_layouts[1];
    ViewLayout l[VIEW_LAYOUTS];
    screen_layouts(640, 0, l);
    for (int r = 0; r < VIEW_LAYOUTS; r++) {
        if (r == 3) continue;
        same_layout(l, orig, r);
    }
    ViewLayout want3 = orig[3];
    want3.unknown_24 = 448;     /* the box the view is clipped to, or the strip stays; the projection as it was */
    CHECK(memcmp(&l[3], &want3, sizeof want3) == 0);
    CHECK(orig[3].unknown_24 < 448);   /* the exe's own box leaves the strip under the view */
    screen_layouts(640, 1, l);   /* Stock: the exe's rows as they are, the strip under the outside view included */
    for (int r = 0; r < VIEW_LAYOUTS; r++) same_layout(l, orig, r);

    screen_layouts(854, 0, l);
    CHECK_EQ_INT(l[0].width, 854);
    CHECK_EQ_INT(l[0].height, 480);
    CHECK_EQ_INT(l[3].width, 854);
    CHECK_EQ_INT(l[3].height, 384);
    CHECK_EQ_INT(l[3].top, 32);
    CHECK_EQ_INT(l[3].unknown_24, 448);
    CHECK_EQ_INT(l[6].left, 64 + 107);
    CHECK_EQ_INT(l[6].width, 512);
    CHECK_EQ_INT(l[11].left, 218 + 107);
    same_layout(l, orig, 12);
    same_layout(l, orig, 13);

    CHECK_EQ_INT(screen_cockpit_scale(640).scale, 65536);
    CHECK_EQ_INT(screen_cockpit_scale(640).crop_top, 0);
    CHECK_EQ_INT(screen_cockpit_scale(854).crop_top, 80);
    CHECK_EQ_INT(screen_cockpit_scale(1120).crop_top, 180);
    CHECK_EQ_INT(screen_cockpit_scale(1120).scale, 114688);
    /* the mirror inside the car: the original's at 640, SCREEN_MIRROR_PERCENT of the art's scale when wider */
    CHECK_EQ_INT(screen_mirror_scale(640), 65536);
    CHECK_EQ_INT(screen_mirror_scale(1120), 114688 * SCREEN_MIRROR_PERCENT / 100);
    CHECK(SCREEN_MIRROR_PERCENT >= 80 && SCREEN_MIRROR_PERCENT <= 90);

    /* the start lights: 130 apart at 640 as the original draws them; wider, the first at the left edge, the last at the
     * right, each whole, none overlapping the next */
    for (int i = 0; i < LIGHT_COUNT; i++) CHECK_EQ_INT(screen_light_x(640, i), 130 * i);
    const int widths[2] = { 854, 1120 };
    for (int k = 0; k < 2; k++) {
        const int w = widths[k];
        CHECK_EQ_INT(screen_light_x(w, 0), 0);
        CHECK_EQ_INT(screen_light_x(w, LIGHT_COUNT - 1) + LIGHT_WIDTH, w);
        for (int i = 0; i + 1 < LIGHT_COUNT; i++)
            CHECK(screen_light_x(w, i + 1) - screen_light_x(w, i) >= LIGHT_WIDTH + 10);
    }
    CHECK_EQ_INT(screen_light_x(1120, 2), 500);

    /* sizes in HudAnchors order: bar start, middle, end, mirror, map, radar, gauge */
    const ScreenPoint sizes[7] = { { 256, 32 }, { 143, 32 }, { 235, 32 }, { 96, 42 }, { 113, 140 }, { 98, 24 },
                                   { 156, 156 } };
    const ScreenPoint mirror640 = { 543, 53 };
    HudAnchors a = screen_hud_anchors(640, sizes, mirror640);
    CHECK_EQ_INT(a.bar_start.x, 0);
    CHECK_EQ_INT(a.bar_start.y, 0);
    CHECK_EQ_INT(a.bar_middle.x, 262);
    CHECK_EQ_INT(a.bar_middle.y, 0);
    CHECK_EQ_INT(a.bar_end.x, 405);
    CHECK_EQ_INT(a.mirror.x, 543);
    CHECK_EQ_INT(a.mirror.y, 53);
    CHECK_EQ_INT(a.map.x, 520);
    CHECK_EQ_INT(a.map.y, 306);
    CHECK_EQ_INT(a.radar.x, 487);
    CHECK_EQ_INT(a.radar.y, 452);
    CHECK_EQ_INT(a.gauge.x, 10);
    CHECK_EQ_INT(a.gauge.y, 289);

    a = screen_hud_anchors(854, sizes, mirror640);
    CHECK_EQ_INT(a.bar_start.x, 0);
    CHECK_EQ_INT(a.bar_middle.x, 262 + 107);
    CHECK_EQ_INT(a.bar_end.x, 854 - 235);
    CHECK_EQ_INT(a.bar_end.y, 0);
    CHECK_EQ_INT(a.mirror.x, 854 - 96);
    CHECK_EQ_INT(a.mirror.y, 38);
    CHECK_EQ_INT(a.map.x, 854 - 113 - 6);
    CHECK_EQ_INT(a.map.y, 480 - 140 - 6);
    CHECK_EQ_INT(a.radar.x, 256 - 98 / 2);
    CHECK_EQ_INT(a.radar.y, HUD_BAR_HEIGHT);
    CHECK_EQ_INT(a.gauge.x, 10);
    CHECK_EQ_INT(a.gauge.y, 289);

    a = screen_hud_anchors(1120, sizes, mirror640);
    CHECK_EQ_INT(a.bar_end.x, 1120 - 235);
    CHECK_EQ_INT(a.mirror.x, 1120 - 96);

    /* port (#417): the clear map keeps 4:3's height beside the rev counter, which every format draws at one place; its right margin is 4:3's (518 + 116 + 6 = 640) */
    const ScreenPoint map_sizes[7] = { { 256, 32 }, { 143, 32 }, { 235, 32 }, { 96, 42 }, { 116, 142 }, { 0, 0 }, { 156, 156 } };
    static const int WIDE[] = { 768, 854, 1120, 1146 };
    for (size_t k = 0; k < sizeof WIDE / sizeof WIDE[0]; k++) {
        const ScreenPoint at = screen_clear_map_at(screen_hud_anchors(WIDE[k], map_sizes, mirror640).map);
        CHECK_EQ_INT(at.x, WIDE[k] - 116 - 6);
        CHECK_EQ_INT(at.y, 304);
    }

    CHECK_EQ_INT(screen_format_nearest(1920, 1080), SCREEN_16_9);
    CHECK_EQ_INT(screen_format_nearest(3440, 1440), SCREEN_21_9);
    CHECK_EQ_INT(screen_format_nearest(1600, 1200), SCREEN_4_3);
    CHECK_EQ_INT(screen_format_nearest(1280, 1024), SCREEN_4_3);
    CHECK_EQ_INT(screen_format_nearest(1280, 800), SCREEN_16_10);
    /* Auto: 480 rows times the display's shape, the nearest even width, from 4:3 to the real 21:9 (1152: 2.4 to 1) */
    CHECK_EQ_INT(screen_auto_width(1280, 800), 768);
    CHECK_EQ_INT(screen_auto_width(1920, 1080), 854);
    CHECK_EQ_INT(screen_auto_width(3440, 1440), 1146);
    CHECK_EQ_INT(screen_auto_width(2560, 1080), 1138);
    CHECK_EQ_INT(screen_auto_width(3840, 1600), 1152);
    CHECK_EQ_INT(screen_auto_width(3024, 1964), 740);   /* a notched laptop */
    CHECK_EQ_INT(screen_auto_width(1280, 1024), 640);   /* narrower than 4:3: 4:3 */
    CHECK_EQ_INT(screen_auto_width(1024, 768), 640);
    CHECK_EQ_INT(screen_auto_width(5120, 1440), 1152);  /* 32:9 keeps bars */
    CHECK_EQ_INT(screen_auto_width(0, 0), 854);         /* no display to ask */
    /* inside the car on a wide screen: the projection the screen's width (the field widened to keep the 640's focal
     * length), DASH_DROP lower with the dash; the clip box the whole width down to the windshield's bottom moved */
    const ViewLayout *exe0 = &race_view_layouts[1][0];
    const ViewLayout in854 = screen_cockpit_view(854, exe0);
    CHECK_EQ_INT(in854.left + in854.x, 0);
    CHECK_EQ_INT(in854.top + in854.y, DASH_DROP);
    CHECK_EQ_INT(in854.width, 854);
    CHECK_EQ_INT(in854.height, 480);
    CHECK_EQ_INT(in854.left, 0);
    CHECK_EQ_INT(in854.unknown_20, 854);
    CHECK_EQ_INT(in854.unknown_24, race_view_layouts[1][0].unknown_24 + DASH_DROP);
    CHECK_EQ_INT(in854.scale, 65536);
    const ViewLayout in640 = screen_cockpit_view(640, exe0);
    CHECK(memcmp(&in640, exe0, sizeof in640) == 0);
    const ViewLayout in1120 = screen_cockpit_view(1120, exe0);
    CHECK_EQ_INT(in1120.width, 1120);
    CHECK_EQ_INT(in1120.unknown_20, 1120);
    /* with wide art the art's glass goes lower than the CD's: the 3D is drawn down to the frame's last row, the projection the same */
    screen_dash_extend(1);
    const ViewLayout deep = screen_cockpit_view(1120, exe0);
    CHECK_EQ_INT(deep.top + deep.unknown_24, SCREEN_HEIGHT);
    CHECK_EQ_INT(deep.height, in1120.height);
    CHECK_EQ_INT(deep.top + deep.y, in1120.top + in1120.y);
    screen_dash_extend(0);
    /* the row as the race left it for the car (00405630: a long bonnet's view moved up, its windshield's bottom set):
     * those kept, DASH_DROP lower */
    ViewLayout viper = *exe0;
    viper.y = -48, viper.unknown_24 = 300;
    const ViewLayout wide_viper = screen_cockpit_view(1120, &viper);
    CHECK_EQ_INT(wide_viper.top + wide_viper.y, -48 + DASH_DROP);
    CHECK_EQ_INT(wide_viper.unknown_24, 300 + DASH_DROP);
    const ViewLayout narrow_viper = screen_cockpit_view(640, &viper);
    CHECK(memcmp(&narrow_viper, &viper, sizeof viper) == 0);

    /* the dash's columns: its middle 2 x DASH_MIDDLE at its own size round the screen's centre, the rest stretched to
     * the edges; at 640 as it is */
    CHECK_EQ_INT(screen_dash_x(640, 0), 0);
    CHECK_EQ_INT(screen_dash_x(640, 639), 639);
    CHECK_EQ_INT(screen_dash_x(640, 321), 321);
    for (int k = 0; k < 2; k++) {
        const int w = k == 0 ? 854 : 1120;
        CHECK_EQ_INT(screen_dash_x(w, 0), 0);
        CHECK_EQ_INT(screen_dash_x(w, w - 1), 639);
        CHECK_EQ_INT(screen_dash_x(w, w / 2), 320);
        CHECK_EQ_INT(screen_dash_x(w, w / 2 + DASH_MIDDLE - 1), 320 + DASH_MIDDLE - 1);
        CHECK_EQ_INT(screen_dash_x(w, w / 2 - DASH_MIDDLE), 320 - DASH_MIDDLE);
        int ordered = 1, last = -1;
        for (int x = 0; x < w; x++) {
            const int sx = screen_dash_x(w, x);
            if (sx < last || sx < 0 || sx > 639) ordered = 0;
            last = sx;
        }
        CHECK(ordered);
        /* the dash's place of a point between pixels (a render scale's sub-pixels): the pixel's own is its column, and it goes on without a step, so a picture stretched over a
         * column is not the same sub-pixels again in each of the layer columns it covers */
        int whole = 1, smooth = 1;
        double before = -1;
        for (int x = 0; x < w; x++) {
            if ((int)floor(screen_dash_pos(w, x + 0.5)) != screen_dash_x(w, x)) whole = 0;
            for (int i = 0; i < 4; i++) {
                const double at = screen_dash_pos(w, x + (i + 0.5) / 4);
                if (at <= before) smooth = 0;
                before = at;
            }
        }
        CHECK(whole);
        CHECK(smooth);
    }
    CHECK(screen_dash_pos(640, 100.25) == 100.25);
    /* its lines: DASH_DROP lower, the roof's first line (under the scoreboard) stretched over the ones above */
    CHECK_EQ_INT(screen_dash_y(0), HUD_BAR_HEIGHT);
    CHECK_EQ_INT(screen_dash_y(HUD_BAR_HEIGHT + DASH_DROP), HUD_BAR_HEIGHT);
    CHECK_EQ_INT(screen_dash_y(HUD_BAR_HEIGHT + DASH_DROP + 1), HUD_BAR_HEIGHT + 1);
    CHECK_EQ_INT(screen_dash_y(479), 479 - DASH_DROP);
    return TEST_REPORT();
}
