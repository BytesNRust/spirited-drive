/* The track light file, one a track (track_light_track.h): the facts, the time's block, the strips, the tunnel look and its lamps, the rows overrides, the sun, the bad lines. Made-up numbers, no game data. */
#include "core/formats/road_reshape.h"
#include "game/race/track_light_track.h"
#include "test.h"
#include "test_tmp.h"

#include <math.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

enum { NODES = 2000 };

/* the finder reads real files: the repository's data/track_light (the game's own platform layer is not linked) */
uint8_t *platform_read_file(const char *path, size_t *size)
{
    *size = 0;
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    long n = 0;
    uint8_t *d = NULL;
    if (fseek(f, 0, SEEK_END) == 0) n = ftell(f);
    if (n > 0 && fseek(f, 0, SEEK_SET) == 0) d = malloc((size_t)n);
    if (d != NULL && fread(d, 1, (size_t)n, f) == (size_t)n) *size = (size_t)n;
    else free(d), d = NULL;
    fclose(f);
    return d;
}
void platform_free_file(uint8_t *data) { free(data); }


static const char FILE_TEXT[] =
    "# tnfs track light 2\n"
    "track CY1\n"
    "tunnel 1064 1171\n"
    "tunnel 1 62 lit\n"
    "snow 1\n"
    "snow_map 3 4\n"
    "\n"
    "time A\n"
    "  sun 150 20 55 700\n"
    "  tunnel_look 104 ff5a0d\n"
    "  tunnel_look 1064 1171 90 lamps 220 reach 2\n"
    "time N\n"
    "  sun - 10 -\n"
    "  tunnel_look 115\n"
    "  lamp 130 150 ff2000:80 8 left\n"
    "  brightness 852 943 60 left\n"
    "  brightness 10 20 50 p2 p4\n"
    "  tone 30 40 road ffe080:50\n"
    "  rows 5 6 1 2 3 4 5 6 7 8 9 10 11\n"
    "time B\n";

static int parse(const char *text, char letter, TrackLightFile *out, int *bad)
{
    memset(out, 0, sizeof *out);
    return track_light_track_parse(text, strlen(text), "CY1", letter, NODES, out, bad);
}

static void test_the_facts_and_a_time(void)
{
    TrackLightFile f;
    int bad = -1;
    CHECK(parse(FILE_TEXT, 'A', &f, &bad));
    CHECK_EQ_INT(bad, 0);
    CHECK(f.light.tunnel != NULL && f.light.tunnel[1064] == 1 && f.light.tunnel[1171] == 1 && f.light.tunnel[1063] == 0 && f.light.tunnel[1172] == 0);
    CHECK(f.light.tunnel[1] == 0);   /* a hall is not a tunnel flag: it is a lit zone of every time */
    CHECK(f.light.hall != NULL && f.light.hall[1] == 1 && f.light.hall[62] == 1 && f.light.hall[63] == 0 && f.light.hall[1064] == 0);   /* and a roof, which the wet grip takes */
    CHECK_EQ_INT(f.light.snow, 1);
    CHECK_EQ_INT(f.light.snow_map[3], 5);
    CHECK(f.light.from_places);
    CHECK(f.sun.has && f.sun.has_azimuth && f.sun.has_elevation && f.sun.has_shadow);
    CHECK(f.sun.azimuth == 150.0 && f.sun.elevation == 20.0 && f.sun.shadow == 55.0);
    CHECK(f.sun.has_reach && f.sun.reach == 700.0);   /* the optional fourth word */
    CHECK(f.tweaks.look_has_light && f.tweaks.look_light == 104.0 && f.tweaks.look_has_colour);
    int lit = 0, own = 0;
    for (int i = 0; i < f.tweaks.zone_count; i++) {
        lit += f.tweaks.zones[i].lit && f.tweaks.zones[i].from == 1 && f.tweaks.zones[i].to == 62;
        own += !f.tweaks.zones[i].lit && f.tweaks.zones[i].from == 1064 && f.tweaks.zones[i].has_light && f.tweaks.zones[i].light == 90.0;
    }
    CHECK_EQ_INT(lit, 1);
    CHECK_EQ_INT(own, 1);
    double strength, reach;
    float cast[3];
    CHECK_EQ_INT(track_light_tunnel_lamp_at(&f.tweaks, 1100, &strength, cast, &reach), TRACK_LIGHT_TUNNEL_LAMP_STRENGTH | TRACK_LIGHT_TUNNEL_LAMP_REACH);
    CHECK(strength == 220.0 && reach == 2.0);
    CHECK_EQ_INT(f.tweaks.lamp_count, 0);   /* the night's lamp is not here */
    CHECK_EQ_INT(f.tweaks.brightness_count, 0);
    track_light_file_free(&f);
}

/* a lamp's strip: after the colour and the radius, each optional; no strip is mask 0 (the lamp stands where it always did) */
static void test_a_lamps_strip(void)
{
    static const char TEXT[] = "track CY1\ntime A\n  lamp 5 100\n  lamp 6 100 right\n  lamp 7 100 8 p2 p4\n  lamp 8 100 ff0000 road\n  lamp 9 100 ff0000:50 3 p6\n";
    TrackLightFile f;
    CHECK(parse(TEXT, 'A', &f, NULL));
    CHECK_EQ_INT(f.tweaks.lamp_count, 5);
    CHECK_EQ_INT(f.tweaks.lamps[0].mask, 0);
    CHECK_EQ_INT(f.tweaks.lamps[1].mask, 0x03e);
    CHECK_EQ_INT(f.tweaks.lamps[2].mask, 0x01c);
    CHECK_EQ_INT(f.tweaks.lamps[2].radius, 8);
    CHECK_EQ_INT(f.tweaks.lamps[3].mask, 0x043);
    CHECK(f.tweaks.lamps[3].coloured);
    CHECK_EQ_INT(f.tweaks.lamps[4].mask, 0x040);
    CHECK_EQ_INT(f.tweaks.lamps[4].radius, 3);
    track_light_file_free(&f);
}

/* a strip that is a list of points (`p1,p3,p7`, any set, not a run): the masks, and only the marked points of a row take the line */
static void test_a_list_strip_marks_only_its_points(void)
{
    static const char TEXT[] = "track CY1\ntime A\n  lamp 7 100 8 p2,p9\n  brightness 10 20 50 p1,p3,p7\n  tone 30 40 p0,p5,p9 ffe080:50\n  brightness 50 60 25 p10,p0\n";
    TrackLightFile f;
    CHECK(parse(TEXT, 'A', &f, NULL));
    CHECK_EQ_INT(f.tweaks.lamps[0].mask, (1 << 2) | (1 << 9));
    CHECK_EQ_INT(f.tweaks.lamps[0].radius, 8);
    CHECK_EQ_INT(f.tweaks.brightness[0].mask, (1 << 1) | (1 << 3) | (1 << 7));
    CHECK_EQ_INT(f.tweaks.brightness[1].mask, (1 << 10) | 1);   /* any order */
    CHECK_EQ_INT(f.tweaks.tone_runs[0].mask, (1 << 0) | (1 << 5) | (1 << 9));
    TrackNodeLight light = { 0 };
    light.nodes = NODES;
    light.data = malloc((size_t)NODES * TRACK_NODE_LIGHT_POINTS);
    memset(light.data, 200, (size_t)NODES * TRACK_NODE_LIGHT_POINTS);
    track_light_apply(&f.tweaks, &light, 0, 0);
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) {
        CHECK_EQ_INT(light.data[15 * TRACK_NODE_LIGHT_POINTS + p], p == 1 || p == 3 || p == 7 ? 100 : 200);
        CHECK_EQ_INT(light.data[55 * TRACK_NODE_LIGHT_POINTS + p], p == 0 || p == 10 ? 50 : 200);
    }
    track_node_light_free(&light);
    track_light_file_free(&f);
}

