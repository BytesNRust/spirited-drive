/* test_road_reshape.c: width, splices and what they refuse. Part of that file: included there, where these were, so one run counts every check. */

static void test_width_set(void)
{
    RoadReshapeList list = { 0 };
    ExchangeError err;
    const char *text = "first\tat\tlast\tdx\tdz\nwidth\t30\t60\t14\nwidth\t40\t45\t8\n";
    CHECK_EQ_INT(road_reshape_parse(text, strlen(text), &list, &err), 1);
    CHECK_EQ_INT(list.width_count, 2);
    char out[512];
    CHECK_EQ_INT((int)road_reshape_format(&list, out, sizeof out), (int)strlen(text));
    CHECK(strcmp(out, text) == 0);
    const char *bad = "first\tat\tlast\tdx\tdz\nwidth\t30\t60\t31\n";
    RoadReshapeList other = { 0 };
    CHECK(!road_reshape_parse(bad, strlen(bad), &other, &err));

    size_t size = 0;
    uint8_t *base = road(SPACING, &size), *tri = base != NULL ? malloc(size) : NULL;
    CHECK(tri != NULL);
    if (tri == NULL) { free(base); return; }
    memcpy(tri, base, size);
    RoadReshapeReport report;
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 1);
    CHECK(report.moved > 0);
    CHECK(width_of(base, 31) == 10.0);
    CHECK(width_of(tri, 31) == 14.0);
    CHECK(width_of(tri, 42) == 8.0);
    CHECK(width_of(tri, 26) > 10.0 && width_of(tri, 26) < 14.0);
    CHECK_MEM(tri + TRI_NODES_OFFSET + 10 * TRI_NODE_SIZE, base + TRI_NODES_OFFSET + 10 * TRI_NODE_SIZE, TRI_NODE_SIZE);
    /* a circuit's last node is next to its first: a width set at the join eases across it */
    Tri t;
    memcpy(tri, base, size);
    tri[4] = 1;
    CHECK_EQ_INT(tri_open(&t, tri, size), TRI_OK);
    CHECK(tri_is_circuit(&t));
    const int last = (int)t.node_count - 1;
    RoadReshapeList ring = { 0 };
    ring.width_count = 1;
    ring.width[0] = (RoadWidth){ 0, 20, 14.0 };
    CHECK_EQ_INT(apply(tri, size, &ring, &report, &err), 1);
    CHECK(width_of(tri, last - 3) > 10.0 && width_of(tri, last - 3) < 14.0);
    ring.width[0] = (RoadWidth){ last - 20, last, 14.0 };
    memcpy(tri, base, size);
    tri[4] = 1;
    CHECK_EQ_INT(apply(tri, size, &ring, &report, &err), 1);
    CHECK(width_of(tri, 3) > 10.0 && width_of(tri, 3) < 14.0);
    /* a width too great for the road's own edge is refused, the road untouched */
    list.width_count = 1;
    list.width[0].metres = 40;
    memcpy(tri, base, size);
    CHECK_EQ_INT(apply(tri, size, &list, &report, &err), 0);
    CHECK_MEM(tri, base, size);
    free(tri);
    free(base);
}

