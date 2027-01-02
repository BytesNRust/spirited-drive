/* dep59 step 5 (T3): the rules of a track piece (formats/track_piece.h): the stems it may take, the card's keys in numbers, the files of
 * each stage, which files it may carry, the check of a piece's files and the fingerprint that decides how it races. */
#include "formats/exchange.h"
#include "formats/mod_ini.h"
#include "formats/track_piece.h"
#include "formats/tri.h"
#include "formats/validate.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ModInfo card_of(const char *text)
{
    ModInfo m;
    char why[160];
    CHECK_EQ_INT(mod_ini_parse((const uint8_t *)text, strlen(text), &m, why, sizeof why), 1);
    return m;
}

static int has(const Report *r, const char *id, const char *text)
{
    for (size_t i = 0; i < r->count; i++)
        if (strcmp(r->item[i].limit->id, id) == 0 && (text == NULL || strstr(r->item[i].item, text) != NULL)) return 1;
    return 0;
}

static void test_stems(void)
{
    static const char *const OK[] = { "TURINI", "A", "X1", "ABCDEFG", "T", "BEACH7" };
    static const char *const BAD[] = { "", "turini", "ABCDEFGH", "A/B", "..", "A B", "AL", "CL1", "CY", "TR", "TR8", "TRIANA", "ALPES", "CLIFF", "CYBER" };
    for (size_t i = 0; i < sizeof OK / sizeof OK[0]; i++) CHECK_EQ_INT(track_piece_stem_ok(OK[i]), 1);
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) CHECK_EQ_INT(track_piece_stem_ok(BAD[i]), 0);
}

static void test_spec_defaults_and_values(void)
{
    TrackPieceSpec s;
    Report r;
    report_init(&r);
    ModInfo m = card_of("id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\n");
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
    CHECK_EQ_INT(s.kind, TRACK_KIND_STAGE);
    CHECK_EQ_INT(s.segments, 1);
    CHECK_EQ_INT(s.road, TRACK_ROAD_ASPHALT);
    CHECK_EQ_INT(s.edge, TRACK_EDGE_GRASS);
    CHECK_EQ_INT(s.times, TRACK_TIME_DAY);
    CHECK_EQ_INT(s.times_given, 0);
    CHECK_EQ_INT(s.weathers, TRACK_WEATHER_ALL);
    m = card_of("id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\ntimes=day\nweathers=rain, storm\n");
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
    CHECK_EQ_INT(s.times_given, 1);
    CHECK_EQ_INT(s.weathers, TRACK_WEATHER_RAIN | TRACK_WEATHER_STORM);
    CHECK_EQ_INT(s.traits_from, TRACK_BASE_NONE);
    m = card_of("id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\nkind=stage\nsegments=3\nroad=dirt\nedge=water\ntimes=dawn, day,night\n");
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
    CHECK_EQ_INT(s.segments, 3);
    CHECK_EQ_INT(s.road, TRACK_ROAD_DIRT);
    CHECK_EQ_INT(s.edge, TRACK_EDGE_WATER);
    CHECK_EQ_INT(s.times, TRACK_TIME_DAWN | TRACK_TIME_DAY | TRACK_TIME_NIGHT);
    static const struct { const char *word; TrackBase base; } BASES[] = {
        { "city", TRACK_BASE_CITY }, { "coastal", TRACK_BASE_COASTAL }, { "alpine", TRACK_BASE_ALPINE } };
    for (size_t i = 0; i < sizeof BASES / sizeof BASES[0]; i++) {
        char text[120];
        snprintf(text, sizeof text, "id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\ntraits_from=%s\n", BASES[i].word);
        m = card_of(text);
        CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
        CHECK_EQ_INT(s.traits_from, BASES[i].base);
    }
    CHECK_EQ_INT((int)report_fatal_count(&r), 0);
    report_free(&r);
}

/* looks_like=: the CD track a clone was made from, by whose name the game picks light, lamps and sky: looks only, never in the print */
static void test_spec_looks_like(void)
{
    static const struct { const char *keys, *root; } GOOD[] = {
        { "looks_like=al\n", "AL" }, { "looks_like=cl\n", "CL" }, { "looks_like=cy\n", "CY" },
        { "kind=circuit\nlooks_like=tr1\n", "TR1" }, { "kind=circuit\nlooks_like=tr7\n", "TR7" } };
    Report r;
    report_init(&r);
    for (size_t i = 0; i < sizeof GOOD / sizeof GOOD[0]; i++) {
        char text[160];
        snprintf(text, sizeof text, "id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\n%s", GOOD[i].keys);
        ModInfo m = card_of(text);
        TrackPieceSpec s;
        CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
        CHECK(strcmp(s.looks_like, GOOD[i].root) == 0);
    }
    CHECK_EQ_INT((int)report_fatal_count(&r), 0);
    report_free(&r);
}

