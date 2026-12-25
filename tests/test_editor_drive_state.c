/* Drive's kept choice and the Tested state of a project (<project>/studio/drive.ini and state.ini). */
#include "drive_state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void choice_roundtrip(const char *dir)
{
    DriveChoice c, d;
    drive_choice_default(&c);
    CHECK(c.track[0] == '\0' && c.car[0] == '\0' && !c.track_own && !c.car_own); 
    snprintf(c.track, sizeof c.track, "my-track"), c.track_own = 1;
    snprintf(c.car, sizeof c.car, "3"), c.car_own = 0, c.night = 1, c.race = 2;
    CHECK(drive_choice_save(dir, &c));
    drive_choice_default(&d);
    CHECK(drive_choice_load(dir, &d));
    CHECK(strcmp(d.track, "my-track") == 0 && d.track_own == 1 && strcmp(d.car, "3") == 0 && d.car_own == 0 && d.night == 1 && d.race == 2);
    c.track_own = 2, c.car_own = 2;   /* 2: an installed piece of the player's folder */
    CHECK(drive_choice_save(dir, &c));
    drive_choice_default(&d);
    CHECK(drive_choice_load(dir, &d) && d.track_own == 2 && d.car_own == 2);
    drive_choice_default(&d);
    CHECK(!drive_choice_load("/nonexistent/folder", &d) && d.track[0] == '\0');   /* no file: the default, and it says so */
}

static void choice_refuses_bad_ids(const char *dir)
{
    char path[400];
    snprintf(path, sizeof path, "%s/studio/drive.ini", dir);
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f == NULL) return;
    fputs("track=../../etc\ntrack_own=1\ncar=ok-car\ncar_own=1\nnight=7\nrace=7\n", f);
    fclose(f);
    DriveChoice d;
    drive_choice_default(&d);
    CHECK(drive_choice_load(dir, &d));
    CHECK(d.track[0] == '\0' && !d.track_own);   /* an id with more than letters, digits, - and _ is not taken */
    CHECK(strcmp(d.car, "ok-car") == 0 && d.car_own == 1 && d.night == 0);   /* a number that is not 1 is by day */
    CHECK(d.race == 0);   /* a race that is not one of the three is a time trial */
}

/* the car page's dash view shortcuts keep their own last choice (studio/dash_drive.ini) */
static void dash_choice_roundtrip(const char *dir)
{
    DashDriveChoice c, d;
    dash_drive_choice_default(&c);
    CHECK(!c.night && !c.rain && c.screen == 3);   /* by day, dry, 16:9 */
    c.night = 1, c.rain = 1, c.screen = 2;
    CHECK(dash_drive_choice_save(dir, &c));
    dash_drive_choice_default(&d);
    CHECK(dash_drive_choice_load(dir, &d) && d.night == 1 && d.rain == 1 && d.screen == 2);
    char path[400];
    snprintf(path, sizeof path, "%s/studio/dash_drive.ini", dir);
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f == NULL) return;
    fputs("night=9\nrain=x\nscreen=7\n", f);
    fclose(f);
    dash_drive_choice_default(&d);
    CHECK(dash_drive_choice_load(dir, &d) && !d.night && !d.rain && d.screen == 3);   /* a value that is not valid is the default */
}

static void folder_names(void)
{
    static const char *const PATH[][2] = {
        { "/w/cars/my-box", "my-box" },        { "/w/cars/my-box/", "my-box" },   { "my-box", "my-box" },
        { "C:\\w\\tracks\\loop", "loop" },     { "C:\\w\\tracks\\loop\\", "loop" }, { "C:/w\\tracks/loop", "loop" },
    };
    for (size_t i = 0; i < sizeof PATH / sizeof PATH[0]; ++i) {
        char name[64];
        drive_folder_name(PATH[i][0], name, sizeof name);
        CHECK(strcmp(name, PATH[i][1]) == 0);
    }
}

static void tested_state(const char *dir)
{
    CHECK(!drive_tested_is(dir, 0x1234u));   /* nothing recorded */
    CHECK(drive_tested_set(dir, 0x1234u));
    CHECK(drive_tested_is(dir, 0x1234u) && !drive_tested_is(dir, 0x1235u));   /* another build is not tested */
    CHECK(drive_tested_set(dir, 0xdeadbeefu) && drive_tested_is(dir, 0xdeadbeefu) && !drive_tested_is(dir, 0x1234u));
    drive_tested_clear(dir);
    CHECK(!drive_tested_is(dir, 0xdeadbeefu));
    CHECK(!drive_tested_set("/nonexistent/folder", 1u));
}

static void file_hash(const char *dir)
{
    char path[400];
    snprintf(path, sizeof path, "%s/a.bin", dir);
    FILE *f = fopen(path, "wb");
    if (f == NULL) { CHECK(0); return; }
    fputs("one", f);
    fclose(f);
    uint32_t h1 = 0, h2 = 0;
    CHECK(drive_file_hash(path, &h1));
    f = fopen(path, "wb");
    fputs("two", f);
    fclose(f);
    CHECK(drive_file_hash(path, &h2) && h1 != h2);
    CHECK(!drive_file_hash("/nonexistent/file", &h1));
}

int main(void)
{
    char dir[] = "/tmp/drive_state_XXXXXX";
    if (mkdtemp(dir) == NULL) { printf("no temp folder\n"); return 1; }
    char sub[400];
    snprintf(sub, sizeof sub, "%s/studio", dir);
    mkdir(sub, 0755);
    choice_roundtrip(dir);
    dash_choice_roundtrip(dir);
    choice_refuses_bad_ids(dir);
    folder_names();
    tested_state(dir);
    file_hash(dir);
    char cmd[500];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir);
    if (system(cmd) != 0) printf("temp folder left: %s\n", dir);
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