static void test_text(void)
{
    RoadReshapeList list = { 2, { { 30, 60, 90, 8.5, -2.25, 0, 0, 0 }, { 100, 104, 110, 0.0, 3.0, 0, 0, 0 } }, 0, { { 0, 0 } }, 0, { { 0, 0, 0 } } }, got;
    ExchangeError err = { { 0 } };
    char text[512];
    const size_t len = road_reshape_format(&list, text, sizeof text);
    CHECK(len > 0);
    CHECK_EQ_INT(road_reshape_parse(text, len, &got, &err), 1);
    CHECK_EQ_INT(got.count, 2);
    CHECK(got.edit[0].first == 30 && got.edit[0].at == 60 && got.edit[0].last == 90);
    CHECK(got.edit[0].dx == 8.5 && got.edit[0].dz == -2.25 && got.edit[1].dz == 3.0);
    CHECK_EQ_INT(road_reshape_format(&list, text, 8), 0);
    static const char bad[] = "# mine\nfirst\tat\tlast\tdx\tdz\n1\t5\t9\tfast\t0\n";
    CHECK_EQ_INT(road_reshape_parse(bad, sizeof bad - 1, &got, &err), 0);
    CHECK(strstr(err.message, "line 3") != NULL);
    static const char headless[] = "1\t5\t9\t1\t0\n";
    CHECK_EQ_INT(road_reshape_parse(headless, sizeof headless - 1, &got, &err), 0);
    CHECK(strstr(err.message, "line 1") != NULL);
    CHECK_EQ_INT(road_reshape_built_index(&list, 75), 75);
}

/* segment s of the base carries s in its first texture byte and its speed byte, so a spliced road says where each of its segments came from */
static void mark_segments(uint8_t *tri, size_t size)
{
    Tri t;
    CHECK_EQ_INT(tri_open(&t, tri, size), TRI_OK);
    for (uint32_t s = 0; s < t.segment_count; ++s) {
        tri[t.terrain_offset + (size_t)s * TRI_SEGMENT_SIZE + 0x0e] = (uint8_t)s;
        tri[TRI_SPEEDS_OFFSET + 3 * s] = (uint8_t)(s + 1);
    }
}

static void put_scenery(uint8_t *tri, size_t size, int i, int node, int x)
{
    uint8_t *s = scenery_of(tri, size, i);
    put_u32(s, (uint32_t)node), s[4] = 1, put_i16(s + 10, x), put_i16(s + 12, 100), put_i16(s + 14, 0);
}

/* the segments of `out` are those of the base in `from`, in order (their texture mark, their speed, the rows' bytes when `rows_too`) */
static void check_segments_from(const uint8_t *out, size_t out_size, const uint8_t *base, size_t size, const int *from, int count, int rows_too)
{
    Tri t, b;
    CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
    CHECK_EQ_INT(tri_open(&b, base, size), TRI_OK);
    CHECK_EQ_INT((int)t.segment_count, count);
    if ((int)t.segment_count != count) return;
    for (int s = 0; s < count; ++s) {
        const uint8_t *got = out + t.terrain_offset + (size_t)s * TRI_SEGMENT_SIZE;
        const uint8_t *was = base + b.terrain_offset + (size_t)from[s] * TRI_SEGMENT_SIZE;
        CHECK_EQ_INT(got[0x0e], from[s]);
        CHECK_EQ_INT(out[TRI_SPEEDS_OFFSET + 3 * s], from[s] + 1);
        if (rows_too) CHECK_MEM(got, was, TRI_SEGMENT_SIZE);
    }
    CHECK_EQ_INT(out[TRI_SPEEDS_OFFSET + 3 * count], 0);
}

static uint8_t *splice(const uint8_t *tri, size_t size, const RoadReshapeList *list, size_t *out_size)
{
    uint8_t *out = NULL;
    ExchangeError err = { { 0 } };
    *out_size = 0;
    if (!road_reshape_splice(tri, size, list, &out, out_size, &err)) fprintf(stderr, "%s\n", err.message);
    return out;
}