/* Lost Vegas is raced at night, and so is a clone of it, whatever hours its card lists (an older clone's lists the day) */
static void test_spec_a_lost_vegas_clone_is_the_nights(void)
{
    static const char *const KEYS[] = { "", "times=dawn,day,dusk\n" };
    Report r;
    report_init(&r);
    for (size_t i = 0; i < 2; i++) {
        char text[160];
        snprintf(text, sizeof text, "id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\nkind=circuit\nlooks_like=tr4\n%s", KEYS[i]);
        ModInfo m = card_of(text);
        TrackPieceSpec s;
        CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
        CHECK_EQ_INT(s.times, TRACK_TIME_NIGHT);
        CHECK_EQ_INT(s.times_given, 1);
    }
    report_free(&r);
}

static void test_spec_refusals(void)
{
    static const struct { const char *keys, *id, *text; } BAD[] = {
        { "type=car\n", "PIECE.TYPE", "not track" },
        { "kind=circuit\nsegments=2\n", "PIECE.SEGMENTS", "a circuit is one piece of road" },
        { "kind=circuit\nlaps=medium\n", "PIECE.LAPS", "laps=medium is not short or long" },
        { "kind=circuit\nlaps=4,8,16\n", "PIECE.LAPS", "laps=4,8,16" },
        { "kind=circuit\ntraits_from=city\n", "PIECE.TRAITS_FROM", "a circuit takes no traits_from" },
        { "kind=rally\n", "PIECE.KIND", "kind=rally" },
        { "segments=0\n", "PIECE.SEGMENTS", "segments=0" },
        { "segments=4\n", "PIECE.SEGMENTS", "segments=4" },
        { "segments=12\n", "PIECE.SEGMENTS", "segments=12" },
        { "traits_from=rusty\n", "PIECE.TRAITS_FROM", "traits_from=rusty is not city, coastal or alpine" },
        { "looks_like=tr8\n", "PIECE.LOOKS_LIKE", "looks_like=tr8" },
        { "looks_like=tr1\n", "PIECE.LOOKS_LIKE", "a stage track looks like al, cl or cy" },
        { "kind=circuit\nlooks_like=al\n", "PIECE.LOOKS_LIKE", "a circuit looks like tr1..tr7" },
        { "road=gravel\n", "PIECE.ROAD", "road=gravel" },
        { "edge=lava\n", "PIECE.EDGE", "edge=lava" },
        { "times=day,day\n", "PIECE.TIMES", "times=day,day" },
        { "times=noon\n", "PIECE.TIMES", "times=noon" },
        { "times=day,\n", "PIECE.TIMES", "times=day," },
        { "weathers=snow\n", "PIECE.WEATHERS", "weathers=snow" },
        { "weathers=fog,fog\n", "PIECE.WEATHERS", "weathers=fog,fog" },
        { "showcase_tint=red\n", "PIECE.TINT", "showcase_tint=red" },
        { "showcase_tint=#12345\n", "PIECE.TINT", "showcase_tint=#12345" },
        { "showcase_tint=#12345G\n", "PIECE.TINT", "#RRGGBB" },
    };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        char text[200];
        snprintf(text, sizeof text, "id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\n%s", BAD[i].keys);
        if (strncmp(BAD[i].keys, "type=car", 8) == 0) snprintf(text, sizeof text, "id=a\nname=A\nversion=1\nstem=TURINI\n%s", BAD[i].keys);
        ModInfo m = card_of(text);
        TrackPieceSpec s;
        Report r;
        report_init(&r);
        CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 0);
        CHECK(has(&r, BAD[i].id, BAD[i].text));
        report_free(&r);
    }
}

static void test_paths_and_ownership(void)
{
    char p[TRACK_PIECE_FILES][TRACK_PIECE_PATH];
    track_piece_paths("TURINI", 2, p);
    CHECK(strcmp(p[0], "SIMDATA/MISC/TURINI2.TRI") == 0 && strcmp(p[1], "SIMDATA/MISC/TURINI2INFO") == 0);
    CHECK(strcmp(p[2], "SIMDATA/ETRACKFM/TURINI2_001.FAM") == 0 && strcmp(p[3], "SIMDATA/GTRACKFM/TURINI2_001.FAM") == 0);
    static const char *const OWNED[] = {
        "SIMDATA/MISC/TURINI1.TRI", "simdata/misc/turini3.tri", "SIMDATA/MISC/TURINI2INFO", "SIMDATA/ETRACKFM/TURINI1_001.FAM",
        "SIMDATA/GTRACKFM/TURINI3_001.FAM", "SIMDATA/NTRACKFM/TURINI1_T01.FAM", "SIMDATA/NTRACKFM/TURINI2_M01.FAM",
        "SIMDATA/NTRACKFM/TURINI3_R01.FAM", "track/TURINI1.txt", "track/turini2m.txt", "track_light/TURINI3.txt",
        "track_masks/TURINI1/lamp.png", "track_masks/TURINI2m/lamp.png" };
    static const char *const NOT[] = {
        "SIMDATA/MISC/TURINI4.TRI", "SIMDATA/MISC/TURINI.TRI", "SIMDATA/MISC/CY1.TRI", "SIMDATA/MISC/TURINI10.TRI", "SIMDATA/MISC/TURINI1.TXT",
        "SIMDATA/ETRACKFM/TURINI1_002.FAM", "SIMDATA/NTRACKFM/TURINI1_X01.FAM", "SIMDATA/CARFAMS/TURINI1.CFM", "track/TURINI4.txt",
        "track/CY1.txt", "track/TURINI1.png", "track/sub/TURINI1.txt", "track_masks/TURINI1.png", "track_masks/TURINI1/a/b.png",
        "track_masks/CY1/lamp.png", "car_masks/TURINI1/x.png", "sounds/TURINI1.wav", "SIMDATA/MISC/OTHER1.TRI" };
    for (size_t i = 0; i < sizeof OWNED / sizeof OWNED[0]; i++) CHECK_EQ_INT(track_piece_owns("TURINI", OWNED[i]), 1);
    for (size_t i = 0; i < sizeof NOT / sizeof NOT[0]; i++) CHECK_EQ_INT(track_piece_owns("TURINI", NOT[i]), 0);
    CHECK_EQ_INT(track_piece_owns("CY", "SIMDATA/MISC/CY1.TRI"), 0);   /* a stem the rules refuse owns nothing */
}

