/* dep59 step 5, T1: what the race reads from the track index, as traits (game/race/track_traits.h). The factory tracks' traits must
 * give, for every index and variant, exactly what today's expressions give: each check below copies one of them from its site. */
#include "game/race/track_traits.h"
#include "tests/test.h"

#include <string.h>

/* today's expressions, copied from their sites (T2 replaces each with the trait) */
static int ground_today(int track, int variant)   /* race_state.c:38-53 race_surfaces_init */
{
    if (track == 2 && variant == 2) return TRACK_GROUND_DIRT;
    if (track >= 4) return TRACK_GROUND_GRASS;
    if (track == 3) return TRACK_GROUND_SAND;
    return TRACK_GROUND_VERGE;
}
static int circuit_today(int track) { return track > 2; }      /* car_engine.c:87, ai_setup.c:99, race_splits.c:179, race_results.c:121 */
static int traffic_today(int track) { return track < 3; }      /* race_sim.c:120 race_field_counts */
static int strip_today(int track) { return track == 3; }       /* car_physics.c:269,489, car_load.c:51, race_sim.c:498, race_run.c:62, hud_keys.c:12 */
static int vertigo_today(int track) { return track == 6; }     /* car_physics.c:210 */
static int half_today(int track, int variant) { return track == 0 && variant == 2; }  /* model_draw.h:34 */
static int low_sky_today(int track) { return track == 5; }     /* mirror_sky.c:76 */
static int gravel_today(int track) { return track == 5; }      /* race_sound_engine.c:68,75 */
static int water_today(int track) { return track == 7; }       /* race_sound_engine.c:19,188 */
static int dust_today(int track) { return track == 3; }        /* rally_gravel.c:15 */
static int own_rally_tri_today(int track) { return track == 3; }   /* track_fam.c:12,16,37 */
static int no_time_today(int track) { return track == 8; }     /* track_fam.c:35 */

static void stock_matches_today(void)
{
    for (int track = -1; track <= 10; track++)
        for (int variant = 0; variant < 3; variant++) {
            const TrackTraits t = track_traits_stock(track, variant);
            CHECK_EQ_INT(t.ground, ground_today(track, variant));
            CHECK_EQ_INT(t.kind == TRACK_KIND_CIRCUIT, circuit_today(track));
            CHECK_EQ_INT(t.traffic, traffic_today(track));
            CHECK_EQ_INT(t.drag_strip, strip_today(track));
            CHECK_EQ_INT(t.vertigo_drag, vertigo_today(track));
            CHECK_EQ_INT(t.city_half_side, half_today(track, variant));
            CHECK_EQ_INT(t.mirror_low_sky, low_sky_today(track));
            CHECK_EQ_INT(t.sound_gravel, gravel_today(track));
            CHECK_EQ_INT(t.sound_water, water_today(track));
            CHECK_EQ_INT(t.rally_dust, dust_today(track));
            CHECK_EQ_INT(t.own_rally_tri, own_rally_tri_today(track));
            CHECK_EQ_INT(t.no_time_of_day, no_time_today(track));
        }
}