static void test_splice_text_and_index(void)
{
    static const char text[] = "first\tat\tlast\tdx\tdz\ncut\t80\t12\ninsert\t40\t8\n10\t25\t40\t3\t0\n";
    RoadReshapeList list, got;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(road_reshape_parse(text, sizeof text - 1, &list, &err), 1);
    CHECK_EQ_INT(list.count, 1);
    CHECK_EQ_INT(list.splice_count, 2);
    CHECK(list.splice[0].at == 80 && list.splice[0].nodes == -12 && list.splice[1].at == 40 && list.splice[1].nodes == 8);
    char again[512];
    const size_t len = road_reshape_format(&list, again, sizeof again);
    CHECK(len > 0);
    CHECK_EQ_INT(road_reshape_parse(again, len, &got, &err), 1);
    CHECK(got.count == 1 && got.splice_count == 2 && got.splice[0].nodes == -12 && got.splice[1].at == 40 && got.splice[1].nodes == 8);
    static const char *const bad[] = { "first\tat\tlast\tdx\tdz\ncut\t80\n", "first\tat\tlast\tdx\tdz\ninsert\t40\t-8\n",
                                       "first\tat\tlast\tdx\tdz\ncut\t80\t8\t1\n", "cut\t80\t8\n" };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) CHECK_EQ_INT(road_reshape_parse(bad[i], strlen(bad[i]), &got, &err), 0);

    CHECK_EQ_INT(road_reshape_built_index(&list, 0), 0);
    CHECK_EQ_INT(road_reshape_built_index(&list, 39), 39);
    CHECK_EQ_INT(road_reshape_built_index(&list, 40), 48);   /* the copy of 32..39 goes in before 40 */
    CHECK_EQ_INT(road_reshape_built_index(&list, 79), 87);
    CHECK_EQ_INT(road_reshape_built_index(&list, 80), -1);
    CHECK_EQ_INT(road_reshape_built_index(&list, 91), -1);
    CHECK_EQ_INT(road_reshape_built_index(&list, 92), 88);
    CHECK_EQ_INT(road_reshape_built_index(&list, 120), 116);
}

/* cut and insert on a straight road: the road closes up or grows by whole segments, each node 6 m on, the scenery follows its node */
static void test_splice_straight(void)
{
    size_t size = 0, out_size = 0;
    uint8_t *tri = road(SPACING, &size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    mark_segments(tri, size);
    put_scenery(tri, size, 0, 10, 100), put_scenery(tri, size, 1, 34, 150), put_scenery(tri, size, 2, 44, 200), put_scenery(tri, size, 3, 100, 300);
    put_scenery(tri, size, 4, NODES - 1, 400);

    RoadReshapeList list = { 0 };
    list.splice_count = 1;
    list.splice[0] = (RoadSplice){ 40, -12 };
    uint8_t *out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        int from[27];
        for (int s = 0; s < 27; ++s) from[s] = s < 10 ? s : s + 3;
        check_segments_from(out, out_size, tri, size, from, 27, 1);
        for (int i = 0; i <= 108; ++i) {
            const TriNode n = node_of(out, out_size, i);
            CHECK(fabs(metres(n.position.z) - i * SPACING) < 0.001 && fabs(metres(n.position.x)) < 0.001 && n.orientation == 0);
        }
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        CHECK_EQ_INT((int)t.scenery_count, 4);   /* node 44's went with the cut */
        CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, 0)), 10);
        CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, 2)), 88);
        CHECK_EQ_INT(get_i16(scenery_of(out, out_size, 2) + 10), 300);
        CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, 3)), 108);
    }
    free(out);

    list.splice[0] = (RoadSplice){ 40, 8 };
    out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        int from[32];
        for (int s = 0; s < 32; ++s) from[s] = s < 10 ? s : s - 2;   /* 10 and 11 are copies of 8 and 9 */
        check_segments_from(out, out_size, tri, size, from, 32, 1);
        for (int i = 0; i <= 128; ++i) CHECK(fabs(metres(node_of(out, out_size, i).position.z) - i * SPACING) < 0.001);
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        static const int at[] = { 10, 34, 42, 52, 108, 128 };   /* node 34 is in the repeated 32..39: its copy at 42, the records still in node order */
        CHECK_EQ_INT((int)t.scenery_count, 6);
        for (int i = 0; i < 6 && t.scenery_count == 6; ++i) CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, i)), at[i]);
        CHECK_EQ_INT(get_i16(scenery_of(out, out_size, 2) + 10), 150);
        CHECK_EQ_INT(road_reshape_scenery_left(tri, size, &list), 0);
    }
    free(out);

    for (int i = 0; i < TRI_SCENERY_NARROW; ++i) put_scenery(tri, size, i, 34, i);   /* a full table, as the CD's nearly are: the copy widens it */
    out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        CHECK_EQ_INT((int)t.scenery_count, 2 * TRI_SCENERY_NARROW);
        CHECK_EQ_INT((int)t.scenery_slots, TRI_SCENERY_MAX);
        CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, 2 * TRI_SCENERY_NARROW - 1)), 42);
        CHECK_EQ_INT(road_reshape_scenery_left(tri, size, &list), 0);
    }
    free(out);

    CHECK(tri_widen_scenery(&tri, &size));
    for (int i = 0; i < TRI_SCENERY_MAX; ++i) put_scenery(tri, size, i, 34, i);   /* past the widest there is no room */
    out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        CHECK_EQ_INT((int)t.scenery_count, TRI_SCENERY_MAX);
        CHECK_EQ_INT(road_reshape_scenery_left(tri, size, &list), TRI_SCENERY_MAX);
    }
    free(out);
    free(tri);
}