/* Studio keeps the lists in the order of their first node (editor/light_track.c light_track_sort: tests/test_editor_light_track.c has the same texts and their sorted forms): the rows
 * the game makes from the sorted file are the rows it makes from the file as it was, with the lines that share nodes and points left in their order */
static void make_rows(const char *text, uint8_t *rows, uint8_t *tone_id, uint16_t *tone_mask)
{
    TrackLightFile f;
    CHECK(parse(text, 'A', &f, NULL));
    TrackNodeLight light = { 0 };
    light.nodes = NODES;
    light.data = malloc((size_t)NODES * TRACK_NODE_LIGHT_POINTS);
    memset(light.data, 200, (size_t)NODES * TRACK_NODE_LIGHT_POINTS);
    track_light_apply(&f.tweaks, &light, 0, 0);
    memcpy(rows, light.data, (size_t)NODES * TRACK_NODE_LIGHT_POINTS);
    memset(tone_id, 0, (size_t)NODES * 4), memset(tone_mask, 0, NODES * sizeof *tone_mask);   /* the tones' numbers follow the order they are met in: compare their colours */
    if (light.tone_id != NULL)
        for (int n = 0; n < NODES; n++) {
            if (light.tone_id[n] == 0) continue;
            const TrackNodeLightTone *t = &light.tone[light.tone_id[n] - 1];
            tone_id[4 * n] = t->rgb[0], tone_id[4 * n + 1] = t->rgb[1], tone_id[4 * n + 2] = t->rgb[2], tone_id[4 * n + 3] = t->percent;
            tone_mask[n] = light.tone_mask[n];
        }
    track_node_light_free(&light);   /* apply gives the light more than these three: the tunnels and halls, the plain rows */
    track_light_file_free(&f);
}

static void test_the_sorted_lists_make_the_same_rows(void)
{
    static const struct { const char *in, *out; } CASES[] = {
        { "track CY1\ntime A\n  brightness 600 800 70\n  brightness 595 599 80\n", "track CY1\ntime A\n  brightness 595 599 80\n  brightness 600 800 70\n" },
        { "track CY1\ntime A\n  tone 600 800 ffe080:50\n  tone 595 599 ff0000:40\n", "track CY1\ntime A\n  tone 595 599 ff0000:40\n  tone 600 800 ffe080:50\n" },
        { "track CY1\ntime A\n  brightness 600 800 70 left\n  brightness 595 650 80 right\n", "track CY1\ntime A\n  brightness 595 650 80 right\n  brightness 600 800 70 left\n" },
        { "track CY1\ntime A\n  tone 600 800 p0,p3 ffe080:50\n  tone 595 650 p1,p5 ff0000:40\n", "track CY1\ntime A\n  tone 600 800 p0,p3 ffe080:50\n  tone 595 650 p1,p5 ff0000:40\n" },   /* a node has one tone: the last line's, whatever its points */
        { "track CY1\ntime A\n  brightness 600 800 70\n  tone 10 20 ffe080:50\n  brightness 5 9 80\n", "track CY1\ntime A\n  brightness 5 9 80\n  tone 10 20 ffe080:50\n  brightness 600 800 70\n" },
        { "track CY1\ntime A\n  brightness 700 710 70\n  brightness 600 800 80\n  brightness 10 20 90\n", "track CY1\ntime A\n  brightness 10 20 90\n  brightness 700 710 70\n  brightness 600 800 80\n" },
        { "track CY1\ntime A\n  brightness 600 800 77\n  brightness 595 650 83\n", "track CY1\ntime A\n  brightness 600 800 77\n  brightness 595 650 83\n" },
    };
    uint8_t *a = malloc((size_t)NODES * TRACK_NODE_LIGHT_POINTS), *b = malloc((size_t)NODES * TRACK_NODE_LIGHT_POINTS), *ia = malloc((size_t)NODES * 4), *ib = malloc((size_t)NODES * 4);
    uint16_t *ma = malloc(NODES * sizeof *ma), *mb = malloc(NODES * sizeof *mb);
    for (size_t c = 0; c < sizeof CASES / sizeof CASES[0]; c++) {
        make_rows(CASES[c].in, a, ia, ma), make_rows(CASES[c].out, b, ib, mb);
        CHECK(memcmp(a, b, (size_t)NODES * TRACK_NODE_LIGHT_POINTS) == 0);
        CHECK(memcmp(ia, ib, (size_t)NODES * 4) == 0 && memcmp(ma, mb, NODES * sizeof *ma) == 0);
    }
    /* what the rule saves: two tones that share nodes give other tones in the other order, so Studio leaves them */
    make_rows("track CY1\ntime A\n  tone 600 800 p0,p3 ffe080:50\n  tone 595 650 p1,p5 ff0000:40\n", a, ia, ma);
    make_rows("track CY1\ntime A\n  tone 595 650 p1,p5 ff0000:40\n  tone 600 800 p0,p3 ffe080:50\n", b, ib, mb);
    CHECK(memcmp(ia, ib, (size_t)NODES * 4) != 0);
    free(a), free(b), free(ia), free(ib), free(ma), free(mb);
}

static void test_the_night_block(void)
{
    TrackLightFile f;
    CHECK(parse(FILE_TEXT, 'N', &f, NULL));
    CHECK(f.sun.has && !f.sun.has_azimuth && f.sun.has_elevation && f.sun.elevation == 10.0 && !f.sun.has_shadow && !f.sun.has_reach);
    CHECK(f.tweaks.look_has_light && f.tweaks.look_light == 115.0 && !f.tweaks.look_has_colour);
    CHECK_EQ_INT(f.tweaks.lamp_count, 1);
    CHECK_EQ_INT(f.tweaks.lamps[0].mask, 0x7c0);   /* the lamp's strip: left */
    CHECK_EQ_INT(f.tweaks.lamps[0].radius, 8);
    CHECK_EQ_INT(f.tweaks.brightness_count, 2);
    CHECK_EQ_INT(f.tweaks.brightness[0].mask, 0x7c0);   /* left: p6..p10 */
    CHECK_EQ_INT(f.tweaks.brightness[1].mask, 0x01c);   /* p2 p4: the points 2..4 */
    CHECK_EQ_INT(f.tweaks.tone_run_count, 1);
    CHECK_EQ_INT(f.tweaks.tone_runs[0].mask, (1 << 0) | (1 << 1) | (1 << 6));   /* road */
    CHECK(f.row_set[5] && f.row_set[6] && !f.row_set[4] && !f.row_set[7]);
    CHECK_EQ_INT(f.light.data[5 * TRACK_NODE_LIGHT_POINTS + 10], 11);
    track_light_file_free(&f);
}

