/* The second light engine's file, made once from the track's file: a tunnel's Light and lamps fall by the ratio its textures are lightened by (light_engine_file.h). */
#include "light_engine_file.h"
#include "light_track.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* AL3 616..639 has ratio 0.25, 1480.. (not in the table) 1 */
static const char AL3[] =
    "# tnfs track light 2\n"
    "track AL3\n"
    "tunnel 616 639 gradient 1\n"
    "tunnel 1900 1910 gradient 1\n"
    "\n"
    "time B\n"
    "  sun 150 50 55\n"
    "  tunnel_look 80 ffffff lamps 60 reach 1 walls 100\n"
    "  tunnel_look 616 639 lamps 40\n"
    "  brightness 10 20 150\n"
    "time N\n"
    "  tunnel_look 616 639 20 ffe033\n";

static int look_of(const LightTrack *f, int time, unsigned from, unsigned to, LightTrackLook *out)
{
    for (int i = 0; light_track_get_look(f, time, i, out); i++)
        if (out->has_nodes && out->from == from && out->to == to) return 1;
    return 0;
}

static int near(double a, double b) { return fabs(a - b) < 0.05; }

static void test_the_tunnel_of_the_table_is_lowered(void)
{
    LightTrack f;
    char why[LT_WHY];
    CHECK(light_track_parse(AL3, strlen(AL3), 2000, &f, why, sizeof why));
    CHECK_EQ_INT(light_engine_file_convert(&f, why, sizeof why), 1);
    LightTrackLook v;
    CHECK(look_of(&f, LT_TIME_B, 616, 639, &v));
    CHECK(v.has_light && near(v.light, 80 * 0.25));   /* the default row's Light, by the ratio */
    CHECK(v.has_lamps && near(v.lamps, 40 * 0.25));   /* its own lamps */
    CHECK(look_of(&f, LT_TIME_N, 616, 639, &v));
    CHECK(v.has_light && near(v.light, 20 * 0.25));
    CHECK(v.has_colour && strcmp(v.colour, "ffe033") == 0);
    CHECK(v.has_lamps && near(v.lamps, 100 * 0.25));   /* none written: the game's 100 */
    CHECK(!look_of(&f, LT_TIME_B, 1900, 1910, &v));   /* no ratio: left as it is */
    size_t size = 0;
    char *text = light_track_format(&f, &size);
    CHECK(text != NULL && strstr(text, "brightness 10 20 150") != NULL && strstr(text, "tunnel_look 80 ffffff lamps 60") != NULL);
    free(text);
    CHECK_EQ_INT(light_track_first_bad(&f), 0);
    light_track_free(&f);
}

static void test_a_track_without_ratios_is_copied_as_it_is(void)
{
    static const char text[] = "track TR1\ntunnel 10 20\ntime B\n  tunnel_look 50\n";
    LightTrack f;
    char why[LT_WHY];
    CHECK(light_track_parse(text, strlen(text), 100, &f, why, sizeof why));
    CHECK_EQ_INT(light_engine_file_convert(&f, why, sizeof why), 0);
    size_t size = 0;
    char *out = light_track_format(&f, &size);
    CHECK(out != NULL && size == strlen(text) && memcmp(out, text, size) == 0);
    free(out);
    light_track_free(&f);
}

/* a look over part of the tunnel still wins over the tunnel's new one, lowered too; a hall has no Light of its own */
static void test_parts_and_halls(void)
{
    static const char text[] = "track AL3\ntunnel 616 639\ntunnel 1080 1119 lit\ntime B\n  tunnel_look 80\n  tunnel_look 620 630 40\n";
    LightTrack f;
    char why[LT_WHY];
    CHECK(light_track_parse(text, strlen(text), 2000, &f, why, sizeof why));
    CHECK_EQ_INT(light_engine_file_convert(&f, why, sizeof why), 2);
    LightTrackLook v, part = { 0 };
    int whole_at = -1, part_at = -1;
    for (int i = 0; light_track_get_look(&f, LT_TIME_B, i, &v); i++) {
        if (v.has_nodes && v.from == 616) { whole_at = i; CHECK(near(v.light, 20)); }
        if (v.has_nodes && v.from == 620) part_at = i, part = v;
        if (v.has_nodes && v.from == 1080) { CHECK(!v.has_light && near(v.lamps, 25)); }
    }
    CHECK(whole_at >= 0 && part_at > whole_at && near(part.light, 10));
    light_track_free(&f);
}

/* the conversion writes the track's texture gains once; a gallery is lowered like any tunnel, one path for all */
static void test_the_art_lines_are_written(void)
{
    static const char text[] = "track AL3\ntunnel 616 639\ntunnel 1488 1560\ntexture_gain 6 2\ntime B\n  tunnel_look 80\n";
    LightTrack f;
    char why[LT_WHY];
    CHECK(light_track_parse(text, strlen(text), 2000, &f, why, sizeof why));
    CHECK_EQ_INT(light_engine_file_convert(&f, why, sizeof why), 2);
    LightTrackGain g;
    int gains = 0, six = 0, last = 0;
    for (int i = 0; light_track_get_gain(&f, i, &g); i++, gains++) {
        if (g.slot == 6) six = near(g.gain, 2);
        if (g.slot == 39) last = near(g.gain, 1.47);
    }
    CHECK_EQ_INT(gains, 12);
    CHECK(six && last);   /* one already written is kept */
    LightTrackLook v;
    CHECK(look_of(&f, LT_TIME_B, 1488, 1560, &v) && near(v.light, 80 * 0.25));
    CHECK(look_of(&f, LT_TIME_B, 616, 639, &v));
    CHECK_EQ_INT(light_track_first_bad(&f), 0);
    size_t size = 0;
    char *const out = light_track_format(&f, &size);
    CHECK(out != NULL && strstr(out, "as_painted") == NULL);
    free(out);
    light_track_free(&f);
}