/* in a bend: the road after a splice is moved as one rigid piece onto the join, so each node keeps its base neighbour's distance and turn, its rows and
 * scenery turned with it */
static void check_rigid(const uint8_t *out, size_t out_size, const uint8_t *base, size_t size, const int *source, int count)
{
    for (int j = 1; j <= count; ++j) {
        const int i = source[j], before = source[j - 1];
        const TriNode a = node_of(out, out_size, j - 1), b = node_of(out, out_size, j);
        /* the base step that ends where this one does: i-1 to i (at a cut's join, the step into the cut's first node) */
        const int step = before == i - 1 ? i : before + 1;
        const TriNode c = node_of(base, size, step - 1), d = node_of(base, size, step);
        const double apart = hypot(metres(b.position.x - a.position.x), metres(b.position.z - a.position.z));
        const double was = hypot(metres(d.position.x - c.position.x), metres(d.position.z - c.position.z));
        CHECK(fabs(apart - was) < 0.002);
        CHECK(abs((b.position.y - a.position.y) - (d.position.y - c.position.y)) <= 1);
        CHECK(abs(((b.orientation - a.orientation - (d.orientation - c.orientation)) + 0x6000) % 0x4000 - 0x2000) <= 1);
        }
    for (int j = 0; j < count; ++j) {
        const int i = source[j];
        if (i < 0) continue;
        const TriNode n = node_of(out, out_size, j), b = node_of(base, size, i);
        const int turn = (n.orientation - b.orientation) & 0x3fff;
        const uint8_t *got = row_of((uint8_t *)out, out_size, j), *was = row_of((uint8_t *)base, size, i);
        const double c = cos(radians(turn)), s = sin(radians(turn));
        const int x = get_i16(was + 6), z = get_i16(was + 10);
        CHECK(fabs(get_i16(got + 6) - (x * c + z * s)) <= 1.0 && fabs(get_i16(got + 10) - (z * c - x * s)) <= 1.0);
        CHECK(fabs(n.z_orientation - (b.z_orientation * c + b.x_orientation * s)) <= 1.0);
    }
}

