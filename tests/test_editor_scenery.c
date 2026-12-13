/* The objects beside an own track's road (M9): trace.json's "scenery" list, version 7. */
#include "project.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    if (f == NULL) return;
    fputs(text, f);
    fclose(f);
}

static const char *get(const char *path)
{
    static char text[4096];
    FILE *f = fopen(path, "rb");
    text[0] = '\0';
    CHECK(f != NULL);
    if (f == NULL) return text;
    text[fread(text, 1, sizeof text - 1, f)] = '\0';
    fclose(f);
    return text;
}

static void release(Trace *t)
{
    free(t->points), free(t->keys), free(t->scenery);
}

#define DIR_NAME "scenery_project"
#define TRACE_FILE DIR_NAME "/trace.json"
#define POINTS "\"points\": [[0, 0], [0, 400], [0, 800], [0, 1200], [0, 1600]]"

static void open_fails(const char *scenery, const char *word)
{
    char text[1024], why[256] = "";
    snprintf(text, sizeof text, "{\"version\": 7, \"width\": 40.0, %s, \"scenery\": [%s]}\n", POINTS, scenery);
    put(TRACE_FILE, text);
    Project p;
    Trace t;
    CHECK(!project_open(DIR_NAME, &p, &t, why, sizeof why));
    CHECK(strstr(why, word) != NULL);
}

int main(void)
{
    char why[256] = "";
    mkdir(DIR_NAME, 0777);
    put(DIR_NAME "/project.ini", "id=scenery\nname=scenery\nauthor=\nstem=SCE\nart=GENERIC.FAM\nredistributable=1\n");
    Project p;
    Trace t, back;

    put(TRACE_FILE, "{\"version\": 7, \"width\": 40.0, " POINTS ",\n \"scenery\": [{\"node\": 3, \"side_m\": 8, \"picture\": 0},\n"
                    "   {\"node\": 40, \"side_m\": -6.5, \"height_m\": 2, \"turn_deg\": -90, \"picture\": 1}]}\n");
    const int opened = project_open(DIR_NAME, &p, &t, why, sizeof why);
    CHECK(opened);
    if (opened) {
        CHECK_EQ_INT(t.scenery_count, 2);
        if (t.scenery_count == 2) {
            CHECK(t.scenery[0].node == 3 && t.scenery[0].side_m == 8 && t.scenery[0].height_m == 0 && t.scenery[0].turn_deg == 0 && t.scenery[0].picture == 0);
            CHECK(t.scenery[1].node == 40 && t.scenery[1].side_m == -6.5 && t.scenery[1].height_m == 2 && t.scenery[1].turn_deg == -90 && t.scenery[1].picture == 1);
        }
        CHECK(project_save_trace(DIR_NAME, &t, why, sizeof why));
        CHECK(strstr(get(TRACE_FILE), "\"version\": 7") != NULL);
        const int again = project_open(DIR_NAME, &p, &back, why, sizeof why);
        CHECK(again);
        if (again) {
            CHECK_EQ_INT(back.scenery_count, t.scenery_count);
            CHECK(back.scenery_count == 2 && memcmp(back.scenery, t.scenery, 2 * sizeof *t.scenery) == 0);
            release(&back);
        }
        /* with none it is written as before */
        t.scenery_count = 0;
        CHECK(project_save_trace(DIR_NAME, &t, why, sizeof why));
        CHECK(strstr(get(TRACE_FILE), "\"version\": 2") != NULL && strstr(get(TRACE_FILE), "scenery") == NULL);
        release(&t);
    }

    /* an older file has no objects, whatever it says */
    put(TRACE_FILE, "{\"version\": 6, \"width\": 40.0, " POINTS ", \"scenery\": [{\"node\": 1, \"picture\": 0}]}\n");
    if (project_open(DIR_NAME, &p, &t, why, sizeof why)) {
        CHECK_EQ_INT(t.scenery_count, 0);
        release(&t);
    } else {
        CHECK(0);
    }

    open_fails("{\"side_m\": 4, \"picture\": 0}", "node");
    open_fails("{\"node\": 2.5, \"picture\": 0}", "node");
    open_fails("{\"node\": 2}", "picture");
    open_fails("{\"node\": 2, \"picture\": 64}", "picture");
    open_fails("{\"node\": 2, \"picture\": 0, \"side_m\": 101}", "side_m");
    return TEST_REPORT();
}
