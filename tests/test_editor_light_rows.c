/*
 * The Track light window's rows model (editor/light_rows.c): a cell of a node writes one `rows N N` line with all the values, a second edit changes it, Revert takes it off and the file is
 * the same bytes again; the game's budget of writes holds; Copy to... takes a rows line to another time; the game's dump of the made rows is read.
 */
#include "light_rows.h"
#include "light_track_copy.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char FILE_TEXT[] =
    "track CY1\n"
    "\n"
    "time B\n"
    "  brightness 0 3 50\n"
    "  rows 4 6 10 11 12 13 14 15 16 17 18 19 20\n";

enum { NODES = 40 };

static void open_file(LightTrack *f)
{
    char why[LT_WHY];
    CHECK(light_track_parse(FILE_TEXT, sizeof FILE_TEXT - 1, NODES, f, why, sizeof why));
}

static int is_text(const LightTrack *f, const char *want)
{
    size_t size = 0;
    char *const text = light_track_format(f, &size);
    const int ok = text != NULL && strcmp(text, want) == 0;
    if (!ok) fprintf(stderr, "got:\n%s", text != NULL ? text : "(none)");
    free(text);
    return ok;
}

static void cell_edit(void)
{
    static const unsigned char MADE[LT_POINTS] = { 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210 };
    LightTrack f;
    open_file(&f);
    char why[LT_WHY] = "";
    CHECK(light_rows_line(&f, LT_TIME_B, 9) == -1);
    CHECK(light_rows_set_value(&f, LT_TIME_B, 9, 3, 77, MADE, why, sizeof why));
    CHECK(light_rows_line(&f, LT_TIME_B, 9) == 1 && light_track_count(&f, LT_TIME_B, LT_ROWS) == 2);
    CHECK(light_rows_set_value(&f, LT_TIME_B, 9, 4, 0, MADE, why, sizeof why));   /* the same line, the first edit kept */
    LightTrackRows r;
    CHECK(light_track_count(&f, LT_TIME_B, LT_ROWS) == 2 && light_track_get_rows(&f, LT_TIME_B, 1, &r));
    CHECK(r.from == 9 && r.to == 9 && r.value[3] == 77 && r.value[4] == 0 && r.value[0] == 200 && r.value[10] == 210);
    CHECK(light_rows_revert(&f, LT_TIME_B, 9, why, sizeof why) == 1);
    CHECK(is_text(&f, FILE_TEXT));

    /* a node a range writes: the range stays, the node gets its own line with the range's values */
    CHECK(light_rows_line(&f, LT_TIME_B, 5) == 0);
    CHECK(light_rows_set_value(&f, LT_TIME_B, 5, 0, 99, NULL, why, sizeof why));
    CHECK(light_rows_line(&f, LT_TIME_B, 5) == 1 && light_rows_line(&f, LT_TIME_B, 4) == 0);
    CHECK(light_track_get_rows(&f, LT_TIME_B, 1, &r) && r.from == 5 && r.to == 5 && r.value[0] == 99 && r.value[1] == 11);
    CHECK(light_rows_revert(&f, LT_TIME_B, 5, why, sizeof why) == 2);   /* its own line and the range */
    CHECK(light_track_count(&f, LT_TIME_B, LT_ROWS) == 0);

    /* not covered and no made rows: nothing to start from */
    why[0] = '\0';
    CHECK(!light_rows_set_value(&f, LT_TIME_B, 20, 0, 1, NULL, why, sizeof why) && why[0] != '\0');
    CHECK(!light_rows_set_value(&f, LT_TIME_B, NODES, 0, 1, MADE, why, sizeof why));
    CHECK(!light_rows_set_value(&f, LT_TIME_B, 20, LT_POINTS, 1, MADE, why, sizeof why));
    CHECK(!light_rows_set_value(&f, LT_TIME_B, 20, 0, 256, MADE, why, sizeof why));
    light_track_free(&f);
}

