/* The card and the car's files changed on disk while the car is open (W4, editor/app_card_watch.c): mod.ini with no unsaved edits is read again; with
 * edits it is kept, the state says «Changed on disk» (Reload or Keep mine) and Save asks first; the car file and the textures of art-generated/model/near/bank changing
 * reach the lists, the Model and the Preview (car_serial, mask.generation). An OBJ of art-source/mesh newer than the car file is named (cdisk.newer_obj). A kit made of plain files (no game data). */
#include "app.h"
#include "car_race.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>

static char root[400];

static void path_of(char *out, size_t cap, const char *rel)
{
    snprintf(out, cap, "%s/%s", root, rel);
}

static int put(const char *rel, const char *text)
{
    char p[700];
    path_of(p, sizeof p, rel);
    FILE *f = fopen(p, "wb");
    if (f == NULL) return 0;
    const size_t n = strlen(text);
    const int ok = fwrite(text, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

/* `rel`'s modification time, `seconds` from now */
static int dated(const char *rel, int seconds)
{
    char p[700];
    path_of(p, sizeof p, rel);
    const time_t t = time(NULL) + seconds;
    const struct utimbuf times = { t, t };
    return utime(p, &times) == 0;
}

static int file_has(const char *rel, const char *text)
{
    char p[700], bytes[600] = "";
    path_of(p, sizeof p, rel);
    FILE *f = fopen(p, "rb");
    if (f == NULL) return 0;
    const size_t n = fread(bytes, 1, sizeof bytes - 1, f);
    fclose(f);
    bytes[n] = '\0';
    return strstr(bytes, text) != NULL;
}

static void dir_of(const char *rel)
{
    char p[700];
    path_of(p, sizeof p, rel);
    mkdir(p, 0755);
}

static const char *CARD(int year)
{
    static char text[300];
    static int pad;   /* every card is longer than the last: the size alone tells two writes apart on a clock as coarse as a kernel tick */
    const int n = snprintf(text, sizeof text, "id=boxcar\nname=Box\nversion=1\ntype=car\nstem=C84\nsound_from=911\nyear=%d\n#", year);
    pad++;
    for (int i = 0; i < pad && n + i + 2 < (int)sizeof text; i++) text[n + i] = '#', text[n + i + 1] = '\n', text[n + i + 2] = '\0';
    return text;
}

static App *open_kit(void)
{
    const char *dirs[] = { "build", "build/piece", "build/piece/SIMDATA", "build/piece/SIMDATA/CARFAMS", "art-generated", "art-generated/model", "art-generated/model/near", "art-generated/model/near/bank" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) dir_of(dirs[i]);
    if (!put("mod.ini", CARD(1984)) || !put("build/piece/SIMDATA/CARFAMS/C84.CFM", "cfm one") || !put("art-generated/model/near/bank/0010_rsid.png", "x")) return NULL;
    App *a = calloc(1, sizeof *a);
    if (a == NULL) return NULL;
    app_begin(a, "./tnfs", "", NULL);
    if (!app_open_car(a, root)) return free(a), NULL;
    return a;
}

static const char *year(const App *a)
{
    return a->edit.now.value[CE_YEAR];
}

static void test_the_card(void)
{
    App *a = open_kit();
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK_EQ_INT(app_card_watch(a, 10.0), 0);   /* the first look only records the files */
    CHECK(strcmp(year(a), "1984") == 0);

    /* no unsaved edits: read again at the next look a second on */
    CHECK(put("mod.ini", CARD(1985)));
    CHECK_EQ_INT(app_card_watch(a, 10.9), 0);   /* not yet: the watch looks every 2.5 s */
    CHECK(strcmp(year(a), "1984") == 0);
    CHECK_EQ_INT(app_card_watch(a, 12.6), 1);
    CHECK(strcmp(year(a), "1985") == 0 && !a->cdisk.card_changed && !car_edit_modified(&a->edit));
    CHECK(strstr(a->status, "mod.ini changed on disk") != NULL);
    CHECK_EQ_INT(app_card_watch(a, 15.2), 0);   /* once */

    /* our own Save is not a change on disk */
    CHECK(car_edit_set(&a->edit, CE_YEAR, "1990"));
    CHECK(app_save(a));
    CHECK_EQ_INT(app_card_watch(a, 17.8), 0);
    CHECK(strcmp(year(a), "1990") == 0 && car_edit_can_undo(&a->edit));

    /* unsaved edits: kept, the state says so, Save does not write over the file */
    CHECK(car_edit_set(&a->edit, CE_YEAR, "1991"));
    CHECK(put("mod.ini", CARD(1970)));
    CHECK_EQ_INT(app_card_watch(a, 20.4), 1);
    CHECK(a->cdisk.card_changed && car_edit_modified(&a->edit));
    CHECK(strcmp(year(a), "1991") == 0);
    CHECK(!app_save(a));
    CHECK(strstr(a->status, "mod.ini changed on disk") != NULL);
    CHECK(file_has("mod.ini", "year=1970"));   /* the file is the other program's still */
    CHECK_EQ_INT(app_card_watch(a, 23.0), 0);               /* said once */
    app_card_keep_mine(a);
    CHECK(!a->cdisk.card_changed);
    CHECK(app_save(a));
    CHECK(file_has("mod.ini", "year=1991"));   /* mine, written over */

    /* Reload: the file's card, the edits gone */
    CHECK(car_edit_set(&a->edit, CE_YEAR, "1992"));
    CHECK(put("mod.ini", CARD(1960)));
    CHECK_EQ_INT(app_card_watch(a, 25.6), 1);
    CHECK(a->cdisk.card_changed);
    CHECK(app_card_reload(a));
    CHECK(!a->cdisk.card_changed && !car_edit_modified(&a->edit) && strcmp(year(a), "1960") == 0);

    /* changed between two looks, then Save at once: asked all the same */
    CHECK(car_edit_set(&a->edit, CE_YEAR, "1993"));
    CHECK(put("mod.ini", CARD(1950)));
    CHECK(!app_save(a));
    CHECK(a->cdisk.card_changed);
    CHECK(app_card_reload(a));
    CHECK(strcmp(year(a), "1950") == 0);

    /* a card another program is still writing (not a car's card yet): the open one stays, read at a later look */
    CHECK(put("mod.ini", "id=bo"));
    CHECK_EQ_INT(app_card_watch(a, 28.2), 0);
    CHECK(strcmp(year(a), "1950") == 0 && !a->cdisk.card_changed);
    CHECK(put("mod.ini", CARD(1940)));
    CHECK_EQ_INT(app_card_watch(a, 30.8), 1);
    CHECK(strcmp(year(a), "1940") == 0);
    app_free(a);
    free(a);
}

static void test_the_car_files(void)
{
    App *a = open_kit();
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK_EQ_INT(app_card_watch(a, 1.0), 0);
    const unsigned serial = a->cdisk.serial, generation = a->mask.generation;
    CHECK_EQ_INT(a->car.texture_count, 1);

    /* a texture added: the list, and the Model and the Preview are told */
    CHECK(put("art-generated/model/near/bank/0020_bonn.png", "y"));
    CHECK_EQ_INT(app_card_watch(a, 3.6), 1);
    CHECK_EQ_INT(a->car.texture_count, 2);
    CHECK(a->cdisk.serial == serial && strstr(a->status, "textures changed on disk") != NULL);   /* the list only: the car file is as it was */
    CHECK_EQ_INT(app_card_watch(a, 6.2), 0);

    /* a texture rewritten, the car file rewritten (a build, a new bank) */
    unsigned s = a->cdisk.serial;
    CHECK(put("art-generated/model/near/bank/0020_bonn.png", "yy"));
    CHECK_EQ_INT(app_card_watch(a, 8.8), 1);
    CHECK(a->cdisk.serial == s);
    CHECK(put("build/piece/SIMDATA/CARFAMS/C84.CFM", "cfm two, longer"));
    CHECK_EQ_INT(app_card_watch(a, 11.4), 1);
    CHECK(a->cdisk.serial != s && a->mask.generation != generation && strstr(a->status, "car file changed on disk") != NULL);

    /* a texture gone */
    char p[700];
    path_of(p, sizeof p, "art-generated/model/near/bank/0020_bonn.png");
    CHECK(unlink(p) == 0);
    CHECK_EQ_INT(app_card_watch(a, 14.0), 1);
    CHECK_EQ_INT(a->car.texture_count, 1);

    /* a mask with unsaved edits is never dropped: the files are read when it is saved or closed */
    CHECK_EQ_INT(a->mask.sel, -1);
    app_free(a);
    free(a);
}

/* The Track light test drive plays with the pad the player set in the game (Controls Setup, Game controller): the scratch gets the player's controls.cfg whole, also after
 * the Studio opened, made or closed a project (app_begin runs again then and used to forget the player's folder). */
static int slurp_file(const char *path, char *out, size_t cap)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    const size_t n = fread(out, 1, cap - 1, f);
    fclose(f);
    out[n] = '\0';
    return 1;
}

/* an OBJ saved after the last build is named until a build takes it: at open and at each look */
static void test_a_model_newer_than_the_build(void)
{
    dir_of("art-source");
    dir_of("art-source/mesh");
    CHECK(put("art-source/mesh/near.obj", "v 0 0 0") && dated("art-source/mesh/near.obj", -100));
    CHECK(put("art-source/mesh/far.obj", "v 0 0 0") && dated("art-source/mesh/far.obj", -100));
    App *a = open_kit();
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(strcmp(a->cdisk.newer_obj, "") == 0);   /* both older than the car file */
    CHECK_EQ_INT(app_card_watch(a, 10.0), 0);

    CHECK(dated("art-source/mesh/near.obj", 100));
    CHECK_EQ_INT(app_card_watch(a, 12.6), 1);
    CHECK(strcmp(a->cdisk.newer_obj, "near.obj") == 0);
    CHECK_EQ_INT(app_card_watch(a, 15.2), 0);   /* once */
    CHECK(dated("art-source/mesh/far.obj", 100));
    CHECK_EQ_INT(app_card_watch(a, 17.8), 1);
    CHECK(strcmp(a->cdisk.newer_obj, "near.obj and far.obj") == 0);

    CHECK(dated("build/piece/SIMDATA/CARFAMS/C84.CFM", 200));   /* built again */
    CHECK_EQ_INT(app_card_watch(a, 20.4), 1);
    CHECK(strcmp(a->cdisk.newer_obj, "") == 0);
    app_free(a);
    free(a);

    CHECK(dated("art-source/mesh/near.obj", -100) && dated("art-source/mesh/far.obj", 300));
    a = open_kit();   /* at open too (open_kit writes the car file anew, older than that) */
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(strcmp(a->cdisk.newer_obj, "far.obj") == 0);
    app_free(a);
    free(a);
}

static void test_the_pad_of_the_player(void)
{
    const char *pad =   /* our Controls Setup, page 2/3: gear up X, gear down A, camera B, handbrake Y (not the defaults) */
        "steer=\nsteer_left=axis0-\nsteer_right=axis0+\ngas=axis5+\nbrake=axis4+\ngear_up=button2\ngear_down=button0\ncamera=button1\n"
        "handbrake=button3\nhorn=hat0.4\npause=button7\nnitro=button5\nlook_back=button4\ndeadzone=17\nsensitivity=73\nffb_strength=60\n";
    dir_of("player");
    dir_of("scratch");
    CHECK(put("player/controls.cfg", pad));
    const char config[] = "CFG\x01\x00manual-kmh\x02";   /* the exe's setup (transmission, units): bytes, with a zero inside */
    char file[700];
    path_of(file, sizeof file, "player/config.dat");
    FILE *cf = fopen(file, "wb");
    CHECK(cf != NULL);
    if (cf != NULL) fwrite(config, 1, sizeof config - 1, cf), fclose(cf);
    CHECK(put("player/port.cfg", "profile=stock\nanalog_pad=1\nbrake_over_gas=1\nmenu_pad_cancel=1\n"));
    CHECK(put("scratch/port.cfg", "profile=restomod\nfullscreen=0\n"));
    char player[500], scratch[500], path[700], got[1200];
    path_of(player, sizeof player, "player");
    path_of(scratch, sizeof scratch, "scratch");
    car_race_set_player(player);
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a == NULL) return;
    app_begin(a, "./tnfs", "", NULL);   /* a project opens, is made or is closed: the Studio begins again with the user folder it started with */
    char why[200] = "";
    CHECK(car_race_player_whole(scratch, why, sizeof why));
    path_of(path, sizeof path, "scratch/controls.cfg");
    CHECK(slurp_file(path, got, sizeof got) && strcmp(got, pad) == 0);
    path_of(path, sizeof path, "scratch/config.dat");
    FILE *g = fopen(path, "rb");
    char bytes[64] = "";
    const size_t nb = g != NULL ? fread(bytes, 1, sizeof bytes, g) : 0;
    if (g != NULL) fclose(g);
    CHECK(nb == sizeof config - 1 && memcmp(bytes, config, nb) == 0);   /* manual and km/h travel with it */
    path_of(path, sizeof path, "scratch/port.cfg");
    CHECK(slurp_file(path, got, sizeof got));
    CHECK(strstr(got, "profile=restomod\n") != NULL && strstr(got, "profile=stock") == NULL && strstr(got, "analog_pad=1\n") != NULL && strstr(got, "brake_over_gas=1\n") != NULL && strstr(got, "menu_pad_cancel=1\n") != NULL);
    free(a);
    car_race_set_player(NULL);
    path_of(path, sizeof path, "scratch/controls.cfg");
    unlink(path);
    const char *gone[] = { "player/controls.cfg", "player/config.dat", "player/port.cfg", "scratch/config.dat", "scratch/port.cfg" };
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; i++) {
        path_of(path, sizeof path, gone[i]);
        unlink(path);
    }
    rmdir(scratch);
    rmdir(player);
}

int main(void)
{
    const char *tmp = getenv("TMPDIR");
    snprintf(root, sizeof root, "%s/tnfs-card-reload-XXXXXX", tmp != NULL && tmp[0] != '\0' ? tmp : "/tmp");
    if (mkdtemp(root) == NULL) {
        fprintf(stderr, "no scratch folder\n");
        return 1;
    }
    test_the_card();
    test_the_car_files();
    test_the_pad_of_the_player();
    test_a_model_newer_than_the_build();
    char cmd[600];
    const char *files[] = { "mod.ini", "mod.ini.tmp", "build/piece/SIMDATA/CARFAMS/C84.CFM", "art-generated/model/near/bank/0010_rsid.png", "art-generated/model/near/bank/0020_bonn.png" };
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) {
        path_of(cmd, sizeof cmd, files[i]);
        unlink(cmd);
    }
    const char *dirs[] = { "art-generated/model/near/bank", "art-generated/model/near", "art-generated/model", "art-generated", "build/piece/SIMDATA/CARFAMS", "build/piece/SIMDATA", "build/piece", "build" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        path_of(cmd, sizeof cmd, dirs[i]);
        rmdir(cmd);
    }
    rmdir(root);
    return TEST_REPORT();
}
