/* Part of test_records_route.c, which includes it: the tables by layout and conditions, their marks and what the results show. */

/* Restomod's: all eight layouts, with and without cheats, are sixteen tables; config.dat's image is not touched */
static void test_every_layout_and_cheats_is_its_own_table(void)
{
    unified(1);
    static Race r, before;
    int total = 1000;
    for (int layout = 0; layout < RACE_RECORDS_LAYOUTS; layout++)
        for (int cheats = 0; cheats < 2; cheats++) {
            race(&r, TR1, 0, 1, 99999, ++total);
            before = r;
            const RaceKind kind = { layout, cheats ? EXTRAS_MARK_EXPLODE : 0 };
            CHECK_EQ_INT(records_route(kind, ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);
            CHECK(memcmp(r.image, before.image, sizeof r.image) == 0);
        }
    total = 1000;
    for (int layout = 0; layout < RACE_RECORDS_LAYOUTS; layout++)
        for (int cheats = 0; cheats < 2; cheats++) {
            const RecordTable *t = race_records_find(TR1, layout, cheats, 8);   /* choice 1 on TR1: 8 laps */
            CHECK(t != NULL);
            if (t == NULL) continue;
            CHECK_EQ_INT(g32(t->totals[0].row + RECORD_ROW_TIME), ++total);
            CHECK(!race_records_row_set(&t->totals[1]));   /* one race each: one row */
            CHECK_EQ_INT(t->totals[0].marks.cheats, cheats ? EXTRAS_MARK_EXPLODE : 0);
        }
}

/* Every row keeps the marks of the race that set it, and they follow the rows down */
static void test_rows_keep_their_marks(void)
{
    unified(1);
    static Race r;
    const RecordMarks wet = race_records_conditions_of(WEATHER_RAIN, 0, 1, LIGHT_TIME_DUSK, 2, 2, 2);
    race_records_conditions_set(wet);
    race(&r, TR1, 0, 1, 99999, 500);
    CHECK_EQ_INT(records_route((RaceKind){ LAYOUT_MIRROR, EXTRAS_MARK_NITRO }, ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);
    race_records_conditions_set(race_records_conditions_of(WEATHER_CLEAR, 1, 0, LIGHT_TIME_NIGHT, 0, 1, 0));
    race(&r, TR1, 0, 1, 99999, 400);
    CHECK_EQ_INT(records_route((RaceKind){ LAYOUT_MIRROR, EXTRAS_MARK_TURBO }, ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);
    const RecordTable *t = race_records_find(TR1, LAYOUT_MIRROR, 1, 8);
    CHECK(t != NULL);
    if (t == NULL) return;
    CHECK_EQ_INT(t->totals[0].marks.cheats, EXTRAS_MARK_TURBO);
    CHECK_EQ_INT(t->totals[0].marks.weather, RECORD_MARK_KNOWN | WEATHER_CLEAR | RECORD_WEATHER_SNOW);
    CHECK_EQ_INT(t->totals[0].marks.time, RECORD_MARK_KNOWN | LIGHT_TIME_NIGHT);
    CHECK_EQ_INT(t->totals[0].marks.difficulty, RECORD_MARK_KNOWN | 1 << 2);
    CHECK_EQ_INT(t->totals[1].marks.cheats, EXTRAS_MARK_NITRO);   /* pushed down with its row */
    CHECK_EQ_INT(t->totals[1].marks.weather, wet.weather);
    CHECK_EQ_INT(t->totals[1].marks.time, wet.time);
    CHECK_EQ_INT(t->totals[1].marks.difficulty, wet.difficulty);
    CHECK_EQ_INT(g32(t->totals[1].row + RECORD_ROW_TIME), 500);
}

/* The Warrior's times are kept, on the cheats table with W; the moon's gravity is a cheat too (L), through the glue */
static void test_the_warrior_and_the_moon_are_cheats(void)
{
    unified(1);
    static Race r;
    race(&r, TR1, WARRIOR, 1, 99999, 300);
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);
    const RecordTable *t = race_records_find(TR1, 0, 1, 8);
    CHECK(t != NULL && t->totals[0].marks.cheats == EXTRAS_MARK_WARRIOR);
    CHECK(race_records_find(TR1, 0, 0, 8) == NULL);
    records_glue_begin(r.image, 1, (const uint8_t[18]){ 0 }, 0, 0, 0, 0, 0);
    race_records_lunar_set(1);
    race(&r, TR1, 0, 1, 99999, 200);
    CHECK_EQ_INT(records_glue_route(ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);
    t = race_records_find(TR1, 0, 1, 8);
    CHECK(t != NULL && t->totals[0].marks.cheats == EXTRAS_MARK_LUNAR);
    char letters[7];
    records_mark_text(EXTRAS_MARK_NITRO | EXTRAS_MARK_WARRIOR | EXTRAS_MARK_LUNAR, letters);
    CHECK(strcmp(letters, "NWL") == 0);
    records_mark_text(EXTRAS_MARK_NITRO | EXTRAS_MARK_EXPLODE | EXTRAS_MARK_TURBO | EXTRAS_MARK_WARRIOR | EXTRAS_MARK_LUNAR | EXTRAS_MARK_NO_TUMBLE, letters);
    CHECK(strcmp(letters, "NETWLF") == 0);
}

/* "no tumble" (set at the race's start, as the moon's gravity is): the run is filed apart, and a tournament keeps it */
static void test_no_tumble_is_filed_apart(void)
{
    unified(1);
    static Race r;
    race(&r, TR1, 0, 1, 99999, 200);
    const uint8_t first[18] = { 0 };
    records_glue_begin(r.image, 1, first, 0, 0, 0, 0, 0);
    race_records_no_tumble_set(1);
    CHECK_EQ_INT(records_glue_kind(ROUTE_LAP).marks, EXTRAS_MARK_NO_TUMBLE);
    race_records_no_tumble_set(0);
    CHECK_EQ_INT(records_glue_kind(ROUTE_LAP).marks, 0);
    records_glue_begin(r.image, RECORDS_TOURNAMENT, first, 0, 0, 0, 0, 0);
    race_records_no_tumble_set(1);
    CHECK_EQ_INT(records_glue_kind(ROUTE_TOTALS).marks, EXTRAS_MARK_NO_TUMBLE);
    race_records_no_tumble_set(0);
    CHECK_EQ_INT(records_glue_kind(ROUTE_TOTALS).marks, EXTRAS_MARK_NO_TUMBLE);
}

/* A tournament's totals take the cheats it began with, the moon's gravity of its first race among them */
static void test_a_tournament_keeps_its_cheats(void)
{
    unified(1);
    static Race r;
    race(&r, TR1, 0, 1, 99999, 200);
    const uint8_t first[18] = { 0 }, later[18] = { 1 };
    records_glue_begin(r.image, RECORDS_TOURNAMENT, first, 0, 0, 0, 1, 0);   /* nitro on */
    race_records_lunar_set(1);
    CHECK_EQ_INT(records_glue_kind(ROUTE_TOTALS).marks, EXTRAS_MARK_NITRO | EXTRAS_MARK_LUNAR);
    records_glue_begin(r.image, RECORDS_TOURNAMENT, later, 0, 0, 0, 0, 0);   /* the cheats cleared, no moon: the tournament's still */
    race_records_lunar_set(0);
    CHECK_EQ_INT(records_glue_kind(ROUTE_TOTALS).marks, EXTRAS_MARK_NITRO | EXTRAS_MARK_LUNAR);
    CHECK_EQ_INT(records_glue_kind(ROUTE_LAP).marks, 0);   /* its own race's lap: its own cheats */
}

/* The layout as raced: the reversed track (known once it ran) is a bit of its own, both variants together too */
static void test_the_layout_comes_from_the_flags_and_the_race(void)
{
    unified(1);
    static Race r;
    race(&r, TR1, 0, 1, 99999, 200);
    records_glue_begin(r.image, 1, (const uint8_t[18]){ 0 }, 1, 1, 0, 0, 0);
    reverse_track_set(1);
    CHECK_EQ_INT(records_glue_kind(ROUTE_TOTALS).layout, LAYOUT_MIRROR | LAYOUT_REVERSE | LAYOUT_RALLY);
    reverse_track_set(0);
    CHECK_EQ_INT(records_race_kind(0, 1, 0, 1, 0, 1).layout, LAYOUT_RALLY);
    CHECK_EQ_INT(records_race_kind(0, 1, 0, 1, 0, 1).marks, EXTRAS_MARK_EXPLODE | EXTRAS_MARK_TURBO);
}

/* The best lap is the track's, layout's and cheats', whatever the lap count; the tables are the lap count's */
static void test_the_best_lap_is_shared_by_every_lap_count(void)
{
    unified(1);
    static Race r;
    race(&r, TR1, 0, 700, 99999, 9000);
    free_laps_set(7);
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_LAP, r.image, r.game, 0, NULL), 1);
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);
    race(&r, TR1, 0, 800, 99999, 9500);
    free_laps_set(9);
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_LAP, r.image, r.game, 0, NULL), 0);   /* slower: the 7-lap race's stays */
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);   /* its own table's first */
    race(&r, TR1, 0, 650, 99999, 9600);
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_LAP, r.image, r.game, 0, NULL), 1);
    const RecordRow *lap = race_records_lap_find(TR1, 0, 0);
    CHECK(lap != NULL && g32(lap->row + RECORD_ROW_TIME) == 650);
    CHECK(race_records_find(TR1, 0, 0, 7) != NULL && race_records_find(TR1, 0, 0, 9) != NULL);
    int laps[4];
    CHECK_EQ_INT(race_records_laps(TR1, 0, 0, laps, 4), 2);
    CHECK_EQ_INT(records_race_laps(r.image), 9);
    free_laps_set(0);
    CHECK_EQ_INT(records_race_laps(r.image), 8);   /* the menu's choice 1 */
}