static void test_splice_in_a_bend(void)
{
    size_t size = 0, out_size = 0;
    uint8_t *tri = road(SPACING, &size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    for (int i = 0; i <= 120; ++i) put_u32(tri + TRI_NODES_OFFSET + (size_t)i * TRI_NODE_SIZE + 12, (uint32_t)(i * i * 500));   /* a climb, steeper and steeper */
    const RoadReshapeList bend = { 1, { { 30, 60, 90, 25.0, 0.0, 0, 0, 0 } }, 0, { { 0, 0 } }, 0, { { 0, 0, 0 } } };
    RoadReshapeReport report;
    ExchangeError err;
    CHECK_EQ_INT(apply(tri, size, &bend, &report, &err), 1);

    RoadReshapeList list = { 0 };
    list.splice_count = 2;
    list.splice[0] = (RoadSplice){ 48, -8 };
    list.splice[1] = (RoadSplice){ 80, 12 };
    uint8_t *out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        int source[125], j = 0;
        for (int i = 0; i < 48; ++i) source[j++] = i;
        for (int i = 56; i < 80; ++i) source[j++] = i;
        for (int i = 68; i < 80; ++i) source[j++] = i;
        for (int i = 80; i <= 120; ++i) source[j++] = i;
        CHECK_EQ_INT(j, 125);
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        CHECK_EQ_INT((int)t.node_count, 124);
        check_rigid(out, out_size, tri, size, source, 124);
        /* the cut's join: the node after it stands where the first cut node stood, heading as it did */
        const TriNode got = node_of(out, out_size, 48), was = node_of(tri, size, 48);
        CHECK(abs(got.position.x - was.position.x) < 100 && abs(got.position.z - was.position.z) < 100 && got.orientation == was.orientation);
    }
    free(out);
    free(tri);
}

static void refused(const uint8_t *tri, size_t size, RoadSplice a, RoadSplice b, const char *why)
{
    RoadReshapeList list = { 0 };
    list.splice_count = b.nodes != 0 ? 2 : 1;
    list.splice[0] = a, list.splice[1] = b;
    uint8_t *out = NULL;
    size_t out_size = 0;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(road_reshape_splice(tri, size, &list, &out, &out_size, &err), 0);
    CHECK(out == NULL);
    if (strstr(err.message, why) == NULL) { fprintf(stderr, "want \"%s\", got \"%s\"\n", why, err.message); CHECK(0); }
    free(out);
}

static void test_splice_refusals(void)
{
    size_t size = 0, long_size = 0;
    uint8_t *tri = road(SPACING, &size), *big = road_of(310, SPACING, &long_size);
    CHECK(tri != NULL && big != NULL);
    if (tri != NULL && big != NULL) {
        const RoadSplice none = { 0, 0 };
        refused(tri, size, (RoadSplice){ 42, -8 }, none, "whole segments");
        refused(tri, size, (RoadSplice){ 40, 6 }, none, "whole segments");
        refused(tri, size, (RoadSplice){ 0, -8 }, none, "first segment");
        refused(tri, size, (RoadSplice){ 116, -8 }, none, "ends at node 120");
        refused(tri, size, (RoadSplice){ 8, 12 }, none, "before node 8");
        refused(tri, size, (RoadSplice){ 124, 8 }, none, "ends at node 120");
        refused(tri, size, (RoadSplice){ 40, -12 }, (RoadSplice){ 56, 8 }, "overlap");
        refused(tri, size, (RoadSplice){ 8, -92 }, none, "segments");
        refused(big, long_size, (RoadSplice){ 1240, 1160 }, none, "segments");
        tri[4] = 16;   /* a circuit: its ring is a power of two */
        refused(tri, size, (RoadSplice){ 40, -8 }, none, "circuit");
    }
    free(tri);
    free(big);
}