/* an added track: no factory track's trick, no traffic; its kind, ground and sounds from its mod.ini */
static void piece(void)
{
    const TrackPieceFields stage_grass = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, TRACK_EDGE_GRASS, TRACK_BASE_NONE, "", { 0 }, "" };
    TrackTraits t = track_traits_piece(&stage_grass, 0);
    CHECK_EQ_INT(t.kind, TRACK_KIND_STAGE);
    CHECK_EQ_INT(t.ground, TRACK_GROUND_GRASS);
    CHECK_EQ_INT(t.traffic, 0);
    CHECK_EQ_INT(t.drag_strip + t.vertigo_drag + t.city_half_side + t.mirror_low_sky + t.own_rally_tri + t.no_time_of_day, 0);
    CHECK_EQ_INT(t.sound_gravel + t.sound_water + t.rally_dust, 0);
    static const struct { int edge, ground, gravel, water, dust; } EDGES[] = {
        { TRACK_EDGE_GRASS, TRACK_GROUND_GRASS, 0, 0, 0 },  { TRACK_EDGE_GRAVEL, TRACK_GROUND_VERGE, 1, 0, 0 },
        { TRACK_EDGE_SAND, TRACK_GROUND_SAND, 0, 0, 1 },    { TRACK_EDGE_SNOW, TRACK_GROUND_VERGE, 0, 0, 0 },
        { TRACK_EDGE_DIRT, TRACK_GROUND_DIRT, 0, 0, 0 },    { TRACK_EDGE_WATER, TRACK_GROUND_GRASS, 0, 1, 0 },
    };
    for (size_t i = 0; i < sizeof EDGES / sizeof EDGES[0]; i++) {
        const TrackPieceFields f = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, EDGES[i].edge, TRACK_BASE_NONE, "", { 0 }, "" };
        t = track_traits_piece(&f, 2);
        CHECK_EQ_INT(t.ground, EDGES[i].ground);
        CHECK_EQ_INT(t.sound_gravel, EDGES[i].gravel);
        CHECK_EQ_INT(t.sound_water, EDGES[i].water);
        CHECK_EQ_INT(t.rally_dust, EDGES[i].dust);
    }
    const TrackPieceFields circuit = { TRACK_KIND_CIRCUIT, TRACK_ROAD_DIRT, TRACK_EDGE_GRASS, TRACK_BASE_NONE, "", { 0 }, "" };
    t = track_traits_piece(&circuit, 0);
    CHECK_EQ_INT(t.kind, TRACK_KIND_CIRCUIT);
    CHECK_EQ_INT(t.road, TRACK_ROAD_DIRT);
}

/* traits_from= (studio M6): a piece that races as City, Coastal or Alpine has that track's traffic (and police), its ground by stage
 * (Alpine 3: dirt verges) and City 3's half-side models; its sounds stay its edge's and it gets no other trick */
static void bases(void)
{
    static const struct { TrackBase base; int track; } BASES[] = { { TRACK_BASE_CITY, 0 }, { TRACK_BASE_COASTAL, 1 }, { TRACK_BASE_ALPINE, 2 } };
    for (size_t i = 0; i < sizeof BASES / sizeof BASES[0]; i++)
        for (int stage = 0; stage < 3; stage++) {
            const TrackPieceFields f = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, TRACK_EDGE_GRAVEL, BASES[i].base, "", { 0 }, "" };
            const TrackTraits t = track_traits_piece(&f, stage);
            CHECK_EQ_INT(t.kind, TRACK_KIND_STAGE);
            CHECK_EQ_INT(t.traffic, 1);
            CHECK_EQ_INT(t.ground, ground_today(BASES[i].track, stage));
            CHECK_EQ_INT(t.city_half_side, half_today(BASES[i].track, stage));
            CHECK_EQ_INT(t.sound_gravel, 1);
            CHECK_EQ_INT(t.drag_strip + t.vertigo_drag + t.mirror_low_sky + t.own_rally_tri + t.no_time_of_day, 0);
        }
}

/* P2: the card's own keys over what edge and traits_from give: each alone, the rest as they were */
static void keys(void)
{
    const TrackPieceFields plain = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, TRACK_EDGE_GRASS, TRACK_BASE_NONE, { 0 }, { 0 }, "" };
    TrackTraits t = track_traits_piece(&plain, 0);
    CHECK_EQ_INT(t.police, 0);
    TrackPieceFields f = plain;
    f.keys.police = TRACK_KEY_YES;
    t = track_traits_piece(&f, 0);
    CHECK_EQ_INT(t.police, 1);
    CHECK_EQ_INT(t.traffic, 0);
    f = plain, f.keys.traffic = TRACK_KEY_YES;
    t = track_traits_piece(&f, 0);
    CHECK_EQ_INT(t.traffic, 1);
    CHECK_EQ_INT(t.police, 0);
    const TrackPieceFields city = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, TRACK_EDGE_GRASS, TRACK_BASE_CITY, { 0 }, { 0 }, "" };
    CHECK_EQ_INT(track_traits_piece(&city, 0).police, 1);
    f = city, f.keys.police = TRACK_KEY_NO;
    t = track_traits_piece(&f, 0);
    CHECK_EQ_INT(t.police, 0);
    CHECK_EQ_INT(t.traffic, 1);
    f = city, f.keys.traffic = TRACK_KEY_NO;
    CHECK_EQ_INT(track_traits_piece(&f, 0).traffic, 0);
    f = city, f.keys.ground = TRACK_KEY_GROUND_SAND;
    CHECK_EQ_INT(track_traits_piece(&f, 0).ground, TRACK_GROUND_SAND);
    f = plain, f.keys.ground = TRACK_KEY_GROUND_VERGE;
    CHECK_EQ_INT(track_traits_piece(&f, 0).ground, TRACK_GROUND_VERGE);
    f = plain, f.keys.sound_gravel = TRACK_KEY_YES, f.keys.sound_water = TRACK_KEY_YES, f.keys.rally_dust = TRACK_KEY_YES;
    t = track_traits_piece(&f, 0);
    CHECK_EQ_INT(t.sound_gravel + t.sound_water + t.rally_dust, 3);
    f = plain, f.edge = TRACK_EDGE_WATER, f.keys.sound_water = TRACK_KEY_NO;
    CHECK_EQ_INT(track_traits_piece(&f, 0).sound_water, 0);
    for (int track = -1; track <= 10; track++) CHECK_EQ_INT(track_traits_stock(track, 0).police, traffic_today(track));
}