static void test_a_brightness_strip_scales_its_points(void)
{
    TrackLightFile f;
    CHECK(parse(FILE_TEXT, 'N', &f, NULL));
    TrackNodeLight light = { 0 };
    light.nodes = NODES;
    light.data = malloc((size_t)NODES * TRACK_NODE_LIGHT_POINTS);
    memset(light.data, 200, (size_t)NODES * TRACK_NODE_LIGHT_POINTS);
    track_light_apply(&f.tweaks, &light, 0, 0);
    for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) CHECK_EQ_INT(light.data[15 * TRACK_NODE_LIGHT_POINTS + p], p >= 2 && p <= 4 ? 100 : 200);
    CHECK_EQ_INT(light.data[900 * TRACK_NODE_LIGHT_POINTS + 0], 200);   /* left is p6..p10: not the centre */
    CHECK_EQ_INT(light.data[900 * TRACK_NODE_LIGHT_POINTS + 7], 120);
    track_node_light_free(&light);
    track_light_file_free(&f);
}

static void test_a_time_without_a_block_and_another_track(void)
{    {   /* no tunnel fact: no tunnel array (the rows decide) */
        TrackLightFile n;
        CHECK(parse("track CY1\ntunnel 5 9 lit\ntime A\n", 'A', &n, NULL));
        CHECK(n.light.tunnel == NULL);
        track_light_file_free(&n);
    }
    TrackLightFile f;
    CHECK(parse(FILE_TEXT, 'C', &f, NULL));   /* no block: the facts only */
    CHECK(!f.sun.has && f.tweaks.lamp_count == 0 && f.light.tunnel[1100]);
    track_light_file_free(&f);
    int bad = -1;
    memset(&f, 0, sizeof f);
    CHECK(!track_light_track_parse(FILE_TEXT, strlen(FILE_TEXT), "AL1", 'A', NODES, &f, &bad));
    CHECK_EQ_INT(bad, 0);   /* another track's file: no line is bad */
    CHECK(!track_light_track_parse(FILE_TEXT, strlen(FILE_TEXT), "CY1", 'X', NODES, &f, &bad));
}

/* each of these is a bad line, and its number is reported */
static void test_bad_lines(void)
{
    static const struct { const char *text; int line; } BAD[] = {
        { "track CY1\ntime A\n  tunnel_look 1064 1171 90\n", 3 },                     /* a time block cannot make a tunnel */
        { "track CY1\ntunnel 1064 1171\ntime A\n  tunnel_look 1000 1100 90\n", 4 },   /* part of it is not a tunnel */
        { "track CY1\ntime A\n  brightness 1 2 50 shade\n", 3 },                       /* no `shade` */
        { "track CY1\ntime A\n  brightness 1 2 50 p5 p3\n", 3 },                       /* a strip backwards */
        { "track CY1\ntime A\n  brightness 1 2 50 p11\n", 3 },                         /* a point out of the row */
        { "track CY1\ntime A\n  brightness 1 2 50 p1,p11\n", 3 },                     /* a list with a point out of the row */
        { "track CY1\ntime A\n  brightness 1 2 50 p1,,p3\n", 3 },                     /* an empty item */
        { "track CY1\ntime A\n  brightness 1 2 50 p1,3\n", 3 },                       /* an item with no p */
        { "track CY1\ntime A\n  brightness 1 2 50 p1,p3,\n", 3 },                     /* a comma at the end */
        { "track CY1\ntime A\n  tone 1 2 p1,x ffe080:50\n", 3 },                      /* a bad list in a tone */
        { "track CY1\ntime A\n  lamp 5 100 p3,p\n", 3 },                             /* a bad list in a lamp */
        { "track CY1\ntime A\n  lamp 5 100 p3,p4 right\n", 3 },                      /* one strip a lamp */
        { "track CY1\ntime A\n  lamp 5 100 p5 p3\n", 3 },                              /* a lamp's strip backwards */
        { "track CY1\ntime A\n  lamp 5 100 p11\n", 3 },                                /* a point out of the row */
        { "track CY1\ntime A\n  lamp 5 100 left right\n", 3 },                         /* one strip a lamp */
        { "track CY1\ntime A\n  lamp 5 100 left 8\n", 3 },                             /* the strip is the last word */
        { "track CY1\ntime A\n  canyon 1 5\n", 3 },                                    /* the old words are gone */
        { "track CY1\ntime A\n  car_tone ff0000:50\n", 3 },
        { "track CY1\ntime A\ntime A\n", 3 },                                          /* a time once */
        { "track CY1\ntime A\ntunnel 1 5\n", 3 },                                      /* a fact in a block */
        { "track CY1\ntime E\n", 2 },
        { "track CY1\ntime A\n  sun 10 20\n", 3 },
        { "track CY1\ntime A\n  sun 10 20 150\n", 3 },
        { "track CY1\ntime A\n  rows 1 2 1 2 3\n", 3 },
        { "track CY1\ntime A\n  tunnel_look\n", 3 },
        { "track CY1\ntunnel 5 3\n", 2 },
        { "track CY1\nsnow 2\n", 2 },
        { "tunnel 1 5\ntrack CY1\n", 1 },                                              /* the track first */
    };
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) {
        TrackLightFile f;
        int bad = 0;
        CHECK(!parse(BAD[i].text, 'A', &f, &bad));
        CHECK_EQ_INT(bad, BAD[i].line);
    }
    TrackLightFile f;   /* the same line in a time that is not asked for is checked all the same */
    int bad = 0;
    CHECK(!parse("track CY1\ntime B\n  brightness 1 2 50 shade\ntime A\n", 'A', &f, &bad));
    CHECK_EQ_INT(bad, 3);
}

