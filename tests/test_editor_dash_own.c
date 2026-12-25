/* The car page's own dashboard at the App level (editor/app_dash_own.c): what the window is told to read again, and dash.ini
 * never losing the points placed. A kit that is a bare folder (no game data). */
#include "app_dash_own.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[400];

static App *open_car(const char *name)
{
    App *a = calloc(1, sizeof *a);
    snprintf(a->dir, sizeof a->dir, "%s/%s", root, name);
    mkdir(a->dir, 0755);
    app_dash_own_refresh(a);
    return a;
}

static int put(const App *a, const char *rel, const char *text)
{
    char p[APP_PATH + 64];
    snprintf(p, sizeof p, "%s/%s", a->dir, rel);
    FILE *f = fopen(p, "wb");
    const int ok = f != NULL && fwrite(text, 1, strlen(text), f) == strlen(text);
    return f != NULL && fclose(f) == 0 && ok;
}

static int file_has(const App *a, const char *rel, const char *text)
{
    char p[APP_PATH + 64], bytes[600] = "";
    snprintf(p, sizeof p, "%s/%s", a->dir, rel);
    FILE *f = fopen(p, "rb");
    if (f == NULL) return 0;
    bytes[fread(bytes, 1, sizeof bytes - 1, f)] = '\0';
    fclose(f);
    return strstr(bytes, text) != NULL;
}

/* opening another project replaces the App: the window's pictures must still be told apart */
static void another_car_is_read_again(void)
{
    App *a = open_car("one");
    app_dash_own_open(a);
    const unsigned seen = a->dash_own.changes;
    free(a);
    App *b = open_car("two");
    app_dash_own_open(b);
    CHECK(b->dash_own.open);
    CHECK(b->dash_own.changes != seen);
    free(b);
}

static void a_dial_folded_on_its_centre_keeps_the_last_points(void)
{
    App *a = open_car("folded");
    a->dash_own.p.speed = 180;
    app_dash_own_save(a);
    CHECK(file_has(a, "art-source/dash_own/dash.ini", " 180 mph"));
    a->dash_own.p.speedo[2] = a->dash_own.p.speedo[0], a->dash_own.p.speedo[3] = a->dash_own.p.speedo[1];
    a->dash_own.p.speed = 190;
    app_dash_own_save(a);
    CHECK(file_has(a, "art-source/dash_own/dash.ini", " 180 mph"));   /* the file still reads */
    CHECK(strstr(a->status, "speedo") != NULL);
    free(a);
}

static void a_dash_ini_with_a_mistake_is_kept_aside_and_told(void)
{
    App *a = open_car("typo");
    app_dash_own_save(a);
    CHECK(put(a, "art-source/dash_own/dash.ini", "speedo = mine\n"));
    free(a);
    a = open_car("typo");
    CHECK(strstr(a->status, "line 1") != NULL);
    CHECK(file_has(a, "art-source/dash_own/dash.ini.bak", "speedo = mine"));
    free(a);
}

int main(void)
{
    const char *tmp = getenv("TMPDIR");
    snprintf(root, sizeof root, "%s/dash-own-XXXXXX", tmp != NULL ? tmp : "/tmp");
    if (mkdtemp(root) == NULL) return 1;
    another_car_is_read_again();
    a_dial_folded_on_its_centre_keeps_the_last_points();
    a_dash_ini_with_a_mistake_is_kept_aside_and_told();
    return TEST_REPORT();
}