/* P12: the card's start, run_off and splits reach the race as they are; a factory track has none */
static void line_keys(void)
{
    TrackPieceFields f = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, TRACK_EDGE_GRASS, TRACK_BASE_NONE, { 0 }, { 0 }, "" };
    f.keys.start = 500, f.keys.run_off = 90;
    memcpy(f.keys.splits, (const uint8_t[4]){ 10, 30, 50, 90 }, 4);
    const TrackTraits t = track_traits_piece(&f, 0);
    CHECK_EQ_INT(t.start, 500);
    CHECK_EQ_INT(t.run_off, 90);
    CHECK_EQ_INT(t.splits[0] + t.splits[1] + t.splits[2] + t.splits[3], 180);
    for (int track = -1; track <= 10; track++) {
        const TrackTraits stock = track_traits_stock(track, 0);
        CHECK_EQ_INT(stock.start + stock.run_off + stock.splits[0], 0);
    }
}

/* the menu's pick to the race: factory 0..9 as they are, Lunar (10) as Rusty Springs in rally on the moon, added ones (16 on) as their own
 * number with their piece's traits; anything else none */
static void picks(void)
{
    TrackRace r;
    for (int pick = 0; pick <= 9; pick++) {
        CHECK(track_pick_race(pick, 1, NULL, &r));
        CHECK_EQ_INT(r.track, pick);
        CHECK_EQ_INT(r.variant_r, 0);
        CHECK_EQ_INT(r.lunar, 0);
        CHECK_EQ_INT(r.traits.ground, ground_today(pick, 1));
    }
    CHECK(track_pick_race(TRACK_PICK_LUNAR, 0, NULL, &r));
    CHECK_EQ_INT(r.track, 3);
    CHECK_EQ_INT(r.variant_r, 1);
    CHECK_EQ_INT(r.lunar, 1);
    CHECK_EQ_INT(r.traits.ground, TRACK_GROUND_SAND);
    CHECK_EQ_INT(r.traits.rally_dust, 1);
    for (int pick = 11; pick < TRACK_PICK_ADDED_FIRST; pick++) CHECK(!track_pick_race(pick, 0, NULL, &r));
    CHECK(!track_pick_race(-1, 0, NULL, &r));
    CHECK(!track_pick_race(TRACK_PICK_ADDED_FIRST, 0, NULL, &r));   /* added, but no piece given */
    const TrackPieceFields sand = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, TRACK_EDGE_SAND, TRACK_BASE_NONE, "", { 0 }, "" };
    CHECK(track_pick_race(TRACK_PICK_ADDED_FIRST + 2, 0, &sand, &r));
    CHECK_EQ_INT(r.track, TRACK_PICK_ADDED_FIRST + 2);
    CHECK_EQ_INT(r.traits.ground, TRACK_GROUND_SAND);
    CHECK_EQ_INT(r.traits.drag_strip, 0);   /* sand like Rusty Springs', none of its tricks */
    CHECK(!track_pick_race(TRACK_PICK_ADDED_FIRST + TRACK_PICK_ADDED_MAX, 0, &sand, &r));
    CHECK(!track_pick_race(5, 0, &sand, &r));   /* a factory pick takes no piece */
    const TrackPieceFields alpine = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, TRACK_EDGE_SAND, TRACK_BASE_ALPINE, "", { 0 }, "" };
    CHECK(track_pick_race(TRACK_PICK_ADDED_FIRST, 2, &alpine, &r));
    CHECK_EQ_INT(r.traits.ground, TRACK_GROUND_DIRT);
}