/* a piece of `segments` stages whose files are the bytes `fill`: files that are present, not good ones (the check's own limits are validate_file's) */
static void add_stages(FileSet *set, const char *stem, int segments, int skip_path)
{
    static const uint8_t BYTES[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    int index = 0;
    for (int stage = 1; stage <= segments; stage++) {
        char p[TRACK_PIECE_FILES][TRACK_PIECE_PATH];
        track_piece_paths(stem, stage, p);
        for (int i = 0; i < TRACK_PIECE_FILES; i++, index++)
            if (index != skip_path) CHECK_EQ_INT(fileset_add(set, p[i], BYTES, sizeof BYTES), 1);
    }
}

static void count_feed(void *ctx, const void *data, size_t size)
{
    (void)data;
    *(size_t *)ctx += size;
}

static void test_spec_of_a_circuit(void)
{
    static const struct { const char *keys; TrackLaps laps; } GOOD[] = {
        { "kind=circuit\n", TRACK_LAPS_LONG }, { "kind=circuit\nlaps=long\n", TRACK_LAPS_LONG },
        { "kind=circuit\nlaps=short\nsegments=1\n", TRACK_LAPS_SHORT } };
    for (size_t i = 0; i < sizeof GOOD / sizeof GOOD[0]; i++) {
        char text[160];
        snprintf(text, sizeof text, "id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\n%s", GOOD[i].keys);
        ModInfo m = card_of(text);
        TrackPieceSpec s;
        Report r;
        report_init(&r);
        CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
        CHECK_EQ_INT(s.kind, TRACK_KIND_CIRCUIT);
        CHECK_EQ_INT(s.laps, GOOD[i].laps);
        report_free(&r);
    }
}

/* a TRI of `segments` terrain strips that says it is a circuit of `circuit` of them (0: a stage); no CD files needed */
static uint8_t *make_tri(uint16_t circuit, uint32_t segments, size_t *size)
{
    uint8_t *header = calloc(1, TRI_HEADER_SIZE), descriptors[TRI_DESCRIPTOR_SIZE] = { 0 };
    uint8_t *scenery = calloc(1, TRI_SCENERY_NARROW * TRI_SCENERY_SIZE), *terrain = calloc(segments, TRI_SEGMENT_SIZE);
    header[0] = TRI_VERSION;
    header[4] = (uint8_t)circuit, header[5] = (uint8_t)(circuit >> 8);
    memset(scenery, 0xff, TRI_SCENERY_NARROW * TRI_SCENERY_SIZE);
    for (uint32_t i = 0; i < segments; i++) {
        uint8_t *seg = terrain + i * TRI_SEGMENT_SIZE;
        memcpy(seg, "TRKD", 4);
        const uint32_t length = TRI_SEGMENT_SIZE - 12;
        seg[4] = (uint8_t)length, seg[5] = (uint8_t)(length >> 8);
    }
    const TriParts parts = { header, descriptors, 1, scenery, terrain, segments, NULL, 0 };
    uint8_t *file = malloc(tri_write_size(&parts));
    CHECK_EQ_INT(tri_write(&parts, file, tri_write_size(&parts), size), TRI_OK);
    free(header), free(scenery), free(terrain);
    return file;
}

/* what the check says of the ring rule for a circuit piece with this TRI (the other files are junk, refused on their own) */
static int ring_refused(uint16_t circuit, uint32_t segments)
{
    ModInfo m = card_of("id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\nkind=circuit\n");
    FileSet set;
    Report r;
    fileset_init(&set);
    report_init(&r);
    size_t size = 0;
    uint8_t *tri = make_tri(circuit, segments, &size);
    CHECK_EQ_INT(fileset_add(&set, "SIMDATA/MISC/TURINI1.TRI", tri, size), 1);
    add_stages(&set, "TURINI", 1, 0);
    track_piece_check(&m, &set, NULL, &r);
    const int refused = has(&r, "PIECE.RING", "SIMDATA/MISC/TURINI1.TRI");
    free(tri);
    report_free(&r);
    fileset_free(&set);
    return refused;
}

static void test_a_circuit_is_a_ring(void)
{
    CHECK_EQ_INT(ring_refused(16, 16), 0);
    CHECK_EQ_INT(ring_refused(0, 16), 1);    /* a stage's file called a circuit */
    CHECK_EQ_INT(ring_refused(8, 16), 1);    /* a ring that does not close where the road ends */
    CHECK_EQ_INT(ring_refused(12, 12), 1);   /* not a power of two: the game could not mask its nodes */
}

static void test_laps_in_the_fingerprint(void)
{
    FileSet set;
    fileset_init(&set);
    add_stages(&set, "TURINI", 1, -1);
    TrackPieceSpec s = { .kind = TRACK_KIND_CIRCUIT, .segments = 1, .times = TRACK_TIME_DAY, .laps = TRACK_LAPS_LONG };
    const uint32_t long_laps = track_piece_fingerprint(&s, "TURINI", &set);
    size_t bytes = 0;
    CHECK_EQ_INT(track_piece_stream(&s, "TURINI", &set, count_feed, &bytes), 1);
    CHECK_EQ_INT((int)bytes, 8 + 4);   /* the default adds no byte */
    s.laps = TRACK_LAPS_SHORT;
    CHECK(track_piece_fingerprint(&s, "TURINI", &set) != long_laps);
    fileset_free(&set);
}

/* port (studio P7): a circuit may carry a second road, the one its rally races (Rusty Springs' TR5), as the files of stage 2 */
static void test_a_circuits_rally_road(void)
{
    ModInfo m = card_of("id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\nkind=circuit\n");
    TrackPieceSpec s;
    Report r;
    FileSet set;
    fileset_init(&set);
    report_init(&r);
    add_stages(&set, "TURINI", 1, -1);
    track_piece_check(&m, &set, &s, &r);
    CHECK_EQ_INT(s.rally_road, 0);
    report_free(&r);
    const uint32_t alone = track_piece_fingerprint(&s, "TURINI", &set);
    size_t fed = 0;

    char p[TRACK_PIECE_FILES][TRACK_PIECE_PATH];
    track_piece_paths("TURINI", TRACK_PIECE_RALLY_STAGE, p);
    size_t size = 0;
    uint8_t *tri = make_tri(0, 16, &size);   /* not a ring: refused */
    CHECK_EQ_INT(fileset_add(&set, p[0], tri, size), 1);
    free(tri);
    report_init(&r);
    CHECK_EQ_INT(track_piece_check(&m, &set, &s, &r), 0);
    CHECK_EQ_INT(s.rally_road, 1);
    CHECK(has(&r, "PIECE.RING", p[0]));
    for (int i = 1; i < TRACK_PIECE_FILES; i++) CHECK(has(&r, "PIECE.FILE_MISSING", p[i]));   /* a rally road is a whole one */
    report_free(&r);

    CHECK(track_piece_fingerprint(&s, "TURINI", &set) != alone);   /* it races differently, */
    CHECK_EQ_INT(track_piece_stream(&s, "TURINI", &set, count_feed, &fed), 1);
    CHECK_EQ_INT((int)fed, (int)(8 + size + 4));
    char light[TRACK_PIECE_PATH];
    track_piece_light_path("TURINI", TRACK_PIECE_RALLY_STAGE, light);
    CHECK_EQ_INT(fileset_add(&set, light, (const uint8_t *)"tunnel 1 2\n", 11), 1);
    fed = 0;
    CHECK_EQ_INT(track_piece_stream(&s, "TURINI", &set, count_feed, &fed), 1);
    CHECK_EQ_INT((int)fed, (int)(8 + size + 4 + 6));   /* its grip lines too */

    s.kind = TRACK_KIND_STAGE;   /* a stage's piece of one segment keeps the print it had, whatever else lies in it */
    fed = 0;
    CHECK_EQ_INT(track_piece_stream(&s, "TURINI", &set, count_feed, &fed), 1);
    CHECK_EQ_INT((int)fed, 8 + 4);
    fileset_free(&set);
}

static void test_check_looks_for_every_file(void)
{
    ModInfo m = card_of("id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\nsegments=2\n");
    FileSet set;
    Report r;
    fileset_init(&set);
    report_init(&r);
    CHECK_EQ_INT(track_piece_check(&m, &set, NULL, &r), 0);   /* nothing there: all eight are missing */
    int missing = 0;
    for (size_t i = 0; i < r.count; i++) missing += strcmp(r.item[i].limit->id, "PIECE.FILE_MISSING") == 0;
    CHECK_EQ_INT(missing, 8);
    report_free(&r);
    fileset_free(&set);

    fileset_init(&set);
    report_init(&r);
    add_stages(&set, "TURINI", 2, 4);   /* the second stage's TRI (the fifth file) left out */
    CHECK_EQ_INT(track_piece_check(&m, &set, NULL, &r), 0);
    CHECK(has(&r, "PIECE.FILE_MISSING", "SIMDATA/MISC/TURINI2.TRI"));
    CHECK(!has(&r, "PIECE.FILE_MISSING", "TURINI1"));
    report_free(&r);
    fileset_free(&set);
}

static void test_check_stops_at_a_card_that_is_not_good(void)
{
    ModInfo m = card_of("id=a\nname=A\nversion=1\ntype=track\nstem=CYBER\nkind=rally\n");
    FileSet set;
    Report r;
    fileset_init(&set);
    report_init(&r);
    CHECK_EQ_INT(track_piece_check(&m, &set, NULL, &r), 0);
    CHECK(has(&r, "PIECE.KIND", NULL) && has(&r, "PIECE.STEM", "CYBER"));
    CHECK(!has(&r, "PIECE.FILE_MISSING", NULL));   /* no files looked for */
    report_free(&r);
    fileset_free(&set);
}

static void test_fingerprint(void)
{
    ModInfo m = card_of("id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\nsegments=2\n");
    TrackPieceSpec s;
    Report r;
    report_init(&r);
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
    report_free(&r);
    FileSet set;
    fileset_init(&set);
    CHECK_EQ_INT((int)track_piece_fingerprint(&s, "TURINI", &set), 0);   /* a TRI missing */
    add_stages(&set, "TURINI", 2, -1);
    const uint32_t a = track_piece_fingerprint(&s, "TURINI", &set);
    CHECK(a != 0);
    CHECK(track_piece_fingerprint(&s, "TURINI", &set) == a);   /* stable */
    TrackPieceSpec dirt = s;
    dirt.road = TRACK_ROAD_DIRT;
    CHECK(track_piece_fingerprint(&dirt, "TURINI", &set) != a);   /* the card's options count */
    TrackPieceSpec edge = s;
    edge.edge = TRACK_EDGE_GRAVEL;
    CHECK(track_piece_fingerprint(&edge, "TURINI", &set) != a);
    TrackPieceSpec times = s;
    times.times = TRACK_TIME_NIGHT;
    CHECK(track_piece_fingerprint(&times, "TURINI", &set) == a);   /* the hours do not change how it races */
    TrackPieceSpec based = s;
    based.traits_from = TRACK_BASE_COASTAL;
    CHECK(track_piece_fingerprint(&based, "TURINI", &set) != a);   /* traffic and ground: it races differently */
    size_t fed = 0;   /* a card without traits_from= feeds what it always did (the two TRIs and four bytes), so its print stays */
    CHECK_EQ_INT(track_piece_stream(&s, "TURINI", &set, count_feed, &fed), 1);
    CHECK_EQ_INT((int)fed, 2 * 8 + 4);
    fed = 0;
    CHECK_EQ_INT(track_piece_stream(&based, "TURINI", &set, count_feed, &fed), 1);
    CHECK_EQ_INT((int)fed, 2 * 8 + 5);
    fileset_free(&set);

    FileSet other;   /* one byte of the first TRI changed */
    fileset_init(&other);
    char p[TRACK_PIECE_FILES][TRACK_PIECE_PATH];
    static const uint8_t SAME[8] = { 1, 2, 3, 4, 5, 6, 7, 8 }, CHANGED[8] = { 1, 2, 3, 4, 5, 6, 7, 9 };
    for (int stage = 1; stage <= 2; stage++) {
        track_piece_paths("TURINI", stage, p);
        CHECK_EQ_INT(fileset_add(&other, p[0], stage == 1 ? CHANGED : SAME, 8), 1);
    }
    CHECK(track_piece_fingerprint(&s, "TURINI", &other) != a);
    fileset_free(&other);
}

/* police_car=: the added cars the police of a track look like, ids after commas; kept as written, not in the print */
static void test_the_police_cars(void)
{
    static const char HEAD[] = "id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\n";
    static const struct { const char *line, *kept, *finding; } CASES[] = {
        { "police_car=cop-a\n", "cop-a", NULL },
        { "police_car=cop-a,cop-b,c,d\n", "cop-a,cop-b,c,d", NULL },
        { "", "", NULL },
        { "police_car=cop-a,\n", "", "police_car=cop-a, is not" },
        { "police_car=a,,b\n", "", "police_car=a,,b is not" },
        { "police_car=Cop\n", "", "police_car=Cop is not" },
        { "police_car=a,b,c,d,e\n", "", "police_car=a,b,c,d,e is not" },
        { "police_car=abcdefghijklmnopqrstuvwxyz0123456\n", "", "is not" },
        { "kind=circuit\npolice_car=cop-a\n", "cop-a", NULL },
    };
    for (size_t i = 0; i < sizeof CASES / sizeof CASES[0]; i++) {
        ModInfo m;
        TrackPieceSpec s;
        Report r;
        char text[320], why[160];
        snprintf(text, sizeof text, "%s%s", HEAD, CASES[i].line);
        CHECK_EQ_INT(mod_ini_parse((const uint8_t *)text, strlen(text), &m, why, sizeof why), 1);
        report_init(&r);
        CHECK_EQ_INT(track_piece_spec(&m, &s, &r), CASES[i].finding == NULL);
        if (CASES[i].finding == NULL) CHECK(strcmp(s.police_car, CASES[i].kept) == 0);
        else CHECK(has(&r, "PIECE.KEYS", CASES[i].finding));
        report_free(&r);
    }
}

/* P2: the traits keys of an added track's card: yes/no words and the ground's; none given, none set */
static void test_the_traits_keys(void)
{
    static const char HEAD[] = "id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\n";
    ModInfo m;
    TrackPieceSpec s;
    Report r;
    char text[320], why[160];
    snprintf(text, sizeof text, "%straffic=yes\npolice=no\nground=sand\nsound_gravel=no\nsound_water=yes\nrally_dust=no\n", HEAD);
    CHECK_EQ_INT(mod_ini_parse((const uint8_t *)text, strlen(text), &m, why, sizeof why), 1);
    report_init(&r);
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
    CHECK_EQ_INT(s.keys.traffic, TRACK_KEY_YES);
    CHECK_EQ_INT(s.keys.police, TRACK_KEY_NO);
    CHECK_EQ_INT(s.keys.ground, TRACK_KEY_GROUND_SAND);
    CHECK_EQ_INT(s.keys.sound_gravel, TRACK_KEY_NO);
    CHECK_EQ_INT(s.keys.sound_water, TRACK_KEY_YES);
    CHECK_EQ_INT(s.keys.rally_dust, TRACK_KEY_NO);
    report_free(&r);
    CHECK_EQ_INT(mod_ini_parse((const uint8_t *)HEAD, strlen(HEAD), &m, why, sizeof why), 1);
    report_init(&r);
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
    CHECK_EQ_INT(s.keys.traffic + s.keys.police + s.keys.ground + s.keys.sound_gravel + s.keys.sound_water + s.keys.rally_dust, 0);
    report_free(&r);
    static const struct { const char *lines, *says; } BAD[] = {
        { "traffic=maybe\n", "traffic=maybe is not yes or no" },
        { "police=1\n", "police=1 is not yes or no" },
        { "ground=snow\n", "ground=snow is not verge, dirt, sand or grass" },
    };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        snprintf(text, sizeof text, "%s%s", HEAD, BAD[i].lines);
        CHECK_EQ_INT(mod_ini_parse((const uint8_t *)text, strlen(text), &m, why, sizeof why), 1);
        report_init(&r);
        CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 0);
        CHECK(has(&r, "PIECE.KEYS", BAD[i].says));
        report_free(&r);
    }
    /* a circuit may ask for traffic and police (the game heeds them in Restomod, off the network) */
    snprintf(text, sizeof text, "%skind=circuit\ntraffic=yes\npolice=yes\n", HEAD);
    CHECK_EQ_INT(mod_ini_parse((const uint8_t *)text, strlen(text), &m, why, sizeof why), 1);
    report_init(&r);
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
    CHECK_EQ_INT(s.keys.traffic, TRACK_KEY_YES);
    CHECK_EQ_INT(s.keys.police, TRACK_KEY_YES);
    report_free(&r);
}

