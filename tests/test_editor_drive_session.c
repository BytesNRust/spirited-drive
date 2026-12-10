/* Drive's session: the edition the scratch player folder gets (editions/studio-test.ini) and the line that makes restomod.cfg use it. */
#include "drive_session.h"

#include "formats/edition_ini.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void edition_of_pieces(void)
{
    DriveSession s;
    char why[200], text[EDITION_MAX_SIZE];
    memset(&s, 0, sizeof s);
    CHECK(drive_session_add_track(&s, "my-track", why, sizeof why));
    CHECK(drive_session_add_car(&s, "my-car", why, sizeof why));
    CHECK(drive_session_add_tweak(&s, "my-tweak", why, sizeof why));
    const int n = drive_session_edition_text(&s, text, sizeof text, why, sizeof why);
    CHECK(n > 0 && (size_t)n == strlen(text));
    static Edition e;
    CHECK(edition_parse((const uint8_t *)text, (size_t)n, &e, why, sizeof why));
    CHECK(strcmp(e.name, "Studio test") == 0);
    CHECK(e.cars == 10 && strcmp(e.car[0], "rx7") == 0 && strcmp(e.car[8], "warrior") == 0 && strcmp(e.car[9], "my-car") == 0);   /* the game's own first: the menus' numbers keep their meaning */
    CHECK(e.tracks == 11 && strcmp(e.track[0], "city") == 0 && strcmp(e.track[10], "my-track") == 0);   /* the hidden one is not listed */
    CHECK(e.tweaks == 1 && strcmp(e.tweak[0], "my-tweak") == 0);
}

static void a_session_of_nothing_is_the_games_own(void)
{
    DriveSession s;
    char why[200], text[EDITION_MAX_SIZE];
    static Edition e;
    memset(&s, 0, sizeof s);
    const int n = drive_session_edition_text(&s, text, sizeof text, why, sizeof why);
    CHECK(n > 0 && edition_parse((const uint8_t *)text, (size_t)n, &e, why, sizeof why) && e.cars == 9 && e.tracks == 10 && e.tweaks == 0);
    CHECK(drive_session_edition_text(&s, text, 20, why, sizeof why) == 0 && why[0] != '\0');   /* too small for it */
}

static void ids_and_repeats_are_refused(void)
{
    DriveSession s;
    char why[200];
    memset(&s, 0, sizeof s);
    CHECK(!drive_session_add_tweak(&s, "has space", why, sizeof why));
    CHECK(!drive_session_add_tweak(&s, "original", why, sizeof why));
    CHECK(!drive_session_add_car(&s, NULL, why, sizeof why));
    CHECK(drive_session_add_track(&s, "t1", why, sizeof why));
    CHECK(!drive_session_add_track(&s, "t1", why, sizeof why) && strstr(why, "t1") != NULL);
    CHECK(s.tracks == 1);
    for (int i = 0; i < 40; ++i) {
        char id[16];
        snprintf(id, sizeof id, "x%d", i);
        if (!drive_session_add_track(&s, id, why, sizeof why)) break;
    }
    CHECK(s.tracks == 32 - 11);   /* the room the game's own tracks leave */
}

static void write_makes_the_file_and_the_line(void)
{
    char dir[] = "/tmp/drive_session_XXXXXX";
    char path[300], why[200], back[EDITION_MAX_SIZE], cfg[200] = "";
    DriveSession s;
    CHECK(mkdtemp(dir) != NULL);
    memset(&s, 0, sizeof s);
    CHECK(drive_session_add_track(&s, "my-track", why, sizeof why));
    snprintf(path, sizeof path, "%s/restomod.cfg", dir);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL && fputs("profile=restomod\n", f) >= 0);
    if (f != NULL) fclose(f);
    CHECK(drive_session_write(dir, &s, why, sizeof why));
    snprintf(path, sizeof path, "%s/editions/studio-test.ini", dir);
    f = fopen(path, "rb");
    const size_t got = f != NULL ? fread(back, 1, sizeof back - 1, f) : 0;
    if (f != NULL) fclose(f);
    back[got] = '\0';
    CHECK(strstr(back, "name=Studio test") != NULL && strstr(back, "my-track") != NULL);
    snprintf(path, sizeof path, "%s/restomod.cfg", dir);
    f = fopen(path, "rb");
    if (f != NULL) cfg[fread(cfg, 1, sizeof cfg - 1, f)] = '\0';
    if (f != NULL) fclose(f);
    CHECK(strcmp(cfg, "profile=restomod\nedition=studio-test\n") == 0);
    CHECK(!drive_session_write("/nonexistent/folder", &s, why, sizeof why) && why[0] != '\0');
    char cmd[400];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir);
    CHECK(system(cmd) == 0);
}

int main(void)
{
    edition_of_pieces();
    a_session_of_nothing_is_the_games_own();
    ids_and_repeats_are_refused();
    write_makes_the_file_and_the_line();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