/* what the race's sites read: a factory number's traits; the race's added track's (track_traits_race_set) by its number or its stem */
static void race_reads(void)
{
    for (int track = -1; track <= 10; track++)
        for (int variant = 0; variant < 3; variant++) {
            const TrackTraits a = track_traits_of(track, variant), b = track_traits_stock(track, variant);
            CHECK(memcmp(&a, &b, sizeof a) == 0);
        }
    static const struct { const char *stem; int track, variant; } STEMS[] = {
        { "cy1", 0, 0 }, { "cy3", 0, 2 }, { "cl2", 1, 1 }, { "al3", 2, 2 }, { "tr1", 3, 0 }, { "tr5", 3, 0 }, { "tr2", 4, 0 },
        { "tr6", 5, 0 }, { "tr3", 6, 0 }, { "tr7", 7, 0 }, { "tr4", 8, 0 }, { "TR6", 5, 0 },
    };
    for (size_t i = 0; i < sizeof STEMS / sizeof STEMS[0]; i++) {
        const TrackTraits a = track_traits_of_stem(STEMS[i].stem), b = track_traits_stock(STEMS[i].track, STEMS[i].variant);
        CHECK(memcmp(&a, &b, sizeof a) == 0);
    }
    const TrackPieceFields sand = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, TRACK_EDGE_SAND, TRACK_BASE_NONE, "", { 0 }, "" };
    const TrackTraits want = track_traits_piece(&sand, 0);
    track_traits_race_set("turini", TRACK_PICK_ADDED_FIRST + 1, &sand);
    CHECK_EQ_INT(track_traits_race_added("TURINI"), TRACK_PICK_ADDED_FIRST + 1);
    CHECK_EQ_INT(track_traits_race_added("tr1"), 0);
    TrackTraits got = track_traits_of_stem("Turini");
    CHECK(memcmp(&got, &want, sizeof got) == 0);
    got = track_traits_of(TRACK_PICK_ADDED_FIRST + 1, 0);
    CHECK(memcmp(&got, &want, sizeof got) == 0);
    got = track_traits_of_stem("tr1");   /* the factory ones as they were */
    const TrackTraits rusty = track_traits_stock(3, 0);
    CHECK(memcmp(&got, &rusty, sizeof got) == 0);
    track_traits_race_set(NULL, 0, NULL);
    CHECK_EQ_INT(track_traits_race_added("turini"), 0);
    for (const char *const *e = (const char *const[]){ "", "t", "c", NULL }; *e != NULL; e++) {   /* too short to name one */
        got = track_traits_of_stem(*e);
        const TrackTraits none = track_traits_stock(-1, 0);
        CHECK(memcmp(&got, &none, sizeof got) == 0);
    }
    /* the race's stage is the digit at the end of the root it loads (an added track's race->track_variant is 0) */
    const TrackPieceFields alpine = { TRACK_KIND_STAGE, TRACK_ROAD_ASPHALT, TRACK_EDGE_GRASS, TRACK_BASE_ALPINE, "", { 0 }, "" };
    static const struct { const char *root; int ground; } ROOTS[] = {
        { "turini1", TRACK_GROUND_VERGE }, { "turini2", TRACK_GROUND_VERGE }, { "turini3", TRACK_GROUND_DIRT } };
    for (size_t i = 0; i < sizeof ROOTS / sizeof ROOTS[0]; i++) {
        track_traits_race_set(ROOTS[i].root, TRACK_PICK_ADDED_FIRST, &alpine);
        CHECK_EQ_INT(track_traits_of(TRACK_PICK_ADDED_FIRST, 0).ground, ROOTS[i].ground);
        CHECK_EQ_INT(track_traits_of_stem(ROOTS[i].root).ground, ROOTS[i].ground);
    }
    track_traits_race_set(NULL, 0, NULL);

    got = track_traits_of_stem("turini");    /* no longer the race's: an unknown stem, what today's code gives -1 */
    const TrackTraits unknown = track_traits_stock(-1, 0);
    CHECK(memcmp(&got, &unknown, sizeof got) == 0);
}