/* P2: each key set changes the print and feeds a tagged pair; none set, the print is the one it was */
static void test_the_keys_in_the_print(void)
{
    TrackPieceSpec s = { .segments = 2 };
    FileSet set;
    fileset_init(&set);
    add_stages(&set, "TURINI", 2, -1);
    const uint32_t a = track_piece_fingerprint(&s, "TURINI", &set);
    TrackPieceSpec k[6] = { s, s, s, s, s, s };
    k[0].keys.traffic = TRACK_KEY_YES, k[1].keys.police = TRACK_KEY_YES, k[2].keys.ground = TRACK_KEY_GROUND_VERGE;
    k[3].keys.sound_gravel = TRACK_KEY_YES, k[4].keys.sound_water = TRACK_KEY_YES, k[5].keys.rally_dust = TRACK_KEY_YES;
    uint32_t prints[6];
    for (int i = 0; i < 6; i++) {
        size_t fed = 0;
        CHECK_EQ_INT(track_piece_stream(&k[i], "TURINI", &set, count_feed, &fed), 1);
        CHECK_EQ_INT((int)fed, 2 * 8 + 4 + 2);
        prints[i] = track_piece_fingerprint(&k[i], "TURINI", &set);
        CHECK(prints[i] != a);
        for (int j = 0; j < i; j++) CHECK(prints[i] != prints[j]);   /* one key is not taken for another */
    }
    TrackPieceSpec no = s;
    no.keys.traffic = TRACK_KEY_NO;
    CHECK(track_piece_fingerprint(&no, "TURINI", &set) != prints[0]);
    fileset_free(&set);
}

