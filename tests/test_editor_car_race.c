/* Test drive and In-game photo (editor/car_race.c, proc_run.c): the command line and environment built for each kind of car and each preset, the scratch player folder's
 * files, the log's lines, the slot a car has, and the whole job run against a fake game (a shell script that writes the lines the real one does), so no game data is
 * needed. */
#include "car_race.h"
#include "formats/car_paint.h"
#include "test.h"

#include <errno.h>
#include <limits.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char base[512];

static int remove_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw)
{
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

static int index_of(const char *folder)
{
    for (int i = 0; car_export_car(i) != NULL; ++i)
        if (strcmp(car_export_car(i)->folder, folder) == 0) return i;
    return -1;
}

static int has_arg(const RaceCommand *c, const char *word)
{
    for (int i = 0; i < c->argc; ++i)
        if (strcmp(c->argv[i], word) == 0) return 1;
    return 0;
}

static int has_env(const RaceCommand *c, const char *entry)
{
    for (int i = 0; i < c->envc; ++i)
        if (strcmp(c->envp[i], entry) == 0) return 1;
    return 0;
}

static int has_env_key(const RaceCommand *c, const char *key)
{
    const size_t n = strlen(key);
    for (int i = 0; i < c->envc; ++i)
        if (strncmp(c->envp[i], key, n) == 0) return 1;
    return 0;
}

/* 1 when `flag` is followed by `value` in the arguments */
static int arg_pair(const RaceCommand *c, const char *flag, const char *value)
{
    for (int i = 0; i + 1 < c->argc; ++i)
        if (strcmp(c->argv[i], flag) == 0 && strcmp(c->argv[i + 1], value) == 0) return 1;
    return 0;
}

static RaceSetup setup_of(const char *folder, const char *track, int night, int ticks)
{
    RaceSetup s = { 0 };
    s.game = "/g/tnfs", s.cd = "/cd", s.project = "/p/proj", s.user = "/tmp/u", s.car = car_export_car(index_of(folder)), s.track = track, s.night = night, s.photo_ticks = ticks, s.shot = "/tmp/f.ppm";
    return s;
}


#include "editor_car_race_command.h"
#include "editor_car_race_player.h"
#include "editor_car_race_job.h"

int main(int argc, char **argv)
{
    const int draws = argc > 1 && strcmp(argv[1], "draws") == 0;
    if (argc > 1 && !draws) return fprintf(stderr, "usage: test_editor_car_race [draws]\n"), 2;
    snprintf(base, sizeof base, "%s/car_race_test_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(base) == NULL) return 2;
    char real[PATH_MAX];   /* realpath wants PATH_MAX bytes (Linux: 4096; glibc stops the program otherwise) */
    if (realpath(base, real) != NULL) snprintf(base, sizeof base, "%s", real);
    setenv("TMPDIR", base, 1);   /* the scratch folders of the jobs are made here, and counted */
    if (draws) {
        test_traffic_draws();
    } else {
        test_command();
        test_weather_command();
        test_long_inherited_word();
        test_dash_start();
        test_installed_track_command();
        test_installed_tracks_scan();
        test_tracks();
        test_files_and_temp();
        test_player_dir();
        test_player_options();
        test_studio_settings();
    test_studio_unchanged();
    test_studio_controls_files();
    test_studio_from_installed();
        test_log();
        test_ppm();
        test_original_of();
        test_job();
        test_kit_masks();
        test_copy_folder();
        test_drive_command();
        test_drive_job();
        test_drive_pieces_command();
        test_drive_pieces_job();
    test_photo_tweak();
    }
    nftw(base, remove_entry, 16, FTW_DEPTH | FTW_PHYS);   /* what this test made, and only it */
    return TEST_REPORT();
}