/* the second engine's art lines: a texture's gain and the stretches left as painted; facts, before the first time */
static void test_the_art_lines(void)
{
    TrackLightFile f = { 0 };
    int bad = -1;
    CHECK(parse("track CY1\ntunnel 10 40\ntexture_gain 6 4\ntexture_gain 143 1.5\ntime B\n", 'B', &f, &bad));
    CHECK(f.art.texture_gain[6] == 4.0f && f.art.texture_gain[143] == 1.5f && f.art.texture_gain[7] == 0.0f);
    track_light_file_free(&f);
    CHECK(parse("track CY1\ntexture_gain 39 3 open\ntexture_gain 6 4\ntime B\n", 'B', &f, &bad));
    CHECK(f.art.texture_gain[39] == 3.0f && f.art.texture_open[39] == 1 && f.art.texture_open[6] == 0);
    track_light_file_free(&f);
    /* `night` last: the line is for time N alone */
    CHECK(parse("track CY1\ntexture_gain 9 2.4 night\ntexture_gain 10 2 open night\ntime B\ntime N\n", 'B', &f, &bad));
    CHECK(f.art.texture_gain[9] == 0.0f && f.art.texture_gain[10] == 0.0f && f.art.texture_open[10] == 0);
    track_light_file_free(&f);
    CHECK(parse("track CY1\ntexture_gain 9 2.4 night\ntexture_gain 10 2 open night\ntime B\ntime N\n", 'N', &f, &bad));
    CHECK(f.art.texture_gain[9] == 2.4f && f.art.texture_open[9] == 0 && f.art.texture_gain[10] == 2.0f && f.art.texture_open[10] == 1);
    track_light_file_free(&f);
    static const char *const BAD[] = { "texture_gain 6 2 night open", "texture_gain 6 2 night 3", "texture_gain 6 2 night\ntexture_gain 6 2", "texture_gain 6 2 shut", "texture_gain 6 2 open 3", "texture_gain 6 4 somethinglong", "texture_gain 144 2", "texture_gain 6 0.5", "texture_gain 6 8.5", "texture_gain 6", "texture_gain x 2", "texture_gain 6 2 3",
                                       "texture_gain 6 nan", "texture_gain 3 2\ntexture_gain 3 4", "as_painted 20 30", "time B\ntexture_gain 6 4" };
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) {
        char text[200];
        snprintf(text, sizeof text, "track CY1\n%s\n", BAD[i]);
        TrackLightFile g = { 0 };
        CHECK(!parse(text, 'B', &g, &bad));
    }
}

static void test_over_the_made_light(void)
{
    TrackLightFile f;
    int bad = -1;
    CHECK(parse("track CY1\nover_made\ntime A\n  paint 0 -5 0 0 0 0 0 0 0 0 0 0\n", 'A', &f, &bad));
    CHECK_EQ_INT(f.over_made, 1);
    track_light_file_free(&f);
    CHECK(parse("track CY1\ntime A\n", 'A', &f, &bad));
    CHECK_EQ_INT(f.over_made, 0);
    track_light_file_free(&f);
    CHECK(!parse("track CY1\nover_made yes\ntime A\n", 'A', &f, &bad));
    CHECK_EQ_INT(bad, 2);
    /* over the made light each thing the file writes of the tunnels' look is taken, and only that */
    TrackNodeLight light = { 0 };
    TrackLightTweaks t = { 0 };
    light.look_set = 1, light.look_light = 40.0, light.wall_percent = 90;
    t.wall_percent = 200;
    track_light_apply_over(&t, &light, 0, 0);
    CHECK_EQ_INT(light.wall_percent, 200);
    CHECK_EQ_INT((int)light.look_light, 40);
    t.wall_percent = 0, t.look_has_colour = 1, t.look_cast[0] = 0.5f;
    track_light_apply_over(&t, &light, 0, 0);
    CHECK_EQ_INT(light.wall_percent, 200);
    CHECK_EQ_INT((int)light.look_light, 40);
    CHECK(light.look_cast[0] == 0.5f);
}

static void test_a_look_in_its_forms(void)
{
    static const char TEXT[] = "track CY1\ntunnel 10 20\ntunnel 30 40 lit\ntime N\n  tunnel_look 10 20 lamps 300 ff8000 reach 1.5\n  tunnel_look 30 40 lamps 120\n  tunnel_look lamps 250\n  tunnel_look 67.5 1/0.8/0.15\n";
    TrackLightFile f;
    int bad = 0;
    CHECK(parse(TEXT, 'N', &f, &bad));
    CHECK_EQ_INT(bad, 0);
    double strength, reach;
    float cast[3];
    CHECK(track_light_tunnel_lamp_at(&f.tweaks, 15, &strength, cast, &reach) == (TRACK_LIGHT_TUNNEL_LAMP_STRENGTH | TRACK_LIGHT_TUNNEL_LAMP_COLOUR | TRACK_LIGHT_TUNNEL_LAMP_REACH) && strength == 300.0 && reach == 1.5);
    CHECK(f.tweaks.look_has_light && f.tweaks.look_light == 67.5 && f.tweaks.look_has_colour);
    track_light_file_free(&f);
}

/* a reach is kept without `lamps` on its line: the strength then comes from the default look, else from the code's (no STRENGTH bit) */
static void test_a_reach_without_lamps(void)
{
    static const char TEXT[] = "track CY1\ntunnel 10 20\ntunnel 30 40\ntunnel 50 60 lit\ntime N\n  tunnel_look lamps 100 reach 2\n  tunnel_look 10 20 90 reach 1\n  tunnel_look 30 40 reach 3\n  tunnel_look 50 60 reach 4\n"
                               "time A\n  tunnel_look 50 reach 3\n  tunnel_look 10 20 40\n";
    TrackLightFile f;
    int bad = 0;
    double strength = -1.0, reach = -1.0;
    float cast[3];
    CHECK(parse(TEXT, 'N', &f, &bad));
    CHECK_EQ_INT(bad, 0);
    const int both = TRACK_LIGHT_TUNNEL_LAMP_STRENGTH | TRACK_LIGHT_TUNNEL_LAMP_REACH;
    CHECK(track_light_tunnel_lamp_at(&f.tweaks, 15, &strength, cast, &reach) == both && strength == 100.0 && reach == 1.0);
    CHECK(track_light_tunnel_lamp_at(&f.tweaks, 35, &strength, cast, &reach) == both && strength == 100.0 && reach == 3.0);
    CHECK(track_light_tunnel_lamp_at(&f.tweaks, 55, &strength, cast, &reach) == both && strength == 100.0 && reach == 4.0);
    track_light_file_free(&f);
    CHECK(parse(TEXT, 'A', &f, &bad));
    strength = -1.0, reach = -1.0;
    CHECK(track_light_tunnel_lamp_at(&f.tweaks, 15, &strength, cast, &reach) == TRACK_LIGHT_TUNNEL_LAMP_REACH && strength == -1.0 && reach == 3.0);
    track_light_file_free(&f);
}

/* the walls word: the time's default look takes `walls P` (percent of the road's light, 50..400), alone or after the look; not on a tunnel's own look, not twice with another value */
static void test_the_walls_word(void)
{
    TrackLightFile f;
    int bad = 0;
    CHECK(parse("track CY1\ntunnel 10 20\ntime N\n  tunnel_look 40 walls 100\n", 'N', &f, &bad));
    CHECK_EQ_INT(bad, 0);
    CHECK(f.tweaks.look_has_light && f.tweaks.look_light == 40.0 && f.tweaks.wall_percent == 100);
    track_light_file_free(&f);
    CHECK(parse("track CY1\ntunnel 10 20\ntime N\n  tunnel_look walls 150\n", 'N', &f, &bad));
    CHECK_EQ_INT(bad, 0);
    CHECK(!f.tweaks.look_has_light && f.tweaks.wall_percent == 150);
    track_light_file_free(&f);
    CHECK(parse("track CY1\ntunnel 10 20\ntime N\n  tunnel_look 40\n", 'N', &f, &bad) && f.tweaks.wall_percent == 0);   /* not given: 0, the default 128 */
    track_light_file_free(&f);
    CHECK(parse("track CY1\ntunnel 10 20\ntime N\n  tunnel_look 10 20 40 walls 150\n", 'N', &f, &bad));   /* a tunnel's own look takes walls too */
    CHECK_EQ_INT(bad, 0);
    track_light_file_free(&f);
    static const char *const BAD[] = {
        "track CY1\ntunnel 10 20\ntime N\n  tunnel_look walls 49\n",
        "track CY1\ntunnel 10 20\ntime N\n  tunnel_look walls 401\n",
        "track CY1\ntunnel 10 20\ntime N\n  tunnel_look walls\n",
        "track CY1\ntunnel 10 20\ntime N\n  tunnel_look walls 100\n  tunnel_look walls 120\n",
    };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        bad = 0;
        CHECK(parse(BAD[i], 'N', &f, &bad) == 0 || bad > 0);
        track_light_file_free(&f);
    }
}