/* P12: where an added stage starts and finishes and where either kind takes its split times: numbers, none given, none set */
static void test_the_line_keys(void)
{
    static const char HEAD[] = "id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\n";
    TrackPieceSpec s;
    Report r;
    char text[320];
    snprintf(text, sizeof text, "%sstart=500\nrun_off=90\nsplits=10,25,60,99\n", HEAD);
    ModInfo m = card_of(text);
    report_init(&r);
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
    CHECK_EQ_INT(s.keys.start, 500);
    CHECK_EQ_INT(s.keys.run_off, 90);
    CHECK_EQ_INT(s.keys.splits[0] * 1000000 + s.keys.splits[1] * 10000 + s.keys.splits[2] * 100 + s.keys.splits[3], 10256099);
    report_free(&r);
    m = card_of(HEAD);
    report_init(&r);
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);
    CHECK_EQ_INT(s.keys.start + s.keys.run_off + s.keys.splits[0] + s.keys.splits[3], 0);
    report_free(&r);
    static const struct { const char *lines, *says; } BAD[] = {
        { "start=31\n", "start=31 is not a point from 32 to 2000" },
        { "start=2001\n", "start=2001" },
        { "start=40x\n", "start=40x" },
        { "run_off=59\n", "run_off=59 is not a number of points from 60 to 2000" },
        { "run_off=-90\n", "run_off=-90" },
        { "splits=20,40,60\n", "is not four percentages" },
        { "splits=20,40,60,80,90\n", "is not four percentages" },
        { "splits=20,20,60,80\n", "is not four percentages" },
        { "splits=0,40,60,80\n", "is not four percentages" },
        { "splits=20,40,60,100\n", "is not four percentages" },
        { "kind=circuit\nstart=40\n", "a circuit takes no start" },
        { "kind=circuit\nrun_off=90\n", "a circuit takes no run_off" },
    };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        snprintf(text, sizeof text, "%s%s", HEAD, BAD[i].lines);
        m = card_of(text);
        report_init(&r);
        CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 0);
        CHECK(has(&r, "PIECE.KEYS", BAD[i].says));
        report_free(&r);
    }
    snprintf(text, sizeof text, "%skind=circuit\nsplits=20,40,60,80\n", HEAD);
    m = card_of(text);
    report_init(&r);
    CHECK_EQ_INT(track_piece_spec(&m, &s, &r), 1);   /* a circuit's lap takes them too */
    report_free(&r);
}