/* the line in the file is the game's `rows A B` with the eleven values, in a block of its own time */
static void the_line_written(void)
{
    static const unsigned char MADE[LT_POINTS] = { 0 };
    LightTrack f;
    open_file(&f);
    char why[LT_WHY] = "";
    CHECK(light_rows_set_value(&f, LT_TIME_C, 7, 2, 123, MADE, why, sizeof why));
    size_t size = 0;
    char *const text = light_track_format(&f, &size);
    CHECK(text != NULL && strstr(text, "\ntime C\n  rows 7 7 0 0 123 0 0 0 0 0 0 0 0\n") != NULL);
    free(text);
    light_track_free(&f);
}

/* a time's `rows` lines write each node of the track 64 times in all: the line that passes it is refused, the file left as it was */
static void budget(void)
{
    LightTrack f;
    open_file(&f);
    char why[LT_WHY] = "";
    LightTrackRows all = { 0, NODES - 1, { 0 } };
    for (int k = 0; k < 63; ++k) CHECK(light_track_set_rows(&f, LT_TIME_C, -1, &all, why, sizeof why));
    CHECK(light_track_set_rows(&f, LT_TIME_C, -1, &all, why, sizeof why));
    CHECK(!light_track_set_rows(&f, LT_TIME_C, -1, &all, why, sizeof why) && strstr(why, "rows") != NULL);
    CHECK(light_track_count(&f, LT_TIME_C, LT_ROWS) == 64);
    light_track_free(&f);
}

static void copy_to(void)
{
    LightTrack f;
    open_file(&f);
    char why[LT_WHY] = "";
    LightTrackCopyPlan plan;
    CHECK(light_track_copy_plan(&f, LT_ROWS, LT_TIME_B, 0, 1u << LT_TIME_C, &plan, why, sizeof why));
    CHECK(plan.to[LT_TIME_C].action == LT_COPY_ADD);
    CHECK(light_track_copy_apply(&f, &plan, 0, NULL, why, sizeof why));
    LightTrackRows r;
    CHECK(light_track_get_rows(&f, LT_TIME_C, 0, &r) && r.from == 4 && r.to == 6 && r.value[10] == 20);
    CHECK(light_track_copy_plan(&f, LT_ROWS, LT_TIME_B, 0, 1u << LT_TIME_C, &plan, why, sizeof why) && plan.to[LT_TIME_C].action == LT_COPY_SAME);
    char key[64] = "", value[96] = "";
    CHECK(light_track_copy_key_text(&f, LT_ROWS, LT_TIME_B, 0, key, sizeof key) && strcmp(key, "4..6") == 0);
    CHECK(light_track_copy_value_text(&f, LT_ROWS, LT_TIME_B, 0, value, sizeof value) && strstr(value, "20") != NULL);
    light_track_free(&f);
}

static void dump(const char *dir)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/light_rows_dump.txt", dir);
    FILE *out = fopen(path, "wb");
    CHECK(out != NULL);
    if (out == NULL) return;
    fputs("node 0 1 2 3 4 5 6 7 8 9 10 11 0\nnode 1 21 22 23 24 25 26 27 28 29 30 31 1\n", out);
    fclose(out);
    unsigned char rows[2 * LT_POINTS] = { 0 };
    CHECK(light_rows_read_dump(path, 2, 'B', rows) && rows[0] == 1 && rows[LT_POINTS] == 21 && rows[2 * LT_POINTS - 1] == 31);
    unsigned char three[3 * LT_POINTS];
    CHECK(!light_rows_read_dump(path, 3, 'B', three));   /* a node is missing */
    /* a dump that says its time of day is that time's only: the game may not have made the light again yet */
    out = fopen(path, "wb");
    CHECK(out != NULL);
    if (out == NULL) return;
    fputs("time B\nnode 0 1 2 3 4 5 6 7 8 9 10 11 0\nnode 1 21 22 23 24 25 26 27 28 29 30 31 1\n", out);
    fclose(out);
    memset(rows, 0, sizeof rows);
    CHECK(light_rows_read_dump(path, 2, 'B', rows) && rows[0] == 1 && rows[2 * LT_POINTS - 1] == 31);
    CHECK(!light_rows_read_dump(path, 2, 'A', rows));
    remove(path);
    CHECK(!light_rows_read_dump(path, 2, 'B', rows));
}

int main(int argc, char **argv)
{
    cell_edit();
    the_line_written();
    budget();
    copy_to();
    dump(argc > 1 ? argv[1] : ".");
    return TEST_REPORT();
}