/* A stage keeps its segments' times and speeds (no laps); the circuit's segment check and the stage's lap check take nothing */
static void test_a_stage_keeps_its_segments(void)
{
    unified(1);
    static Race r;
    race(&r, COASTAL, 0, 1, 99999, 3000);
    p16(r.image + 0x93, 2);   /* the second segment */
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_SEGMENT, r.image, r.game, 0, NULL), 3);
    const RecordTable *t = race_records_find(COASTAL, 0, 0, 0);
    CHECK(t != NULL);
    if (t != NULL) {
        CHECK_EQ_INT(g32(t->segment_time[1].row + RECORD_ROW_TIME), 1000);
        CHECK_EQ_INT(g32(t->segment_speed[1].row + RECORD_ROW_SPEED), 99999);
        CHECK(!race_records_row_set(&t->segment_time[0]));
    }
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);
    if (t != NULL) {
        CHECK_EQ_INT(t->stage_speeds[0], 11);
        CHECK_EQ_INT(t->stage_totals[2], 23);
    }
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_LAP, r.image, r.game, 0, NULL), 0);
    race(&r, TR1, 0, 1, 99999, 3000);
    CHECK_EQ_INT(records_route((RaceKind){ 0, 0 }, ROUTE_SEGMENT, r.image, r.game, 0, NULL), 0);
}