/* whether the check says the road of one 512-segment stage (2048 points) has no room for these lines */
static int road_refused(const char *lines)
{
    char text[200];
    snprintf(text, sizeof text, "id=a\nname=A\nversion=1\ntype=track\nstem=TURINI\n%s", lines);
    ModInfo m = card_of(text);
    FileSet set;
    Report r;
    fileset_init(&set);
    report_init(&r);
    size_t size = 0;
    uint8_t *tri = make_tri(0, 512, &size);
    CHECK_EQ_INT(fileset_add(&set, "SIMDATA/MISC/TURINI1.TRI", tri, size), 1);
    add_stages(&set, "TURINI", 1, 0);
    track_piece_check(&m, &set, NULL, &r);
    const int refused = has(&r, "PIECE.KEYS", "TURINI1");
    free(tri);
    report_free(&r);
    fileset_free(&set);
    return refused;
}

/* P12: the race must have road between its start and its finish */
static void test_the_lines_fit_the_road(void)
{
    CHECK_EQ_INT(road_refused(""), 0);
    CHECK_EQ_INT(road_refused("start=1000\n"), 0);
    CHECK_EQ_INT(road_refused("start=1864\n"), 0);   /* 2048 - 181 - 3 */
    CHECK_EQ_INT(road_refused("start=1865\n"), 1);
    CHECK_EQ_INT(road_refused("run_off=2000\n"), 0);   /* 48 points are left, past the CD's front row */
    CHECK_EQ_INT(road_refused("run_off=2000\nstart=46\n"), 1);
    CHECK_EQ_INT(road_refused("start=1900\nrun_off=60\n"), 0);
}

