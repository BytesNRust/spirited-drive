#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#define _DEFAULT_SOURCE
/* The police cars a track can name (editor/police_cars.h): the police=yes cars of the workspace's projects, and the card's list ticked and unticked. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "police_cars.h"
#include "test.h"

static char g_root[256];

static void make(const char *rel)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", g_root, rel);
    mkdir(path, 0777);
}

static void car(const char *folder, const char *card)
{
    char path[512];
    snprintf(path, sizeof path, "cars/%s", folder);
    make(path);
    snprintf(path, sizeof path, "%s/cars/%s/mod.ini", g_root, folder);
    FILE *f = fopen(path, "w");
    if (f != NULL) fputs(card, f), fclose(f);
}

static void test_the_workspace_cars(void)
{
    make("cars");
    car("plain", "id=plain\nname=Plain\nversion=1\ntype=car\nstem=PLAIN\n");
    car("cop-z", "id=cop-z\nname=Zed Police\nversion=1\ntype=car\nstem=COPZ\npolice=yes\n");
    car("cop-a", "id=cop-a\nname=An Interceptor\nversion=1\ntype=car\nstem=COPA\npolice=yes\n");
    car("broken", "no card here\n");
    PoliceCarRow rows[8];
    const int n = police_cars_scan(g_root, rows, 8);
    CHECK_EQ_INT(n, 2);
    CHECK(n == 2 && strcmp(rows[0].id, "cop-a") == 0 && strcmp(rows[0].name, "An Interceptor") == 0);
    CHECK(n == 2 && strcmp(rows[1].id, "cop-z") == 0);
    CHECK_EQ_INT(police_cars_scan("", rows, 8), 0);   /* no workspace */
}

static void test_the_list(void)
{
    char list[64] = "";
    CHECK(!police_list_has(list, "cop-a"));
    CHECK(police_list_set(list, sizeof list, "cop-a", 1));
    CHECK(police_list_set(list, sizeof list, "cop-b", 1));
    CHECK(police_list_set(list, sizeof list, "cop-b", 1));    /* once */
    CHECK(strcmp(list, "cop-a,cop-b") == 0);
    CHECK(police_list_has(list, "cop-b") && !police_list_has(list, "cop"));
    CHECK(police_list_set(list, sizeof list, "cop-a", 0));
    CHECK(strcmp(list, "cop-b") == 0);
    CHECK(police_list_set(list, sizeof list, "c", 1) && police_list_set(list, sizeof list, "d", 1) && police_list_set(list, sizeof list, "e", 1));
    CHECK_EQ_INT(police_list_count(list), 4);
    CHECK(!police_list_set(list, sizeof list, "f", 1));       /* the most a card takes */
    CHECK(strcmp(list, "cop-b,c,d,e") == 0);
}

int main(void)
{
    snprintf(g_root, sizeof g_root, "%s/policecars.XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(g_root) == NULL) return 1;
    test_the_workspace_cars();
    test_the_list();
    char cmd[320];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_root);
    if (system(cmd) != 0) return 1;
    return TEST_REPORT();
}