/* A row taken is saved at once: the file holds it */
static void test_a_record_is_saved_at_once(void)
{
    unified(1);
    static Race r;
    race(&r, TR1, 0, 1, 99999, 1234);
    CHECK_EQ_INT(records_route((RaceKind){ LAYOUT_REVERSE, 0 }, ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);
    CHECK(slot_of("race_records.dat", 0) >= 0);
    race_records_reset();
    CHECK_EQ_INT(race_records_load(), RACE_RECORDS_LOADED);
    const RecordTable *t = race_records_find(TR1, LAYOUT_REVERSE, 0, 8);
    CHECK(t != NULL && g32(t->totals[0].row + RECORD_ROW_TIME) == 1234);
}

/* The results show the race's table: its rows in the first choice's place (the choice word 0), its cheats in the slots, its words */
static void test_the_results_show_the_races_table(void)
{
    unified(1);
    static Race r;
    static uint8_t shown[RECORD_CHECK_IMAGE];
    uint8_t slots[RECORDS_MARK_SLOTS];
    race(&r, TR1, 0, 1, 99999, 777);
    CHECK_EQ_INT(records_route((RaceKind){ LAYOUT_RALLY, EXTRAS_MARK_NITRO }, ROUTE_TOTALS, r.image, r.game, 0, TIMES), 0);
    records_route_shown((RaceKind){ LAYOUT_RALLY, EXTRAS_MARK_NITRO }, r.image, shown, slots, NULL);
    CHECK_EQ_INT(g32(shown + 0xb5 + 0xa6b * TR1 + 0xea + 0x1b), 777);
    CHECK_EQ_INT(shown[0xb3], 0);
    CHECK_EQ_INT(slots[records_slot_totals(TR1, 0, 0)], EXTRAS_MARK_NITRO);
    CHECK_EQ_INT(records_choice(r.image), 0);
    char line[64];
    records_table_line(LAYOUT_MIRROR | LAYOUT_RALLY, 0, 6, line, sizeof line);
    CHECK(strcmp(line, "MIRROR + RALLY - NO CHEATS - 6 LAPS") == 0);
    records_table_line(LAYOUT_NORMAL, 1, 0, line, sizeof line);
    CHECK(strcmp(line, "NORMAL - CHEATS") == 0);
    records_table_line(LAYOUT_REVERSE, 0, 1, line, sizeof line);
    CHECK(strcmp(line, "REVERSE - NO CHEATS - 1 LAP") == 0);
    /* the original's: the image as it is, no marks, no words */
    unified(0);
    records_route_shown((RaceKind){ LAYOUT_RALLY, EXTRAS_MARK_NITRO }, r.image, shown, slots, NULL);
    CHECK(memcmp(shown, r.image, sizeof shown) == 0);
    CHECK(records_glue_line(ROUTE_TOTALS, r.image) == NULL);
    CHECK_EQ_INT(records_glue_cheats(ROUTE_TOTALS, r.image), 0);
}

/* the words under the results table: Lunar is the rally, so its line does not say RALLY (its tables have no rally layout); Rusty's rally does */
static void test_the_line_of_lunar_has_no_rally(void)
{
    unified(1);
    static Race r;
    race(&r, TR1, 0, 1, 99999, 777);
    race_records_tracks_race_set(NULL);
    CHECK(strncmp(records_glue_line_layout(ROUTE_TOTALS, r.image, LAYOUT_RALLY), "RALLY", 5) == 0);
    race_records_tracks_race_set("lunar");
    CHECK(strncmp(records_glue_line_layout(ROUTE_TOTALS, r.image, LAYOUT_RALLY), "NORMAL", 6) == 0);
    CHECK(strncmp(records_glue_line_layout(ROUTE_TOTALS, r.image, LAYOUT_MIRROR | LAYOUT_RALLY), "MIRROR", 6) == 0);
    CHECK(strstr(records_glue_line_layout(ROUTE_TOTALS, r.image, LAYOUT_MIRROR | LAYOUT_RALLY), "RALLY") == NULL);
    race_records_tracks_race_set(NULL);
}

/* The conditions are the race's: the original's own time of day maps to the nearest */
static void test_the_conditions(void)
{
    CHECK_EQ_INT(race_records_original_time(0), LIGHT_TIME_DAWN);
    CHECK_EQ_INT(race_records_original_time(1), LIGHT_TIME_DAY);
    CHECK_EQ_INT(race_records_original_time(2), LIGHT_TIME_DUSK);
    const RecordMarks m = race_records_conditions_of(WEATHER_STORM, 0, 1, LIGHT_TIME_DAWN, 1, 1, 1);
    CHECK_EQ_INT(m.weather, RECORD_MARK_KNOWN | WEATHER_STORM | RECORD_WEATHER_WET);
    CHECK_EQ_INT(m.time, RECORD_MARK_KNOWN | LIGHT_TIME_DAWN);
    CHECK_EQ_INT(m.difficulty, RECORD_MARK_KNOWN | 1 | 1 << 2 | 1 << 4);
    CHECK_EQ_INT(m.cheats, 0);
}

/* port (dep59 step 5, T7a): the shown image of a race on an added track (16..79) makes no block past the image (it held 0xa6b * track) */
static void test_an_added_track_makes_no_block_in_the_shown_image(void)
{
    static const int TRACKS[] = { 16, 79 };
    enum { ARENA = RECORD_CHECK_IMAGE + 0xa6b * 80 + 0x1000 };   /* the image, then room for where a block of track 79 would land */
    static uint8_t image[RECORD_CHECK_IMAGE], arena[ARENA], slots[RECORDS_MARK_SLOTS];
    uint8_t *const out = arena;
    unified(1);
    const RaceKind kind = records_race_kind(0, 0, 0, 0, 0, 0);
    for (size_t k = 0; k < sizeof TRACKS / sizeof TRACKS[0]; k++) {
        memset(image, 0, sizeof image);
        memset(arena, 0xaa, sizeof arena);
        image[ME] = (uint8_t)TRACKS[k];
        records_route_shown(kind, image, out, slots, NULL);
        int clean = 1;
        for (size_t i = RECORD_CHECK_IMAGE; i < sizeof arena; i++) clean &= arena[i] == 0xaa;
        CHECK(clean);   /* nothing written past the image */
    }
    unified(0);
}