/* P12: each line key changes the print; none set, it is the one it was */
static void test_the_line_keys_in_the_print(void)
{
    TrackPieceSpec s = { .segments = 1 };
    FileSet set;
    fileset_init(&set);
    add_stages(&set, "TURINI", 1, -1);
    TrackPieceSpec k[3] = { s, s, s };
    k[0].keys.start = 90, k[1].keys.run_off = 90;
    memcpy(k[2].keys.splits, (const uint8_t[4]){ 10, 30, 50, 90 }, 4);
    static const size_t BYTES[3] = { 3, 3, 5 };   /* a tag and the value */
    uint32_t prints[3];
    for (int i = 0; i < 3; i++) {
        size_t fed = 0;
        CHECK_EQ_INT(track_piece_stream(&k[i], "TURINI", &set, count_feed, &fed), 1);
        CHECK_EQ_INT((int)fed, (int)(8 + 4 + BYTES[i]));
        prints[i] = track_piece_fingerprint(&k[i], "TURINI", &set);
        CHECK(prints[i] != track_piece_fingerprint(&s, "TURINI", &set));
        for (int j = 0; j < i; j++) CHECK(prints[i] != prints[j]);
    }
    fileset_free(&set);
}

/* the stream's size with `text` as stage 1's light file (NULL: none) and its print into *print */
static size_t streamed_with_light(const char *path, const char *text, uint32_t *print)
{
    TrackPieceSpec s = { .segments = 1 };
    FileSet set;
    fileset_init(&set);
    add_stages(&set, "TURINI", 1, -1);
    if (text != NULL) CHECK_EQ_INT(fileset_add(&set, path, (const uint8_t *)text, strlen(text)), 1);
    size_t fed = 0;
    CHECK_EQ_INT(track_piece_stream(&s, "TURINI", &set, count_feed, &fed), 1);
    *print = track_piece_fingerprint(&s, "TURINI", &set);
    fileset_free(&set);
    return fed;
}