/* the node numbers of a built light or places file follow the splices; a line all cut goes, the rest of a line stays as written */
static void test_splice_lines(void)
{
    RoadReshapeList list = { 0 };
    list.splice_count = 2;
    list.splice[0] = (RoadSplice){ 80, -12 };
    list.splice[1] = (RoadSplice){ 40, 8 };
    static const char text[] = "# tunnel 40 96\ntrack MYROAD1\ntunnel 32 96 lit\r\nsnow 1\nsnow_map 40 80\ntime A\n  sun 150 20 55\n  tunnel_look 90 ff0000\n"
                               "  tunnel_look 40 96 120\n  paint 40 0 0 0 0 0 0 0 0 0 0 9\n  paint 84 5 0 0 0 0 0 0 0 0 0 0\n  lamp 40 150\n  lamp 84 150 ff2000 8\n  brightness 80 90 50\n  tone 0 8 1\n  rows 88 100 1 2 3\n"
                               "canyon 84 120\npresent 40 80\ncar_dim 92 116";
    static const char want[] = "# tunnel 40 96\ntrack MYROAD1\ntunnel 32 92 lit\r\nsnow 1\nsnow_map 40 80\ntime A\n  sun 150 20 55\n  tunnel_look 90 ff0000\n"
                               "  tunnel_look 48 92 120\n  paint 48 0 0 0 0 0 0 0 0 0 0 9\n  lamp 48 150\n  tone 0 8 1\n  rows 88 96 1 2 3\n"
                               "canyon 88 116\npresent 40 80\ncar_dim 88 112";
    size_t len = 0;
    char *got = road_reshape_remap(&list, text, sizeof text - 1, &len);
    CHECK(got != NULL);
    if (got != NULL && (len != sizeof want - 1 || memcmp(got, want, len) != 0)) { fprintf(stderr, "got:\n%.*s\n", (int)len, got); CHECK(0); }
    free(got);

    /* a lamp or paint line of the repeated stretch (32..39) is in the copy too (40..47), with the rest of its line */
    static const char lit[] = "time A\n  lamp 36 150 ff2000 8\n  paint 36 1 2 3\n  lamp 40 90";
    static const char both[] = "time A\n  lamp 36 150 ff2000 8\n  lamp 44 150 ff2000 8\n  paint 36 1 2 3\n  paint 44 1 2 3\n  lamp 48 90";
    got = road_reshape_remap(&list, lit, sizeof lit - 1, &len);
    CHECK(got != NULL);
    if (got != NULL && (len != sizeof both - 1 || memcmp(got, both, len) != 0)) { fprintf(stderr, "got:\n%.*s\n", (int)len, got); CHECK(0); }
    free(got);

    /* a range over nodes of the repeated stretch is over the copy's too: joined where they touch, else a line each */
    static const char spans[] = "tunnel 32 39 lit\ntunnel 20 35\r\ntunnel 36 60 lit\ntime A\n  tone 34 36 1\n  brightness 20 60 50\n  rows 30 33 1 2 3";
    static const char spanned[] = "tunnel 32 47 lit\ntunnel 20 35\r\ntunnel 40 43\r\ntunnel 36 39 lit\ntunnel 44 68 lit\ntime A\n  tone 34 36 1\n  tone 42 44 1\n"
                                  "  brightness 20 68 50\n  rows 30 33 1 2 3\n  rows 40 41 1 2 3";
    got = road_reshape_remap(&list, spans, sizeof spans - 1, &len);
    CHECK(got != NULL);
    if (got != NULL && (len != sizeof spanned - 1 || memcmp(got, spanned, len) != 0)) { fprintf(stderr, "got:\n%.*s\n", (int)len, got); CHECK(0); }
    free(got);

    /* a time takes 64 lines of a kind: where the copies do not fit, no range is copied and the game still reads the file */
    char full[64 * 32 + 16];
    size_t n = (size_t)snprintf(full, sizeof full, "time A\n");
    for (int i = 0; i < 64; ++i) n += (size_t)snprintf(full + n, sizeof full - n, "brightness 34 36 50\n");
    got = road_reshape_remap(&list, full, n, &len);
    CHECK(got != NULL);
    if (got != NULL) CHECK(len == n && memcmp(got, full, n) == 0);
    free(got);
}

