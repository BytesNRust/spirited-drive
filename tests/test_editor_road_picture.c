/* The road's picture per stretch in a track made from scratch (BYTES-510): a road key names a terrain bank of the art and it holds until the next one,
 * trace.json's "road_picture" (version 8) reads and writes back, the editor sets and clears it, and the piece's strips show the bank's letter A. A two-lane
 * half of a 1+2 stretch keeps its own picture. */
#include "app.h"
#include "studio/fsio.h"
#include "formats/track_gen.h"
#include "formats/track_template.h"
#include "formats/track_trace.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[512];

static void path_in(char *out, size_t cap, const char *name) { snprintf(out, cap, "%s/%s", root, name); }

static const char *read_file(const char *path)
{
    static char buf[8192];
    FILE *f = fopen(path, "r");
    buf[0] = '\0';
    if (f != NULL) {
        buf[fread(buf, 1, sizeof buf - 1, f)] = '\0';
        fclose(f);
    }
    return buf;
}

static void check_file_and_app(void)
{
    char dir[600], trace[700];
    path_in(dir, sizeof dir, "road");
    mkdir(dir, 0777);
    snprintf(trace, sizeof trace, "%s/trace.json", dir);
    App *a = calloc(1, sizeof *a), *back = calloc(1, sizeof *back);
    CHECK(a != NULL && back != NULL);
    if (a == NULL || back == NULL) return;
    CHECK(app_open(a, dir, "./tnfs", "", NULL));
    CHECK(a->trace.count > 2);
    app_set_point_road_picture(a, 1, 13);
    CHECK(app_modified(a));
    CHECK_EQ_INT(app_point_road_picture(a, 0), 0);
    CHECK_EQ_INT(app_point_road_picture(a, 1), 13);
    CHECK_EQ_INT(app_point_road_picture(a, 2), 0);   /* an edit is the point's: the road goes back after it, as with the lanes */
    CHECK(app_save(a));
    CHECK(strstr(read_file(trace), "\"version\": 8") != NULL && strstr(read_file(trace), "\"road_picture\": 13") != NULL);
    CHECK(app_open(back, dir, "./tnfs", "", NULL));
    CHECK_EQ_INT(app_point_road_picture(back, 1), 13);
    app_clear_point_road_picture(back, 1);
    app_clear_point_road_picture(back, 2);
    CHECK_EQ_INT(app_point_road_picture(back, 1), 0);
    CHECK(app_save(back));
    CHECK(strstr(read_file(trace), "road_picture") == NULL && strstr(read_file(trace), "\"version\": 8") == NULL);
    app_free(a);
    app_free(back);
    free(a);
    free(back);
}

/* the road band's slot (strip byte 0 right, 5 left) of segment `s` */
static int slot_at(const uint8_t *tri, size_t size, int s, int band)
{
    int n = 0;
    for (size_t at = 0; at + 0x20 < size; ++at)
        if (memcmp(tri + at, "TRKD", 4) == 0 && n++ == s) return tri[at + 0xe + band];
    return -1;
}

static void check_piece(const char *art)
{
    static const TracePoint points[] = { { .x = 0, .z = 0 }, { .x = 0, .z = 200 }, { .x = 0, .z = 400 }, { .x = 0, .z = 600 } };
    TraceKey keys[2];
    memset(keys, 0, sizeof keys);
    keys[0].point = 1, keys[0].has = TRACE_KEY_ROAD_PICTURE, keys[0].road_picture = 13;
    keys[1].point = 2, keys[1].has = TRACE_KEY_LANES, keys[1].lanes = TRACK_GEN_LANES_1_2;
    TrackGenNode *nodes = NULL;
    int count = 0;
    ExchangeError err = { { 0 } };
    uint8_t *tmpl = NULL, *tri = NULL;
    size_t tmpl_n = 0, n = 0;
    CHECK(track_trace_nodes_keyed(points, 4, 40.0, keys, 2, &nodes, &count, &err));
    CHECK(track_template_generic(&tmpl, &tmpl_n, &err));
    CHECK(nodes != NULL && tmpl != NULL && track_generate_nodes_turned(nodes, count, tmpl, tmpl_n, &tri, &n, &err));
    if (tri != NULL) {
        const int last = (count - 1) / 4 - 1;
        CHECK_EQ_INT(slot_at(tri, n, 0, 0), TRACK_GENERIC_SLOT_ROAD);
        CHECK_EQ_INT(slot_at(tri, n, 0, 5), TRACK_GENERIC_SLOT_ROAD);
        CHECK_EQ_INT(slot_at(tri, n, last, 5), 13 * 3);                       /* the one-lane half, on the left */
        CHECK_EQ_INT(slot_at(tri, n, last, 0), TRACK_GENERIC_SLOT_LANES);     /* the two-lane half keeps its own */
    }
    size_t fam_n = 0;
    uint8_t *fam = fsio_read_file(art, &fam_n, &err);
    CHECK(fam != NULL && tri != NULL);
    if (fam != NULL && tri != NULL) {
        CHECK(!track_template_check_fence_art(fam, fam_n, tri, n, &err));   /* GENERIC.FAM has no bank 13 until one is added */
        CHECK(strstr(err.message, "road picture") != NULL);
    }
    free(fam);
    free(nodes);
    free(tmpl);
    free(tri);
}

int main(int argc, char **argv)
{
    const char *tmp = getenv("TMPDIR");
    snprintf(root, sizeof root, "%s/tnfs-editor-road-XXXXXX", tmp != NULL && tmp[0] != '\0' ? tmp : "/tmp");
    if (mkdtemp(root) == NULL) {
        fprintf(stderr, "no scratch folder\n");
        return 1;
    }
    check_file_and_app();
    check_piece(argc > 1 ? argv[1] : "editor/art/GENERIC.FAM");
    return TEST_REPORT();
}