/* The tunnel and snow lines of a stage's light file change the grip, so they are in the print; the looks of the light are not, and without
 * those lines it is the one it was. */
static void test_the_light_facts_in_the_print(void)
{
    static const char *const PATH = "track_light/TURINI1.txt";
    uint32_t none, looks, tunnel, other, snow, lit, graded, map;
    const size_t bare = streamed_with_light(PATH, NULL, &none);
    CHECK_EQ_INT((int)streamed_with_light(PATH, "track TURINI1\n# tunnel 1 2\ntime D\n  tunnel_look 45 1/0.6/0.2\n  lamp 3 1\nsnow_tone 1\n", &looks), (int)bare);
    CHECK(looks == none);
    CHECK_EQ_INT((int)streamed_with_light(PATH, "track TURINI1\nsnow 0\n", &lit), (int)bare);   /* changes no grip */
    CHECK(lit == none);
    CHECK_EQ_INT((int)streamed_with_light(PATH, "track TURINI1\ntunnel 40 60\n", &tunnel), (int)bare + 6);
    CHECK(tunnel != none);
    CHECK_EQ_INT((int)streamed_with_light(PATH, "tunnel 40 60 lit\n", &lit), (int)bare + 6);   /* a lit hall is roofed: dry */
    CHECK(lit != none && lit != tunnel);   /* a plain tunnel also takes the road's own roof away, a hall does not */
    CHECK_EQ_INT((int)streamed_with_light(PATH, "track TURINI1\r\n  tunnel 40 60 gradient 3   # mouths\r\n", &graded), (int)bare + 6);
    CHECK(graded == tunnel);   /* how the light falls over the mouths is a look */
    streamed_with_light("TRACK_LIGHT/TURINI1.TXT", "tunnel 40 60\n", &graded);
    CHECK(graded == tunnel);   /* any case, as the overlay takes it */
    streamed_with_light(PATH, "tunnel 40 61\n", &other);
    CHECK(other != tunnel);
    CHECK_EQ_INT((int)streamed_with_light(PATH, "snow 1\n", &snow), (int)bare + 6);
    CHECK(snow != none && snow != tunnel);
    CHECK_EQ_INT((int)streamed_with_light(PATH, "snow 1\nsnow_map 3 7\n", &map), (int)bare + 12);
    CHECK(map != snow);
    CHECK_EQ_INT((int)streamed_with_light("track_light/OTHER1.txt", "tunnel 40 60\n", &other), (int)bare);
}

/* port (newcomer pains): a showcase_tint that is not #RRGGBB is a fatal PIECE.TINT, so the piece is refused before any file is looked at */
static void test_a_bad_tint_is_refused(void)
{
    static const char *const TEXT = "id=bad-tint\nname=Bad\nversion=0.1\ntype=track\nstem=TINTY\nkind=stage\nsegments=1\n"
                                     "road=asphalt\nedge=grass\nshowcase_tint=orange\n";
    ModInfo card;
    char why[160];
    CHECK_EQ_INT(mod_ini_parse((const uint8_t *)TEXT, strlen(TEXT), &card, why, sizeof why), 1);
    FileSet set;
    fileset_init(&set);
    Report r;
    report_init(&r);
    CHECK_EQ_INT(track_piece_check(&card, &set, NULL, &r), 0);
    int found = 0;
    for (size_t i = 0; i < r.count; i++)
        if (strcmp(r.item[i].limit->id, "PIECE.TINT") == 0) found = r.item[i].limit->fatal;
    CHECK_EQ_INT(found, 1);
    report_free(&r);
    fileset_free(&set);
}

int main(void)
{
    test_a_bad_tint_is_refused();
    test_the_traits_keys();
    test_the_police_cars();
    test_the_keys_in_the_print();
    test_the_line_keys();
    test_the_lines_fit_the_road();
    test_the_line_keys_in_the_print();
    test_the_light_facts_in_the_print();
    test_stems();
    test_spec_defaults_and_values();
    test_spec_looks_like();
    test_spec_a_lost_vegas_clone_is_the_nights();
    test_spec_refusals();
    test_paths_and_ownership();
    test_check_looks_for_every_file();
    test_check_stops_at_a_card_that_is_not_good();
    test_fingerprint();
    test_spec_of_a_circuit();
    test_a_circuit_is_a_ring();
    test_laps_in_the_fingerprint();
    test_a_circuits_rally_road();
    return TEST_REPORT();
}