/* the sun's numbers are finite: nan and inf pass every range test as false comparisons (the game made no shadow from them, silently) */
static void test_the_sun_is_finite(void)
{
    static const char *const BAD[] = {
        "track CY1\ntime A\n  sun nan 20 55\n", "track CY1\ntime A\n  sun 10 nan 55\n", "track CY1\ntime A\n  sun 10 20 nan\n",
        "track CY1\ntime A\n  sun inf 20 55\n", "track CY1\ntime A\n  sun -inf 20 55\n", "track CY1\ntime A\n  sun 10 20 55 nan\n",
        "track CY1\ntime A\n  sun 10 20 55 inf\n", "track CY1\ntime A\n  sun 10 20 55 NAN\n", "track CY1\ntime A\n  sun 10 inf 55\n",
    };
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) {
        TrackLightFile f;
        int bad = 0;
        CHECK(!parse(BAD[i], 'A', &f, &bad));
        CHECK_EQ_INT(bad, 3);
    }
    TrackLightFile f;
    int bad = -1;
    CHECK(parse("track CY1\ntime A\n  sun -45.5 20 55 700\n", 'A', &f, &bad) && f.sun.azimuth == -45.5 && f.sun.reach == 700.0);
    track_light_file_free(&f);
}

/* a word too long for its buffer is a word all the same: it is not the end of the line (next_word said 0 for both) */
static void test_a_long_word_after_a_line_is_refused(void)
{
    static const char LONG[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";   /* 40 characters */
    static const struct { const char *head, *tail; int line; } CASES[] = {
        { "track CY1 ", "\n", 1 },
        { "track CY1\ntime A ", "\n", 2 },
        { "track CY1\ntunnel 1 5 ", "\n", 2 },
        { "track CY1\ntunnel 1 5 lit ", "\n", 2 },
        { "track CY1\ntime A\n  sun 10 20 55 ", "\n", 3 },
        { "track CY1\ntime A\n  sun 10 20 55 700 ", "\n", 3 },
    };
    for (size_t i = 0; i < sizeof CASES / sizeof *CASES; i++) {
        char text[200];
        snprintf(text, sizeof text, "%s%s%s", CASES[i].head, LONG, CASES[i].tail);
        TrackLightFile f;
        int bad = 0;
        CHECK(!parse(text, 'A', &f, &bad));
        CHECK_EQ_INT(bad, CASES[i].line);
    }
    TrackLightFile f;
    int bad = -1;
    CHECK(parse("track CY1   \ntime A  \n  sun 10 20 55   \n", 'A', &f, &bad));   /* spaces after are nothing */
    track_light_file_free(&f);
}

/* the rows lines of a time may write each node of the track 64 times in all: 100 000 whole-track lines took 5 s to read, now the 65th is refused at once */
static void test_the_rows_lines_have_a_budget(void)
{
    const size_t cap = 100000u * 48u;
    char *text = malloc(cap);
    CHECK(text != NULL);
    size_t len = (size_t)snprintf(text, cap, "track CY1\ntime A\n");
    for (int i = 0; i < 100000; i++) len += (size_t)snprintf(text + len, cap - len, "rows 0 %d 1 2 3 4 5 6 7 8 9 10 11\n", NODES - 1);
    TrackLightFile f;
    int bad = 0;
    CHECK(!track_light_track_parse(text, len, "CY1", 'A', NODES, &f, &bad));
    CHECK_EQ_INT(bad, 2 + 65);   /* the 65th rows line */
    len = (size_t)snprintf(text, cap, "track CY1\ntime A\n");
    for (int i = 0; i < 64; i++) len += (size_t)snprintf(text + len, cap - len, "rows 0 %d 1 2 3 4 5 6 7 8 9 10 11\n", NODES - 1);
    memset(&f, 0, sizeof f);
    bad = -1;
    CHECK(track_light_track_parse(text, len, "CY1", 'A', NODES, &f, &bad));   /* 64 whole-track lines: the budget's edge */
    track_light_file_free(&f);
    len = (size_t)snprintf(text, cap, "track CY1\ntime A\n");
    for (int i = 0; i < 40; i++) len += (size_t)snprintf(text + len, cap - len, "rows 0 %d 1 2 3 4 5 6 7 8 9 10 11\n", NODES - 1);
    len += (size_t)snprintf(text + len, cap - len, "time B\n");
    for (int i = 0; i < 40; i++) len += (size_t)snprintf(text + len, cap - len, "rows 0 %d 1 2 3 4 5 6 7 8 9 10 11\n", NODES - 1);
    memset(&f, 0, sizeof f);
    CHECK(track_light_track_parse(text, len, "CY1", 'B', NODES, &f, &bad));   /* the budget is each time's own */
    track_light_file_free(&f);
    free(text);
}

/* a track's id is a stem, not a path: `../track_light/AL1` would read a file of data/ that is no track's light. The test makes its own data/ in a scratch folder and runs there */
/* a repeated stretch's lights: the game reads the file as the Studio drives it, the copy lit as its original */
static void test_a_repeated_stretch_is_lit_too(void)
{
    static const char base[] = "track CY1\ntunnel 2 5 lit\ntime A\n  tunnel_look 2 5 120\n  brightness 3 9 50\n";
    RoadReshapeList list = { 0 };
    list.splice_count = 1;
    list.splice[0] = (RoadSplice){ 8, 4 };   /* 4..7 again before 8 */
    size_t len = 0;
    char *const text = road_reshape_remap(&list, base, sizeof base - 1, &len);
    CHECK(text != NULL);
    if (text == NULL) return;
    TrackLightFile f = { 0 };
    int bad = 0;
    CHECK(track_light_track_parse(text, len, "CY1", 'A', NODES + 4, &f, &bad));
    if (f.light.hall != NULL) CHECK(f.light.hall[4] && !f.light.hall[6] && f.light.hall[8] && f.light.hall[9] && !f.light.hall[10]);
    CHECK(f.light.hall != NULL && f.tweaks.brightness_count == 1 && f.tweaks.brightness[0].from == 3 && f.tweaks.brightness[0].to == 13);
    track_light_file_free(&f);
    free(text);
}

static void test_a_track_id_is_not_a_path(void)
{
    char cwd[1024], dir[256];
    test_tmp_template(dir, sizeof dir, "tnfs_light_find_XXXXXX");
    CHECK(getcwd(cwd, sizeof cwd) != NULL && mkdtemp(dir) != NULL);
    char path[1024];
    snprintf(path, sizeof path, "%s/data", dir);
    CHECK(mkdir(path, 0700) == 0);
    snprintf(path, sizeof path, "%s/data/track_light", dir);
    CHECK(mkdir(path, 0700) == 0);
    snprintf(path, sizeof path, "%s/data/track_light/AL1.txt", dir);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f != NULL) fputs("track AL1\n", f), fclose(f);
    CHECK(chdir(dir) == 0);
    CHECK(track_light_track_find("AL1", path, sizeof path));
    static const char *const PATHS[] = { "../track_light/AL1", "track_light/../track_light/AL1", "..", "a/b", "a\\b", "", "/AL1", "AL1/.." };
    for (size_t i = 0; i < sizeof PATHS / sizeof *PATHS; i++) CHECK(!track_light_track_find(PATHS[i], path, sizeof path));
    CHECK(track_light_track_find("AL1", path, sizeof path));
    CHECK(chdir(cwd) == 0);
    snprintf(path, sizeof path, "%s/data/track_light/AL1.txt", dir), (void)remove(path);
    snprintf(path, sizeof path, "%s/data/track_light", dir), (void)rmdir(path);
    snprintf(path, sizeof path, "%s/data", dir), (void)rmdir(path);
    (void)rmdir(dir);
}