/* the same stretch repeated twice (Repeat pressed again): two copies one after the other, scenery, lamps and ranges in each */
static void test_splice_twice(void)
{
    size_t size = 0, out_size = 0;
    uint8_t *tri = road(SPACING, &size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    mark_segments(tri, size);
    put_scenery(tri, size, 0, 34, 150), put_scenery(tri, size, 1, 44, 200);
    RoadReshapeList list = { 0 };
    list.splice_count = 2;
    list.splice[0] = list.splice[1] = (RoadSplice){ 40, 8 };
    uint8_t *out = splice(tri, size, &list, &out_size);
    CHECK(out != NULL);
    if (out != NULL) {
        int from[34];
        for (int s = 0; s < 34; ++s) from[s] = s < 10 ? s : s < 12 ? s - 2 : s - 4;   /* 10, 11 and 12, 13 are copies of 8 and 9 */
        check_segments_from(out, out_size, tri, size, from, 34, 1);
        for (int i = 0; i <= 136; ++i) CHECK(fabs(metres(node_of(out, out_size, i).position.z) - i * SPACING) < 0.001);
        Tri t;
        CHECK_EQ_INT(tri_open(&t, out, out_size), TRI_OK);
        static const int at[] = { 34, 42, 50, 60 };
        CHECK_EQ_INT((int)t.scenery_count, 4);
        for (int i = 0; i < 4 && t.scenery_count == 4; ++i) CHECK_EQ_INT((int)fake_read_u32(scenery_of(out, out_size, i)), at[i]);
        CHECK_EQ_INT(road_reshape_scenery_left(tri, size, &list), 0);
    }
    free(out);
    free(tri);

    static const char lines[] = "texture_gain 36 2\ntime A\n  lamp 36 150 ff2000 8\ntunnel 32 39 lit\nbrightness 20 60 50\ntunnel 36 60 lit";
    static const char want[] = "texture_gain 36 2\ntime A\n  lamp 36 150 ff2000 8\n  lamp 44 150 ff2000 8\n  lamp 52 150 ff2000 8\ntunnel 32 55 lit\nbrightness 20 76 50\ntunnel 36 39 lit\ntunnel 44 47 lit\ntunnel 52 76 lit";
    size_t len = 0;
    char *got = road_reshape_remap(&list, lines, sizeof lines - 1, &len);
    CHECK(got != NULL);
    if (got != NULL && (len != sizeof want - 1 || memcmp(got, want, len) != 0)) { fprintf(stderr, "got:\n%.*s\n", (int)len, got); CHECK(0); }
    free(got);
}

/* the CD's stages end in a closing node of zeros: a copy at the road's end joins the last real node, and the closing node stays zeros */
static void test_splice_zero_closing_node(void)
{
    size_t size = 0, out_size = 0;
    uint8_t *tri = road(SPACING, &size);
    CHECK(tri != NULL);
    if (tri == NULL) return;
    static const uint8_t zeros[TRI_NODE_SIZE];
    memset(tri + TRI_NODES_OFFSET + (size_t)(NODES - 1) * TRI_NODE_SIZE, 0, TRI_NODE_SIZE);
    static const RoadSplice cases[] = { { NODES - 1, 8 }, { 40, 8 }, { 40, -12 }, { NODES - 1 - 12, -12 } };
    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; ++c) {
        RoadReshapeList list = { 0 };
        list.splice_count = 1;
        list.splice[0] = cases[c];
        uint8_t *out = splice(tri, size, &list, &out_size);
        CHECK(out != NULL);
        if (out == NULL) continue;
        const int nodes = NODES - 1 + cases[c].nodes;
        for (int i = 0; i < nodes; ++i) {
            const TriNode n = node_of(out, out_size, i);
            CHECK(fabs(metres(n.position.z) - i * SPACING) < 0.001 && fabs(metres(n.position.x)) < 0.001 && n.orientation == 0);
        }
        CHECK_MEM(out + TRI_NODES_OFFSET + (size_t)nodes * TRI_NODE_SIZE, zeros, TRI_NODE_SIZE);
        free(out);
    }
    free(tri);
}