/* the police cars the race's added track names; none for any other name or after the race */
static void police_of(void)
{
    TrackPieceFields f = { .police_car = "cop-a,cop-b" };
    CHECK(strcmp(track_police_of("MYCY3"), "") == 0);
    track_traits_race_set("MYCY3", TRACK_PICK_ADDED_FIRST, &f);
    CHECK(strcmp(track_police_of("mycy3"), "cop-a,cop-b") == 0);
    CHECK(strcmp(track_police_of("CY1"), "") == 0);
    CHECK(strcmp(track_police_of(NULL), "") == 0);
    track_traits_race_set(NULL, 0, NULL);
    CHECK(strcmp(track_police_of("MYCY3"), "") == 0);
}

/* a clone's looks_like: the race's added root reads as the CD root it was made from, any other name as itself */
static void looks(void)
{
    TrackPieceFields stage = { .looks_like = "CY" }, ring = { .kind = TRACK_KIND_CIRCUIT, .looks_like = "TR4" }, own = { 0 };
    CHECK(strcmp(track_look_of("MYCY3"), "MYCY3") == 0);
    track_traits_race_set("MYCY3", TRACK_PICK_ADDED_FIRST, &stage);
    CHECK(strcmp(track_look_of("MYCY3"), "CY3") == 0);
    CHECK(strcmp(track_look_of("mycy3"), "CY3") == 0);
    CHECK(strcmp(track_look_of("CY1"), "CY1") == 0);
    track_traits_race_set("MYTR41", TRACK_PICK_ADDED_FIRST, &ring);
    CHECK(strcmp(track_look_of("MYTR41"), "TR4") == 0);
    CHECK(strcmp(track_look_of("MYCY3"), "MYCY3") == 0);
    track_traits_race_set("TURINI1", TRACK_PICK_ADDED_FIRST, &own);
    CHECK(strcmp(track_look_of("TURINI1"), "TURINI1") == 0);
    track_traits_race_set(NULL, 0, NULL);
    CHECK(strcmp(track_look_of("MYTR41"), "MYTR41") == 0);
    CHECK(track_look_of(NULL) == NULL);
}

/* port (studio P7): the root of a circuit's rally road (stage 2) races as Rusty Springs' rally does: its own road, so no rally art is read
 * over it, and the dust of the CD's */
static void rally_road(void)
{
    const TrackPieceFields ring = { .kind = TRACK_KIND_CIRCUIT, .looks_like = "TR1" };
    track_traits_race_set("turini1", TRACK_PICK_ADDED_FIRST, &ring);
    CHECK_EQ_INT(track_traits_of_stem("turini1").own_rally_tri, 0);
    CHECK_EQ_INT(track_traits_of_stem("turini1").rally_dust, 0);
    track_traits_race_set("turini2", TRACK_PICK_ADDED_FIRST, &ring);
    CHECK_EQ_INT(track_traits_of_stem("turini2").own_rally_tri, 1);
    CHECK_EQ_INT(track_traits_of(TRACK_PICK_ADDED_FIRST, 0).rally_dust, 1);
    CHECK_EQ_INT(track_traits_of_stem("turini2").drag_strip, 0);
    CHECK(strcmp(track_look_of("turini2"), "TR5") == 0);   /* the look of the CD's rally road */
    TrackPieceFields clean = ring;
    clean.keys.rally_dust = TRACK_KEY_NO;   /* the card's own key still rules */
    track_traits_race_set("turini2", TRACK_PICK_ADDED_FIRST, &clean);
    CHECK_EQ_INT(track_traits_of_stem("turini2").rally_dust, 0);
    const TrackPieceFields stage = { .kind = TRACK_KIND_STAGE };
    track_traits_race_set("turini2", TRACK_PICK_ADDED_FIRST, &stage);   /* a stage's second stage is no rally */
    CHECK_EQ_INT(track_traits_of_stem("turini2").own_rally_tri, 0);
    track_traits_race_set(NULL, 0, NULL);
}

int main(void)
{
    rally_road();
    looks();
    police_of();
    race_reads();
    stock_matches_today();
    piece();
    bases();
    keys();
    line_keys();
    picks();
    return TEST_REPORT();
}