/* a tunnel mouth's gradient (`tunnel A B gradient N`): the light inside each mouth falls over N nodes, node by node, the same at both mouths and in both directions; 0 is the straight cut as before */
static double look_percent(const TrackNodeLight *light, uint32_t node)
{
    double percent = -1.0;
    float cast[3];
    CHECK(track_node_light_zone_look_blend(light, node, 1.0f, &percent, cast));
    return percent;
}

/* the colour of a tunnel's gradient steps: the time's colour fades with the light over the steps (25, 50, 75 %; 33, 66 % at gradient 2), a tunnel's OWN colour (a `tunnel_look A B` colour) is whole on every step; both
 * mouths. AL3 at day: the colour picked for a tunnel stayed the default's yellow on the steps */
static void check_cast(const TrackNodeLight *light, uint32_t node, float blend, const float full[3])
{
    double percent;
    float cast[3];
    CHECK(track_node_light_zone_look_blend(light, node, 1.0f, &percent, cast));
    for (int k = 0; k < 3; k++) CHECK(cast[k] > 1.0f + (full[k] - 1.0f) * blend - 0.01f && cast[k] < 1.0f + (full[k] - 1.0f) * blend + 0.01f);
}

static void test_gradient_steps_colour(void)
{
    static const char TEXT[] =
        "track CY1\n"
        "tunnel 100 140\n"             /* the time's colour */
        "tunnel 300 340 gradient 2\n"  /* its own colour */
        "time B\n"
        "  tunnel_look 80 0000ff\n"
        "  tunnel_look 300 340 50 ff0000\n";
    TrackLightFile file;
    int bad = -1;
    CHECK(parse(TEXT, 'B', &file, &bad));
    track_light_apply(&file.tweaks, &file.light, 0, 0);
    static const float BLUE[3] = { 0.0f, 0.0f, 1.0f }, RED[3] = { 1.0f, 0.0f, 0.0f };
    for (uint32_t d = 0; d < 3; d++) {
        check_cast(&file.light, 100 + d, (float)(d + 1) / 4.0f, BLUE);   /* the time's: faded with the light */
        check_cast(&file.light, 140 - d, (float)(d + 1) / 4.0f, BLUE);
    }
    check_cast(&file.light, 103, 1.0f, BLUE);
    for (uint32_t d = 0; d < 2; d++) {
        check_cast(&file.light, 300 + d, 1.0f, RED);                     /* its own: whole on every step */
        check_cast(&file.light, 340 - d, 1.0f, RED);
    }
    check_cast(&file.light, 302, 1.0f, RED);
    track_light_file_free(&file);
}

/* AL1 node 1596: a tunnel's gradient steps start from the light of the open road just outside the mouth, not from the time's full light: a shaded road outside gets steps no brighter than it is */
static void test_gradient_starts_at_the_outside_light(void)
{
    static const char TEXT[] =
        "track CY1\n"
        "tunnel 100 140\n"
        "time A\n"
        "  tunnel_look 50\n";
    TrackLightFile file;
    int bad = -1;
    CHECK(parse(TEXT, 'A', &file, &bad));
    track_light_apply(&file.tweaks, &file.light, 0, 0);
    enum { N = 200 };
    uint8_t data[N * TRACK_NODE_LIGHT_POINTS];
    memset(data, 255, sizeof data);
    free(file.light.data);   /* the parse's own rows give way to the stack's */
    file.light.data = data, file.light.nodes = N;
    file.light.open_tunnel = 0;   /* (a made light's: a file's own tunnels start from the open road's light, test_open_tunnel_steps_start_from_the_open_road) */
    CHECK(fabs(look_percent(&file.light, 100) - (100.0 + (50.0 - 100.0) * 0.25)) < 0.01);   /* open road in full light: the time's mean, as before */
    memset(data + 96 * TRACK_NODE_LIGHT_POINTS, 140, 5 * TRACK_NODE_LIGHT_POINTS);   /* nodes 96..100's rows in shade (0.55): the road outside the mouth */
    memset(data + 141 * TRACK_NODE_LIGHT_POINTS, 140, 5 * TRACK_NODE_LIGHT_POINTS);   /* and the other mouth's (141..145) */
    const double outside = 100.0 * 140.0 / 255.0;
    for (uint32_t d = 0; d < 3; d++) {
        CHECK(look_percent(&file.light, 100 + d) <= outside + 1e-6);   /* never brighter than the outside, at either mouth */
        CHECK(look_percent(&file.light, 140 - d) <= outside + 1e-6);
    }
    CHECK(fabs(look_percent(&file.light, 103) - 50.0) < 1e-6);   /* deep in: the tunnel's own */
    file.light.data = NULL;
    track_light_file_free(&file);
}

/* a file's tunnel (open tunnel): its gradient interpolates the look only, from the open road's own light (the time's mean), whatever shade the road has outside: the rows give the shade, the look is a gain */
static void test_open_tunnel_steps_start_from_the_open_road(void)
{
    static const char TEXT[] =
        "track CY1\n"
        "tunnel 100 140\n"
        "time A\n"
        "  tunnel_look 50\n";
    TrackLightFile file;
    int bad = -1;
    CHECK(parse(TEXT, 'A', &file, &bad));
    track_light_apply(&file.tweaks, &file.light, 0, 0);
    CHECK(file.light.open_tunnel == 1);
    enum { N = 200 };
    uint8_t data[N * TRACK_NODE_LIGHT_POINTS];
    memset(data, 255, sizeof data);
    memset(data + 96 * TRACK_NODE_LIGHT_POINTS, 140, 5 * TRACK_NODE_LIGHT_POINTS);   /* the road outside the mouth in shade (0.55) */
    free(file.light.data);
    file.light.data = data, file.light.nodes = N;
    for (uint32_t d = 0; d < 3; d++) {
        const double step = 100.0 - 50.0 * (double)((d + 1) * 100 / 4) / 100.0;
        CHECK(fabs(look_percent(&file.light, 100 + d) - step) < 0.01);
        CHECK(fabs(look_percent(&file.light, 140 - d) - step) < 0.01);
    }
    file.light.data = NULL;
    track_light_file_free(&file);
}