/* a converted file levels the same open-road textures the shipped ones do */
static void test_the_open_road_gains_say_open(void)
{
    static const char text[] = "track AL1\ntunnel 1596 1607\ntime B\n  tunnel_look 80\n";
    LightTrack f;
    char why[LT_WHY];
    CHECK(light_track_parse(text, strlen(text), 2000, &f, why, sizeof why));
    CHECK_EQ_INT(light_engine_file_convert(&f, why, sizeof why), 1);
    LightTrackGain g;
    int seen = 0;
    for (int i = 0; light_track_get_gain(&f, i, &g); i++, seen++) CHECK_EQ_INT(g.open, g.slot == 22 || g.slot == 27);
    CHECK_EQ_INT(seen, 5);
    light_track_free(&f);
}

/* the walls that showed blocks have a lower gain */
static void test_the_gains_kept_low(void)
{
    static const struct { const char *text; unsigned slot; double gain; int count; } C[] = {
        { "track TR3\ntunnel 328 351\ntime B\n  tunnel_look 80\n", 22, 2, 6 },
        { "track CY2\ntunnel 592 767\ntime B\n  tunnel_look 80\n", 36, 1.25, 10 },
        { "track CY2\ntunnel 592 767\ntime B\n  tunnel_look 80\n", 37, 1.25, 10 },
        { "track CY1\ntunnel 500 503\ntime B\n  tunnel_look 80\n", 18, 1.754, 10 },
        { "track CY1\ntunnel 500 503\ntime B\n  tunnel_look 80\n", 45, 2.29, 10 },
    };
    for (size_t k = 0; k < sizeof C / sizeof C[0]; k++) {
        LightTrack f;
        char why[LT_WHY];
        CHECK(light_track_parse(C[k].text, strlen(C[k].text), 2000, &f, why, sizeof why));
        CHECK_EQ_INT(light_engine_file_convert(&f, why, sizeof why), 1);
        LightTrackGain g;
        int seen = 0;
        double gain = 0;
        for (int i = 0; light_track_get_gain(&f, i, &g); i++, seen++)
            if (g.slot == C[k].slot) gain = g.gain;
        CHECK_EQ_INT(seen, C[k].count);
        CHECK(near(gain, C[k].gain));
        light_track_free(&f);
    }
}

/* TR6's cave is dark on purpose by day; at night its road is lightened and its Light is not lowered. CL2's tunnels are lowered more at night */
static void test_the_nights_own(void)
{
    static const char tr6[] = "track TR6\ntunnel 199 546\ntime B\n  tunnel_look 50\ntime N\n  tunnel_look 30\n";
    static const char cl2[] = "track CL2\ntunnel 1144 1175\ntime B\n  tunnel_look 80\ntime N\n  tunnel_look 76.8\n";
    LightTrack f;
    char why[LT_WHY];
    LightTrackLook v;
    LightTrackGain g;
    CHECK(light_track_parse(tr6, strlen(tr6), 2000, &f, why, sizeof why));
    CHECK_EQ_INT(light_engine_file_convert(&f, why, sizeof why), 1);
    int seen = 0;
    for (int i = 0; light_track_get_gain(&f, i, &g); i++, seen++) CHECK(g.night == 1 && g.open == 0 && near(g.gain, 2.4));
    CHECK_EQ_INT(seen, 8);
    CHECK(look_of(&f, LT_TIME_B, 199, 546, &v) && near(v.light, 50 * 0.22) && near(v.lamps, 22));
    CHECK(look_of(&f, LT_TIME_N, 199, 546, &v) && near(v.light, 30) && near(v.lamps, 22));
    light_track_free(&f);
    CHECK(light_track_parse(cl2, strlen(cl2), 2000, &f, why, sizeof why));
    CHECK_EQ_INT(light_engine_file_convert(&f, why, sizeof why), 1);
    for (int i = 0; light_track_get_gain(&f, i, &g); i++) CHECK_EQ_INT(g.night, 0);
    CHECK(look_of(&f, LT_TIME_B, 1144, 1175, &v) && near(v.light, 72));
    CHECK(look_of(&f, LT_TIME_N, 1144, 1175, &v) && near(v.light, 23) && near(v.lamps, 90));
    light_track_free(&f);
}

int main(void)
{
    test_the_nights_own();
    test_the_gains_kept_low();
    test_the_open_road_gains_say_open();
    test_the_art_lines_are_written();
    test_the_tunnel_of_the_table_is_lowered();
    test_a_track_without_ratios_is_copied_as_it_is();
    test_parts_and_halls();
    return TEST_REPORT();
}
