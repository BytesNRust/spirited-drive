/* Part of test_results_marks.c, which includes it: a results screen's rows, its record conditions, the words with the line and added tracks. */

/* Restomod's empty rows (race_records_row_empty: no name, the longest time, car 0, gearbox 0, the set word 0) are not drawn on
 * any screen: no time, no car, no marks; a row with a record is. Stock and Restored (no table line) draw every row as before. */
enum { ROW_SET = 0x17, BLOCK_BYTES = 0xa6b, BEST_AT = 0x19f, TOP_AT = 0x631, SEG_TIME_AT = 0xb5, SEG_SPEED_AT = 0x12a,
       Y_LAP_RECORD = 0x144, Y_RIGHT_CAR = 0x6e, Y_RIGHT_TOTAL = 0x9d, MARK_COLUMN = 0x23f };
static const char *const LINE = "REVERSE - NO CHEATS - 2 LAPS";

static void row_set(uint8_t *image, int at) { image[at + ROW_SET] = 1; }

static int drawn_at_y(int32_t y)
{
    for (int i = 0; i < drawn.count; i++)
        if (drawn.y[i] == y) return 1;
    return 0;
}

typedef void (*Screen)(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops);
static void s_circuit(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { circuit_results_screen(0, in, st, p, ops); }
static void s_track(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { track_results_screen(0, in, st, p, ops); }
static void s_segment(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { results_screen(0, in, st, p, ops); }
static void s_totals(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { best_totals_screen(0, 0, in, st, p, ops); }
static void s_laps(ResultsInputs *in, ResultsState *st, DialogPointer *p, const ResultsOps *ops) { lap_times_screen(0, 0, in, st, p, ops); }

/* the screen run on `track` with an empty table (the set words in `set`, NULL none), a DNF when `dnf` */
static const RecordMarks *row_conds;   /* the marks' conditions run_rows gives (NULL none) */
static void run_rows(Screen screen, int track, const char *line, const int *set, int n, int dnf)
{
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    static ResultsMarks marks;
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    marks.slots = NULL, marks.choice = 0, marks.line = line, marks.conds = row_conds;
    setup_inputs(&in, game, image, &marks);
    image[TRACK_WORD] = (uint8_t)track;
    if (dnf) game[GAME_RACED] = 0;
    for (int i = 0; i < n; i++) row_set(image, BLOCK_BYTES * track + set[i]);
    memset(&p, 0, sizeof p);
    reset();
    cur_style = 0, red_drawn = 0;
    screen(&in, &st, &p, &ops);
}

static void test_restomod_empty_rows_are_blank_after_a_dnf(void)
{
    run_rows(s_circuit, 3, LINE, NULL, 0, 1);
    CHECK(any_text("DNF"));
    CHECK(!drawn_at_y(Y_BEST_ROW));      /* BEST TIME: no 596523:14.1, RX-7, t.t. */
    CHECK(!drawn_at_y(Y_TRACK_TOP));     /* TOP SPEED: no N/A, RX-7, t.t. */
    CHECK(!found("RX-7", BEST_LEFT, Y_RIGHT_CAR));   /* the Best Time column: no car, no time */
    CHECK(!found("t", BEST_LEFT, Y_RIGHT_TOTAL));
    CHECK(any_text("Best Time"));
    run_rows(s_track, 0, LINE, NULL, 0, 1);
    CHECK(!drawn_at_y(Y_BEST_ROW));
    CHECK(!drawn_at_y(Y_TRACK_TOP));
    CHECK(!found("RX-7", BEST_LEFT, Y_RIGHT_CAR));
    CHECK(!found("t", BEST_LEFT, Y_RIGHT_TOTAL));
    run_rows(s_segment, 0, LINE, NULL, 0, 1);
    CHECK(!drawn_at_y(Y_SEGMENT));
    CHECK(!drawn_at_y(Y_TOP));
    run_rows(s_laps, 3, LINE, NULL, 0, 1);
    CHECK(!drawn_at_y(Y_LAP_RECORD));
}

static void test_restomod_set_rows_are_drawn(void)
{
    const int circuit[2] = { BEST_AT, TOP_AT }, segment[2] = { SEG_TIME_AT, SEG_SPEED_AT }, lap[1] = { SEG_TIME_AT };
    run_rows(s_circuit, 3, LINE, circuit, 2, 0);
    CHECK(found("t", LEFT_TIME, Y_BEST_ROW) && found("RX-7", BEST_LEFT, Y_BEST_ROW) && found("t.t.", MARK_COLUMN, Y_BEST_ROW));
    CHECK(found("s", LEFT_TIME, Y_TRACK_TOP) && found("RX-7", BEST_LEFT, Y_TRACK_TOP));
    CHECK(found("RX-7", BEST_LEFT, Y_RIGHT_CAR) && found("t", BEST_LEFT, Y_RIGHT_TOTAL));
    run_rows(s_track, 0, LINE, circuit, 2, 0);
    CHECK(found("t", LEFT_TIME, Y_BEST_ROW) && found("s", LEFT_TIME, Y_TRACK_TOP));
    CHECK(found("RX-7", BEST_LEFT, Y_RIGHT_CAR));
    run_rows(s_segment, 0, LINE, segment, 2, 0);
    CHECK(found("t", LEFT_TIME, Y_SEGMENT) && found("s", LEFT_TIME, Y_TOP));
    run_rows(s_laps, 3, LINE, lap, 1, 0);
    CHECK(found("t", LEFT_TIME, Y_LAP_RECORD) && found("RX-7", BEST_LEFT, Y_LAP_RECORD));
}

/* Best Times after a finish: the one record's row is drawn, the nine empty ones are not, nor the empty top speed */
static void test_restomod_best_totals_draw_only_records(void)
{
    const int first[1] = { BEST_AT };
    run_rows(s_totals, 3, LINE, first, 1, 0);
    CHECK(found("t", LEFT_TIME, ROW_Y) && found("RX-7", BEST_LEFT, ROW_Y) && found("t.t.", MARK_COLUMN, ROW_Y));
    for (int i = 1; i < 10; i++) CHECK(!drawn_at_y(ROW_STEP * i + ROW_Y));
    CHECK(!drawn_at_y(Y_TRACK_TOP));
}

/* Stock and Restored: the original's rows are all drawn, set word or not */
static void test_original_rows_are_all_drawn(void)
{
    run_rows(s_totals, 3, NULL, NULL, 0, 0);
    for (int i = 0; i < 10; i++) CHECK(found("t", LEFT_TIME, ROW_STEP * i + ROW_Y) && found("RX-7", BEST_LEFT, ROW_STEP * i + ROW_Y));
    CHECK(found("s", LEFT_TIME, Y_TRACK_TOP));
    run_rows(s_circuit, 3, NULL, NULL, 0, 1);
    CHECK(found("t", LEFT_TIME, Y_BEST_ROW) && found("s", LEFT_TIME, Y_TRACK_TOP) && found("RX-7", BEST_LEFT, Y_RIGHT_CAR));
    run_rows(s_track, 0, NULL, NULL, 0, 1);
    CHECK(found("t", LEFT_TIME, Y_BEST_ROW) && found("s", LEFT_TIME, Y_TRACK_TOP));
    run_rows(s_segment, 0, NULL, NULL, 0, 1);
    CHECK(found("t", LEFT_TIME, Y_SEGMENT) && found("s", LEFT_TIME, Y_TOP));
    run_rows(s_laps, 3, NULL, NULL, 0, 1);
    CHECK(found("t", LEFT_TIME, Y_LAP_RECORD));
}

/* Restomod's results show each record's conditions as Best Times does (record_conditions_draw): a small block of two lines, the weather and
 * time over the difficulty's word, ending just left of the car's column and within the row's line; the speed's smaller. Empty rows show
 * none, nor do Stock and Restored. */
enum { COND_END_X = 0x1d6 - 6 };
static RecordMarks conds[RECORDS_MARK_SLOTS];

static int drawn_index(const char *text)
{
    for (int i = 0; i < drawn.count; i++)
        if (strcmp(drawn.text[i], text) == 0) return i;
    return -1;
}

/* the block `first` over `second` on the row at row_y, at num/den: its wider line ends on COND_END_X, the other centred on it, the two
 * RECORD_CONDITIONS_GAP rows apart (the fake font's capitals fill rows 4..18 at full size) */
static int found_block(const char *first, const char *second, int32_t row_y, int num, int den)
{
    const int a = drawn_index(first), b = drawn_index(second);
    if (a < 0 || b < 0) return 0;
    const int32_t w1 = (int32_t)strlen(first) * 16 * num / den, w2 = (int32_t)strlen(second) * 16 * num / den, wide = w1 > w2 ? w1 : w2;
    const int32_t top = 4 * num / den, bottom = 18 * num / den;
    const int32_t middle = ((drawn.y[a] + top) + (drawn.y[b] + bottom)) / 2;
    return drawn.x[a] == COND_END_X - wide + (wide - w1) / 2 && drawn.x[b] == COND_END_X - wide + (wide - w2) / 2 &&
           (drawn.y[b] + top) - (drawn.y[a] + bottom) == RECORD_CONDITIONS_GAP && middle >= row_y + 10 && middle <= row_y + 12;
}

static void set_conds(void)
{
    memset(conds, 0, sizeof conds);
    conds[records_slot_totals(3, 0, 0)] = race_records_conditions_of(2, 0, 0, 2, 1, 1, 1);   /* RAIN DUSK / EASY (a stage's first total
                                                                                              * is the same slot: FOG DAY below) */
    conds[SLOT_TOP] = race_records_conditions_of(0, 1, 0, 3, 2, 2, 2);                       /* SNOW NGT / HARD */
    conds[SLOT_SEGMENT] = race_records_conditions_of(3, 0, 0, 2, 0, 0, 0);                   /* STRM DUSK / ORIGINAL */
    conds[SLOT_SPEED_SEGMENT] = race_records_conditions_of(0, 0, 1, 0, 0, 1, 2);             /* WET DAY / MIXED */
    row_conds = conds;
}

static void test_restomod_results_show_record_conditions(void)
{
    const int circuit[2] = { BEST_AT, TOP_AT }, segment[2] = { SEG_TIME_AT, SEG_SPEED_AT };
    set_conds();
    run_rows(s_circuit, 3, LINE, circuit, 2, 0);
    CHECK(found_block("RAIN DUSK", "EASY", Y_BEST_ROW, 1, 2));
    CHECK(found_block("SNOW NGT", "HARD", Y_TRACK_TOP, 2, 5));
    conds[records_slot_totals(0, 0, 0)] = race_records_conditions_of(1, 0, 0, 0, 0, 0, 0);   /* FOG DAY / ORIGINAL */
    run_rows(s_track, 0, LINE, circuit, 2, 0);
    CHECK(found_block("FOG DAY", "ORIGINAL", Y_BEST_ROW, 1, 2));
    CHECK(found_block("SNOW NGT", "HARD", Y_TRACK_TOP, 2, 5));
    set_conds();
    run_rows(s_segment, 0, LINE, segment, 2, 0);
    CHECK(found_block("STRM DUSK", "ORIGINAL", Y_SEGMENT, 1, 2));
    CHECK(found_block("WET DAY", "MIXED", Y_TOP, 2, 5));
    run_rows(s_circuit, 3, LINE, NULL, 0, 1);   /* empty rows: nothing */
    CHECK(drawn_index("RAIN DUSK") < 0 && drawn_index("SNOW NGT") < 0 && drawn_index("-") < 0);
    run_rows(s_circuit, 3, NULL, circuit, 2, 0);   /* Stock, Restored: no conditions */
    CHECK(drawn_index("RAIN DUSK") < 0 && drawn_index("SNOW NGT") < 0);
    run_rows(s_segment, 0, NULL, segment, 2, 0);
    CHECK(drawn_index("STRM DUSK") < 0 && drawn_index("WET DAY") < 0);
    row_conds = NULL;
}

/* port (2026-11-16): with the table line (Restomod) a row's cheats are words in the conditions' style, centred in the gap
 * between the name and the time, not the letters; the Warrior's never. Without the line (Stock, Restored) the letters as before */
static void test_the_cheats_are_words_with_the_line(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    memset(slots, 0, sizeof slots);
    slots[SLOT_SEGMENT + 0] = EXTRAS_MARK_LUNAR;
    slots[SLOT_SPEED_SEGMENT + 0] = EXTRAS_MARK_TURBO | EXTRAS_MARK_WARRIOR;
    slots[records_slot_totals(0, 0, 0)] = EXTRAS_MARK_WARRIOR;
    static ResultsMarks marks;
    marks.slots = slots, marks.choice = 0, marks.line = "NORMAL - CHEATS", marks.conds = NULL;
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    setup_inputs(&in, game, image, &marks);
    row_set(image, SEG_TIME_AT), row_set(image, SEG_SPEED_AT);   /* track 0's segment 1: rows with records */
    memset(&p, 0, sizeof p);
    reset();
    results_screen(0, &in, &st, &p, &ops);
    CHECK(any_text("LUNAR") && any_text("TURBO"));
    CHECK(!any_text("L") && !any_text("TW") && !any_text("W"));
    CHECK(!any_text("WARRIOR"));
    for (int i = 0; i < drawn.count; i++)
        if (strcmp(drawn.text[i], "LUNAR") == 0 || strcmp(drawn.text[i], "TURBO") == 0) {
            const int32_t width = f_small_width(NULL, drawn.text[i], 1, 2);
            CHECK(drawn.x[i] == RESULTS_TAGS_CENTRE - width / 2);
            CHECK(drawn.x[i] >= 207 + 4 && drawn.x[i] + width <= 305 - 4);   /* clear of the name and of the time */
        }
    marks.line = NULL;
    reset();
    results_screen(0, &in, &st, &p, &ops);
    CHECK(found("L", X_MARKS, Y_SEGMENT));
    CHECK(!any_text("LUNAR"));
}

/* port (2026-12-23): what the settings changed in the race's field is words in the same place, beside the cheats' when both */
static void test_the_field_is_words_with_the_line(void)
{
    static uint8_t slots[RECORDS_MARK_SLOTS];
    static RecordMarks noted[RECORDS_MARK_SLOTS];
    memset(slots, 0, sizeof slots), memset(noted, 0, sizeof noted);
    const RecordMarks plain = race_records_conditions_of(0, 0, 0, 0, 1, 1, 1);
    noted[SLOT_SEGMENT + 0] = race_records_field_noted(plain, RECORD_POLICE_PURSUIT, RECORD_TRAFFIC_ORIGINAL);
    noted[SLOT_SPEED_SEGMENT + 0] = race_records_field_noted(plain, RECORD_POLICE_OFF, RECORD_TRAFFIC_NONE);
    slots[SLOT_SPEED_SEGMENT + 0] = EXTRAS_MARK_LUNAR;
    static ResultsMarks marks;
    marks.slots = slots, marks.choice = 0, marks.line = "NORMAL", marks.conds = noted;
    static uint8_t game[RESULTS_GAME], image[RESULTS_IMAGE];
    ResultsInputs in;
    ResultsState st = { 0, screen_palette, 0 };
    DialogPointer p;
    ResultsOps ops = fake_ops();
    setup_inputs(&in, game, image, &marks);
    row_set(image, SEG_TIME_AT), row_set(image, SEG_SPEED_AT);
    memset(&p, 0, sizeof p);
    reset();
    results_screen(0, &in, &st, &p, &ops);
    const int alone = drawn_index("PURSUIT"), lunar = drawn_index("LUNAR"), police = drawn_index("NO COPS"), cars = drawn_index("NO CARS");
    CHECK(alone >= 0 && lunar >= 0 && police >= 0 && cars >= 0);
    if (alone < 0 || lunar < 0 || police < 0 || cars < 0) return;
    CHECK(drawn.x[alone] == RESULTS_TAGS_CENTRE - f_small_width(NULL, "PURSUIT", 1, 2) / 2);
    CHECK(drawn.x[police] == drawn.x[cars] && drawn.x[police] > drawn.x[lunar]);
    CHECK(drawn.x[lunar] >= 207 + 4);
    CHECK(drawn.x[police] + f_small_width(NULL, "NO COPS", 2, 5) <= 305 - 4);
}

/* an added track (menu number 16..79) has no block in the original's image: every screen draws on an empty one and reads nothing past it */
static void test_added_track_reads_no_block(void)
{
    static const int TRACKS[] = { 9, 16, 79 };
    static const Screen SCREENS[] = { s_circuit, s_track, s_segment, s_totals, s_laps };
    for (size_t t = 0; t < sizeof TRACKS / sizeof TRACKS[0]; t++)
        for (size_t k = 0; k < sizeof SCREENS / sizeof SCREENS[0]; k++) run_rows(SCREENS[k], TRACKS[t], NULL, NULL, 0, 0);
}

/* dep59 step 5, T7e: an added track has no tag art: the screens put its name where the tag is (under the logo, left), the stock tracks' none */
static void test_added_track_shows_its_name(void)
{
    TrackPiece piece;
    memset(&piece, 0, sizeof piece);
    snprintf(piece.id, sizeof piece.id, "dune"), snprintf(piece.name, sizeof piece.name, "Dune Run"), snprintf(piece.stem, sizeof piece.stem, "ZZA");
    piece.spec.kind = TRACK_KIND_STAGE, piece.spec.segments = 1, piece.spec.times = TRACK_TIME_DAY, piece.fingerprint = 7;
    track_registry_clear();
    CHECK(track_registry_add(&piece, NULL, 0) == 16);
    static const Screen SCREENS[] = { s_track, s_segment, s_totals };
    for (size_t k = 0; k < sizeof SCREENS / sizeof SCREENS[0]; k++) {
        run_rows(SCREENS[k], 16, NULL, NULL, 0, 0);
        CHECK(found("Dune Run", 8, 0x46));
        run_rows(SCREENS[k], 0, NULL, NULL, 0, 0);
        CHECK(!any_text("Dune Run"));
    }
    run_rows(s_segment, 79, NULL, NULL, 0, 0);   /* no piece: no name, nothing read */
    CHECK(!any_text("Dune Run"));
    track_registry_clear();
}

/* dep59 Lunar (the port's title font): while the race's records are Lunar's, the circuit's results, Best Times and lap times say
 * "Lunar Springs Raceway" and do not draw Rusty's name art; any other race keeps the art and draws no title */
static void test_lunar_springs_has_its_own_title(void)
{
    static const Screen SCREENS[] = { s_circuit, s_totals, s_laps };
    for (size_t k = 0; k < sizeof SCREENS / sizeof SCREENS[0]; k++) {
        race_records_tracks_race_set(NULL);
        run_rows(SCREENS[k], 3, NULL, NULL, 0, 0);
        CHECK(!any_text("Lunar Springs Raceway"));
        CHECK(rust_tag_asked);
        race_records_tracks_race_set("lunar");
        run_rows(SCREENS[k], 3, NULL, NULL, 0, 0);
        CHECK(found("Lunar Springs Raceway", 8, 0x38));
        CHECK(!rust_tag_asked);
        run_rows(SCREENS[k], 3, LINE, NULL, 0, 0);   /* the line under the title is the other tracks' yellow, not the title's red */
        CHECK(!red_drawn);
        run_rows(SCREENS[k], 4, NULL, NULL, 0, 0);   /* another circuit under a stale id: its own art */
        CHECK(!any_text("Lunar Springs Raceway"));
        race_records_tracks_race_set(NULL);
    }
}

/* a race without cheats: the glue gives no slots (no table with cheats), only the table line and each row's conditions; the field's words are still drawn, and no "(CHEATS)" */
static void test_field_words_without_cheats(void)
{
    static RecordMarks conds[RECORDS_MARK_SLOTS];
    const int rows[2] = { SEG_TIME_AT, SEG_SPEED_AT };
    const int total[1] = { BEST_AT };
    memset(conds, 0, sizeof conds);
    conds[SLOT_SEGMENT + 0].weather = RECORD_MARK_KNOWN | (RECORD_POLICE_OFF << RECORD_WEATHER_POLICE_SHIFT);
    row_conds = conds;
    run_rows(s_segment, 0, LINE, rows, 2, 0);
    CHECK(any_text("NO COPS"));
    CHECK(!any_text("(CHEATS)"));
    /* the track's totals too (results_mark_total) */
    memset(conds, 0, sizeof conds);
    conds[records_slot_totals(0, 0, 0)].weather = RECORD_MARK_KNOWN;
    conds[records_slot_totals(0, 0, 0)].time = RECORD_TRAFFIC_NONE << RECORD_TIME_TRAFFIC_SHIFT;
    run_rows(s_totals, 0, LINE, total, 1, 0);
    CHECK(any_text("NO CARS"));
    row_conds = NULL;
}