static float mouth_half(void *user, uint32_t tunnel_node, uint32_t outside_node)
{
    (void)user, (void)outside_node;
    return tunnel_node == 100 ? 0.5f : tunnel_node == 140 ? 2.0f : 0.0f;   /* the first mouth's tunnel road half as bright; the other's 2 (clamped: never brighter); a tunnel's inner nodes none */
}

/* a file tunnel's mouths: the open road's N outer steps darken toward the tunnel's road texture, 1 - (1 - ratio) (N + 1 - e) / (N + 1) for the node e out, at both mouths; a ratio over 1 changes nothing; a made light none */
static void test_mouth_darken(void)
{
    static const char TEXT[] = "track CY1\ntunnel 100 140\ntime A\n  tunnel_look 50\n";
    TrackLightFile file;
    int bad = -1;
    CHECK(parse(TEXT, 'A', &file, &bad));
    track_light_apply(&file.tweaks, &file.light, 0, 0);
    enum { N = 200 };
    uint8_t data[N * TRACK_NODE_LIGHT_POINTS];
    memset(data, 200, sizeof data);
    free(file.light.data);
    file.light.data = data, file.light.nodes = N;
    CHECK_EQ_INT(track_node_light_mouth_darken(&file.light, mouth_half, NULL), 3);   /* the first mouth's 3 nodes (the second's ratio is over 1) */
    for (uint32_t e = 1; e <= 3; e++) {
        const double f = 1.0 - 0.5 * (double)(4 - e) / 4.0;
        for (int p = 0; p < TRACK_NODE_LIGHT_POINTS; p++) CHECK_EQ_INT(data[(size_t)(100 - e) * TRACK_NODE_LIGHT_POINTS + (size_t)p], p == 0 || p == 1 || p == 6 ? (int)(200.0 * f + 0.5) : 200);   /* the road's points only; the walls keep theirs */
        CHECK_EQ_INT(data[(size_t)(140 + e) * TRACK_NODE_LIGHT_POINTS], 200);
    }
    CHECK_EQ_INT(track_node_light_at(&file.light, 99, 0), 125);
    CHECK_EQ_INT(track_node_light_at_open(&file.light, 99, 0), 200);   /* the open road's own light: from before the darkening, what a mouth's beam is held at */
    CHECK_EQ_INT(data[(size_t)96 * TRACK_NODE_LIGHT_POINTS], 200);   /* past the steps */
    CHECK_EQ_INT(data[(size_t)100 * TRACK_NODE_LIGHT_POINTS], 200);   /* the tunnel's own */
    file.light.open_tunnel = 0;
    CHECK_EQ_INT(track_node_light_mouth_darken(&file.light, mouth_half, NULL), 0);   /* a made light's tunnel: untouched */
    file.light.data = NULL;
    track_light_file_free(&file);
}

static void test_a_tunnel_mouth_gradient(void)
{
    static const char TEXT[] =
        "track CY1\n"
        "tunnel 100 120\n"             /* the default: 3 nodes */
        "tunnel 300 305 gradient 0\n"  /* a straight cut */
        "tunnel 500 540 gradient 2\n"
        "tunnel 700 703 gradient 3\n"  /* shorter than twice its gradient: the two meet in the middle */
        "tunnel 900 910 lit\n"         /* a hall has no mouth to grade */
        "time A\n"
        "  tunnel_look 50\n"
        "  tunnel_look 500 540 20\n"
        "time B\n"
        "  tunnel_look 50\n";
    TrackLightFile file;
    int bad = -1;
    CHECK(parse(TEXT, 'A', &file, &bad));
    track_light_apply(&file.tweaks, &file.light, 0, 0);
    const TrackNodeLight *const l = &file.light;
    /* the default of 3: 87.5, 75, 62.5 inside the mouth, then the tunnel's 50, falling node by node; the same at the other end */
    CHECK_EQ_INT((int)(look_percent(l, 100) * 10.0 + 0.5), 875);
    CHECK_EQ_INT((int)(look_percent(l, 101) * 10.0 + 0.5), 750);
    CHECK_EQ_INT((int)(look_percent(l, 102) * 10.0 + 0.5), 625);
    CHECK_EQ_INT((int)(look_percent(l, 103) * 10.0 + 0.5), 500);
    for (uint32_t d = 0; d < 5; d++) CHECK(look_percent(l, 100 + d) == look_percent(l, 120 - d));   /* both mouths, both directions */
    for (uint32_t n = 100; n < 110; n++) CHECK(look_percent(l, n + 1) <= look_percent(l, n));   /* monotonic inward */
    /* gradient 0: no step, the tunnel's own look from the first node, as before */
    for (uint32_t n = 300; n <= 305; n++) CHECK(look_percent(l, n) == 50.0 && l->tone_id[n] == 0);
    /* N = 2 over a zone with its own light (20): 1/3 and 2/3 of the way from the open road's 100 */
    CHECK(look_percent(l, 500) > 73.5 && look_percent(l, 500) < 73.7);   /* 100 - 80 * 0.33 */
    CHECK(look_percent(l, 501) > 47.1 && look_percent(l, 501) < 47.3);   /* 100 - 80 * 0.66 */
    CHECK_EQ_INT((int)(look_percent(l, 502) + 0.5), 20);
    CHECK(look_percent(l, 540) == look_percent(l, 500) && look_percent(l, 539) == look_percent(l, 501));
    /* a short tunnel: each node takes the nearer end's step */
    CHECK(look_percent(l, 700) == look_percent(l, 703) && look_percent(l, 701) == look_percent(l, 702));
    CHECK(look_percent(l, 700) > look_percent(l, 701));
    /* the slots are numbered by depth, and are the gradient's ids */
    CHECK(l->tone_id[100] < l->tone_id[101] && l->tone_id[101] < l->tone_id[102] && l->tone_id[102] > 0);
    CHECK((track_node_light_gradient_ids(l) & ((1u << l->tone_id[100]) | (1u << l->tone_id[101]) | (1u << l->tone_id[102]) | (1u << l->tone_id[500]) | (1u << l->tone_id[501]))) == ((1u << l->tone_id[100]) | (1u << l->tone_id[101]) | (1u << l->tone_id[102]) | (1u << l->tone_id[500]) | (1u << l->tone_id[501])));
    /* the open road before each mouth and past the other end: N outer steps (look 3), the share of the way to the tunnel's road surface rising toward the mouth and the blend 1 % (the open road's own look), the same at both ends; nodes
     * past them, a straight cut's and a hall's: nothing */
    for (uint32_t e = 1; e <= 3; e++) {
        const TrackNodeLightTone *const t = &l->tone[l->tone_id[100 - e] - 1];
        CHECK(l->tone_id[100 - e] > 0 && t->look == 3 && t->share == (uint8_t)((4 - e) * 25) && t->blend > 0 && t->blend <= 25);
        CHECK(l->tone_id[120 + e] == l->tone_id[100 - e]);
    }
    CHECK(l->tone[l->tone_id[99] - 1].blend == 1 && l->tone[l->tone_id[98] - 1].blend == 1 && l->tone[l->tone_id[97] - 1].blend == 1);   /* outside the portal the nodes keep the open road's look */
    CHECK(l->tone_id[96] == 0 && l->tone_id[124] == 0 && l->tone_id[299] == 0 && l->tone_id[306] == 0 && l->tone_id[900] == 0 && l->tone_id[905] == 0 && l->tone_id[899] == 0 && l->tone_id[911] == 0);
    CHECK(look_percent(l, 99) < 100.0 && look_percent(l, 99) > look_percent(l, 100) && fabs(look_percent(l, 97) - look_percent(l, 99)) < 0.01);   /* the tunnel's light comes in node by node from the mouth in; outside, the open road's */
    CHECK(track_node_light_gradient_ids(l) & (1u << l->tone_id[99]));
    track_light_file_free(&file);
    /* the same file at another moment: the same steps over that moment's look */
    CHECK(parse(TEXT, 'B', &file, &bad));
    track_light_apply(&file.tweaks, &file.light, 0, 0);
    CHECK(look_percent(&file.light, 500) > 83.4 && look_percent(&file.light, 500) < 83.6);   /* 100 -> the time's 50 at 0.33 (no zone look of its own at B) */
    track_light_file_free(&file);
    /* the 16 slots all used by scene tones and zone looks: no room for the steps, so no gradient (a straight cut), and the file is not refused for it */
    char full[2048] = "track CY1\ntunnel 100 120\ntime A\n";
    for (int i = 1; i <= 14; i++) snprintf(full + strlen(full), sizeof full - strlen(full), "  tone 50 60 %02x0000:50\n", i);
    CHECK(parse(full, 'A', &file, &bad));
    CHECK(file.tweaks.tone_count == 14 && file.tweaks.step_count == 0);
    track_light_apply(&file.tweaks, &file.light, 0, 0);
    CHECK(file.light.tone_id[100] == 0 && track_node_light_gradient_ids(&file.light) == 0);
    track_light_file_free(&file);
    /* the lines that are not */
    const char *const BAD[] = { "track CY1\ntunnel 1 9 lit gradient 2\n", "track CY1\ntunnel 1 9 gradient 9\n", "track CY1\ntunnel 1 9 gradient\n", "track CY1\ntunnel 1 9 gradient 2 3\n", "track CY1\ntunnel 1 9 gradient x\n" };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) CHECK(!parse(BAD[i], 'A', &file, &bad) && bad > 0);
}

/* a track with many tunnels of looks of their own (City 2, Transtropolis): with the second engine every mouth keeps its gradient; with the first the steps past the 16 slots are a straight cut, as before */
static void many_tunnels(char *text, size_t cap, int tunnels, int gradient)
{
    snprintf(text, cap, "track CY1\n");
    for (int i = 0; i < tunnels; i++) snprintf(text + strlen(text), cap - strlen(text), "tunnel %d %d gradient %d\n", 100 + 40 * i, 119 + 40 * i, gradient);
    snprintf(text + strlen(text), cap - strlen(text), "time A\n  tunnel_look 90\n");
    for (int i = 0; i < tunnels; i++) snprintf(text + strlen(text), cap - strlen(text), "  tunnel_look %d %d %d\n", 100 + 40 * i, 119 + 40 * i, 50 + i);
}

static void test_the_second_engine_keeps_every_gradient(void)
{
    static const struct { int tunnels, gradient; } CASES[] = { { 6, 1 }, { 5, 3 } };   /* 18 slots; 35, which fit only with the open road's steps shared */
    for (size_t c = 0; c < sizeof CASES / sizeof CASES[0]; c++) {
        const int tunnels = CASES[c].tunnels, gradient = CASES[c].gradient;
        char text[2048];
        int bad = 0;
        TrackLightFile file;
        many_tunnels(text, sizeof text, tunnels, gradient);
        CHECK(parse(text, 'A', &file, &bad));
        CHECK(file.tweaks.step_count == 0 && file.tweaks.tone_count == tunnels);
        track_light_file_free(&file);
        memset(&file, 0, sizeof file);
        CHECK(track_light_track_parse_engine(text, strlen(text), "CY1", 2, 'A', NODES, &file, &bad));
        CHECK_EQ_INT(file.tweaks.step_count, tunnels * gradient * 4);
        CHECK(file.tweaks.tone_count <= TRACK_NODE_LIGHT_TONES);
        track_light_apply(&file.tweaks, &file.light, 0, 0);
        for (int i = 0; i < tunnels; i++)
            for (int d = 0; d < gradient; d++) {
                const TrackNodeLight *const l = &file.light;
                const int in = l->tone_id[100 + 40 * i + d], out = l->tone_id[99 + 40 * i - d];
                CHECK(in > 0 && in <= l->tone_count && l->tone[in - 1].look == 2 && l->tone[in - 1].light == (float)(50 + i) && l->tone[in - 1].blend == (d + 1) * 100 / (gradient + 1));
                CHECK(out > 0 && out <= l->tone_count && l->tone[out - 1].look == 3 && l->tone[out - 1].share == (gradient - d) * 100 / (gradient + 1));
                CHECK(in > 0 && l->tone_id[119 + 40 * i - d] == in && (track_node_light_gradient_ids(l) >> in & 1u));
            }
        track_light_file_free(&file);
    }
    /* the lines' own slots are 16 with either engine */
    char full[2048] = "track CY1\ntime A\n";
    int bad = 0;
    TrackLightFile file = { 0 };
    for (int i = 1; i <= 17; i++) snprintf(full + strlen(full), sizeof full - strlen(full), "  tone 50 60 %02x0000:50\n", i);
    CHECK(!track_light_track_parse_engine(full, strlen(full), "CY1", 2, 'A', NODES, &file, &bad) && bad == 2 + 17);
}

int main(void)
{
    test_the_second_engine_keeps_every_gradient();
    test_the_art_lines();
    test_over_the_made_light();
    test_mouth_darken();
    test_a_tunnel_mouth_gradient();
    test_gradient_steps_colour();
    test_gradient_starts_at_the_outside_light();
    test_open_tunnel_steps_start_from_the_open_road();
    test_the_facts_and_a_time();
    test_the_night_block();
    test_a_lamps_strip();
    test_a_brightness_strip_scales_its_points();
    test_a_list_strip_marks_only_its_points();
    test_the_sorted_lists_make_the_same_rows();
    test_a_time_without_a_block_and_another_track();
    test_bad_lines();
    test_the_sun_is_finite();
    test_a_long_word_after_a_line_is_refused();
    test_the_rows_lines_have_a_budget();
    test_a_repeated_stretch_is_lit_too();
    test_a_track_id_is_not_a_path();
    test_a_look_in_its_forms();
    test_a_reach_without_lamps();
    test_the_walls_word();
    return TEST_REPORT();
}
