/* The Track light window's test drive (editor/light_drive.h, the light tuning design, piece 1): the command and environment of the live game, and the job against a fake
 * game (a shell script that records what it was given and waits): the working copy is in the scratch folder the game sees, the light editor is on, the game gets a real
 * window (no dummy drivers) and none of the person's TNFS_* or SDL_*, an update rewrites the copy whole, a run can be stopped, a failing game is reported, and the
 * scratch folder is gone after each. */
#include "light_drive.h"
#include "light_photo.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char dir[512], fake[1024], record[1024];

static void write_text(const char *path, const char *text, int exec)
{
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f == NULL) return;
    fputs(text, f);
    fclose(f);
    if (exec) chmod(path, 0755);
}

static char *read_all(const char *path)
{
    static char buf[16384];
    buf[0] = '\0';
    FILE *f = fopen(path, "r");
    if (f != NULL) {
        const size_t n = fread(buf, 1, sizeof buf - 1, f);
        buf[n] = '\0';
        fclose(f);
    }
    return buf;
}

static const char FAKE[] =
    "#!/bin/sh\n"
    "mods= track= node= user= zip=\n"
    "while [ $# -gt 0 ]; do case $1 in --mods) mods=$2; shift;; --drive) track=$2; shift;; --node) node=$2; shift;; --user) user=$2; shift;; --install) zip=$2; shift;; esac; shift; done\n"
    "if [ -n \"$zip\" ]; then echo \"$zip\" >> \"$user/../installs\"; case $FAKE_INSTALL in fail) echo 'not a mod' >&2; exit 4;; esac; mkdir -p \"$user/mods/tweak-a\"; exit 0; fi\n"
    "{ cat \"$user/editions/studio-test.ini\" 2>/dev/null; grep edition \"$user/restomod.cfg\" 2>/dev/null; } > \"$FAKE_RECORD.edition\"\n"
    "{\n"
    "  echo \"track=$track node=$node time=$TNFS_LIGHT_TIME start=$TNFS_START_NODE weather=$TNFS_WEATHER edit=$TNFS_LIGHT_EDIT video=$SDL_VIDEO_DRIVER audio=$SDL_AUDIO_DRIVER frames=$TNFS_FRAMES auto=$TNFS_AUTOPILOT person=$TNFS_PERSON kept=$KEEP_ME\"\n"
    "  ls \"$mods/track_light\"; cat \"$mods\"/track_light/*.txt; echo ---; cat \"$mods\"/track/*.txt 2>/dev/null\n"
    "  echo \"masks=$TNFS_TRACK_MASKS\"\n"
    "} > \"$FAKE_RECORD\"\n"
    "case $FAKE_MODE in\n"
    "  fail) echo 'the game says: no such track' >&2; exit 3;;\n"
    "  quit) exit 0;;\n"
    "esac\n"
    "sleep 30\n";

static void test_weather_words(void)
{
    CHECK(strcmp(light_drive_weather_word(0), "clear") == 0 && strcmp(light_drive_weather_word(1), "fog") == 0);
    CHECK(strcmp(light_drive_weather_word(2), "rain") == 0 && strcmp(light_drive_weather_word(3), "storm") == 0);
    CHECK(strcmp(light_drive_weather_name(0), "Clear") == 0 && strcmp(light_drive_weather_name(3), "Storm") == 0);
    CHECK(light_drive_weather_word(4) == NULL && light_drive_weather_word(-1) == NULL && light_drive_weather_name(4) == NULL);
    CHECK_EQ_INT(light_drive_weather_clamp(9), 0);
    CHECK_EQ_INT(light_drive_weather_clamp(2), 2);
}

static int has(char *const *v, const char *want)
{
    for (; *v != NULL; ++v)
        if (strcmp(*v, want) == 0) return 1;
    return 0;
}

/* the nine stages, each at both ends: the node count of the road, Y = nodes - 181; a circuit is left as it is */
static void test_playable_node(void)
{
    static const struct { const char *track; unsigned nodes; } STAGES[9] = {
        { "AL1", 2080 }, { "AL2", 2312 }, { "AL3", 2168 }, { "CL1", 1920 }, { "CL2", 1840 }, { "CL3", 1840 }, { "CY1", 1920 }, { "CY2", 1760 }, { "CY3", 2200 } };
    for (int i = 0; i < 9; ++i) {
        const unsigned y = STAGES[i].nodes - 181;
        CHECK_EQ_INT(light_drive_node(STAGES[i].track, STAGES[i].nodes, 0), 12);
        CHECK_EQ_INT(light_drive_node(STAGES[i].track, STAGES[i].nodes, 11), 12);
        CHECK_EQ_INT(light_drive_node(STAGES[i].track, STAGES[i].nodes, 12), 12);
        CHECK_EQ_INT(light_drive_node(STAGES[i].track, STAGES[i].nodes, 13), 13);
        CHECK_EQ_INT(light_drive_node(STAGES[i].track, STAGES[i].nodes, y - 3), y - 3);
        CHECK_EQ_INT(light_drive_node(STAGES[i].track, STAGES[i].nodes, y - 2), y - 3);
        CHECK_EQ_INT(light_drive_node(STAGES[i].track, STAGES[i].nodes, y), y - 3);
        CHECK_EQ_INT(light_drive_node(STAGES[i].track, STAGES[i].nodes, STAGES[i].nodes - 1), y - 3);
    }
    CHECK_EQ_INT(light_drive_node("AL2", 2312, 5), 12);
    CHECK_EQ_INT(light_drive_node("AL2", 2312, 2131), 2128);   /* Y is 2131: the last start that runs is 2129, the clamp keeps one more node of margin */
    CHECK_EQ_INT(light_drive_node("TR1", 900, 0), 0);          /* circuits: laps, no node limit */
    CHECK_EQ_INT(light_drive_node("TR4", 900, 899), 899);
    CHECK_EQ_INT(light_drive_node("AL1", 100, 50), 50);        /* a road too short for a stage's race (a test fixture): left as it is */
}

/* the drive's render scale is the player's own (1, 2 or 3; 2 with none set), and the window, 16:9 and the light effects stay forced */
static void test_drive_render_scale(void)
{
    static const struct { const char *player_text; int want; } CASES[] = {
        { "render_scale=2\nformat=4:3\n", 2 }, { "render_scale=1\nformat=4:3\n", 1 }, { "render_scale=3\n", 3 }, { "fov_adjust=10\n", 2 }, { NULL, 2 } };
    for (int i = 0; i < 5; ++i) {
        char player[600], user[600], path[700], why[LIGHT_DRIVE_WHY] = "";
        snprintf(player, sizeof player, "%s/scale_player%d", dir, i), snprintf(user, sizeof user, "%s/scale_user%d", dir, i);
        mkdir(player, 0700), mkdir(user, 0700);
        if (CASES[i].player_text != NULL) {
            snprintf(path, sizeof path, "%s/restomod.cfg", player);
            write_text(path, CASES[i].player_text, 0);
        }
        car_race_set_player(player);
        CHECK(car_race_user_files(user, 0, NULL, why, sizeof why) && car_race_player_whole(user, why, sizeof why) && car_race_force_max_look(user, why, sizeof why));
        snprintf(path, sizeof path, "%s/restomod.cfg", user);
        const char *text = read_all(path);
        char want[32];
        snprintf(want, sizeof want, "render_scale=%d\n", CASES[i].want);
        const char *first = strstr(text, "render_scale=");
        CHECK(first != NULL && strstr(first + 1, "render_scale=") == NULL && strncmp(first, want, strlen(want)) == 0);   /* one line, the player's */
        CHECK(strstr(text, "format=16:9\n") != NULL && strstr(text, "fullscreen=0\n") != NULL && strstr(text, "lamp_halos=1\n") != NULL && strstr(text, "sun_shadow=1\n") != NULL);   /* the rest is still forced */
    }
    car_race_set_player(NULL);
}

/* a word of the person's environment longer than any Studio makes itself (a nix shell's NIX_CFLAGS_COMPILE is 13 KB) */
static char *long_word(void)
{
    static char word[3 * RACE_WORD_MAX];
    const int n = snprintf(word, sizeof word, "NIX_CFLAGS_COMPILE=");
    memset(word + n, 'x', sizeof word - 1 - (size_t)n);
    word[sizeof word - 1] = '\0';
    return word;
}

static void test_long_inherited_word(void)
{
    char *const base[] = { "PATH=/usr/bin", long_word(), "KEEP_ME=yes", NULL };
    LightDriveSetup s = { "/g/tnfs", "/cd", "/u", "/m", { 0 }, 'N', 1596, 2, NULL, NULL, 0, NULL, 0, 0, 0 };
    snprintf(s.track, sizeof s.track, "CY1");
    RaceCommand c;
    char why[LIGHT_DRIVE_WHY] = "";
    CHECK(light_drive_command(&s, base, &c, why, sizeof why));
    CHECK(has(c.envp, long_word()) && has(c.envp, "KEEP_ME=yes"));
    car_race_command_free(&c);
}

/* the text after `prefix` ("TNFS_VIEW=") in the environment `v`, "" when it has no such entry */
static const char *env_of(char *const *v, const char *prefix)
{
    for (; *v != NULL; ++v)
        if (strncmp(*v, prefix, strlen(prefix)) == 0) return *v + strlen(prefix);
    return "";
}

/* the value of `key` in the file `path` ("key=value" lines; the last one wins, as the game reads them), "" when it has none */
static const char *key_in(const char *path, const char *key, char *out, size_t cap)
{
    char *text = read_all(path);
    out[0] = '\0';
    const size_t n = strlen(key);
    for (const char *line = text; text != NULL && line != NULL && *line != '\0';) {
        const char *end = strchr(line, '\n');
        if (strncmp(line, key, n) == 0 && line[n] == '=') snprintf(out, cap, "%.*s", (int)(end != NULL ? (size_t)(end - line) - n - 1 : strlen(line + n + 1)), line + n + 1);
        line = end != NULL ? end + 1 : NULL;
    }
    return out;
}

/* Photo at node and Test drive give the same sun and the same light (point 15 of notes/anuncio-estado-2026-11-25.md): the light is the game's own, from the track's light file, the
 * time and the node, so what can differ is what Studio hands the game. On the 16 CD tracks x the 4 moments, at one node each: the two commands name the same track, the same working
 * copy folder, the same time of day, node, weather, camera and masks; the player files each makes carry the same time and the same sun; and neither gives the game a key that
 * changes the light that the other leaves out. (Measured once against the real game, 64 pairs: notes/photo-drive-same-light-2026-11-25.md.) */
static void test_photo_and_drive_same_light(void)
{
    static const char *const TRACKS[16] = { "AL1", "AL2", "AL3", "CL1", "CL2", "CL3", "CY1", "CY2", "CY3", "TR1", "TR2", "TR3", "TR4", "TR5", "TR6", "TR7" };
    static const char LETTERS[4] = { 'A', 'B', 'C', 'N' };
    char *const base[] = { "PATH=/usr/bin", NULL };
    char pdir[600], ddir[600], a[64], b[64];
    snprintf(pdir, sizeof pdir, "%s/photo_user", dir), snprintf(ddir, sizeof ddir, "%s/drive_user", dir);
    mkdir(pdir, 0700), mkdir(ddir, 0700);
    for (int t = 0; t < 16; ++t)
        for (int l = 0; l < 4; ++l) {
            const unsigned node = 300u + (unsigned)t;
            LightPhotoSetup p = { "/g/tnfs", "/cd", pdir, "/m", { 0 }, LETTERS[l], node, 3, 0, 4, "/shot.ppm", "/masks" };
            LightDriveSetup d = { "/g/tnfs", "/cd", ddir, "/m", { 0 }, LETTERS[l], node, 0, "/masks", NULL, 3, NULL, 0, 0, 0 };
            snprintf(p.track, sizeof p.track, "%s", TRACKS[t]), snprintf(d.track, sizeof d.track, "%s", TRACKS[t]);
            RaceCommand pc, dc;
            char why[LIGHT_DRIVE_WHY] = "";
            CHECK(light_photo_command(&p, base, &pc, why, sizeof why) && light_drive_command(&d, base, &dc, why, sizeof why));
            const char *const word = light_photo_time_word(LETTERS[l]);
            char want[64];
            CHECK(has(pc.argv, "--drive") && has(dc.argv, "--drive") && has(pc.argv, TRACKS[t]) && has(dc.argv, TRACKS[t]) && has(pc.argv, "--mods") && has(dc.argv, "--mods") && has(pc.argv, "/m") && has(dc.argv, "/m"));
            snprintf(want, sizeof want, "TNFS_LIGHT_TIME=%s", word);
            CHECK(has(pc.envp, want) && has(dc.envp, want));
            snprintf(want, sizeof want, "TNFS_START_NODE=%u", node);
            CHECK(has(pc.envp, want) && has(dc.envp, want));
            CHECK(has(pc.envp, "TNFS_WEATHER=clear") && has(dc.envp, "TNFS_WEATHER=clear"));
            CHECK(strcmp(env_of(pc.envp, "TNFS_VIEW="), env_of(dc.envp, "TNFS_VIEW=")) == 0 && env_of(pc.envp, "TNFS_VIEW=")[0] != '\0');
            CHECK(has(pc.envp, "TNFS_MIDDAY=1") && has(dc.envp, "TNFS_MIDDAY=1"));   /* the midday art, as a race takes it */
            CHECK(has(pc.envp, "TNFS_TRACK_MASKS=/masks") && has(dc.envp, "TNFS_TRACK_MASKS=/masks"));
            car_race_command_free(&pc), car_race_command_free(&dc);
            CHECK(car_race_user_files(pdir, LETTERS[l] == 'N', NULL, why, sizeof why) && car_race_force_light(pdir, why, sizeof why));
            CHECK(car_race_user_files(ddir, LETTERS[l] == 'N', NULL, why, sizeof why) && car_race_force_max_look(ddir, why, sizeof why));
            char pf[700], df[700];
            snprintf(pf, sizeof pf, "%s/restomod.cfg", pdir), snprintf(df, sizeof df, "%s/restomod.cfg", ddir);
            static const char *const SAME[] = { "light_time", "sun_shadow", "lamp_halos", "shine_soft", "reflectors", "headlight_beams", "light_effects", "car_colours", "body_shine", "fog", "fog_sample", "sky_fill", "sky_fill_below", "perspective", "lamp_flares", "car_soft_shadow", "texture_filter", NULL };
            for (int k = 0; SAME[k] != NULL; ++k) CHECK(strcmp(key_in(pf, SAME[k], a, sizeof a), key_in(df, SAME[k], b, sizeof b)) == 0);
            CHECK(strcmp(key_in(pf, "light_time", a, sizeof a), l == 3 ? "night" : "day") == 0);
            static const char *const ON[] = { "sun_shadow", "lamp_halos", "shine_soft", "reflectors", "headlight_beams", NULL };   /* the light keys: on in the photo, whatever the profile says */
            for (int k = 0; ON[k] != NULL; ++k) CHECK(strcmp(key_in(pf, ON[k], a, sizeof a), "1") == 0);
        }
}

static void test_command(void)
{
    char *const base[] = { "PATH=/usr/bin", "TNFS_PERSON=1", "SDL_VIDEO_DRIVER=dummy", "KEEP_ME=yes", NULL };
    LightDriveSetup s = { "/g/tnfs", "/cd", "/u", "/m", { 0 }, 'N', 1596, 2, NULL, NULL, 0, NULL, 0, 0, 0 };
    snprintf(s.track, sizeof s.track, "CY1");
    RaceCommand c;
    char why[LIGHT_DRIVE_WHY] = "";
    CHECK(light_drive_command(&s, base, &c, why, sizeof why));
    CHECK(strcmp(c.argv[0], "/g/tnfs") == 0 && has(c.argv, "--data") && has(c.argv, "/cd") && has(c.argv, "--user") && has(c.argv, "/u") && has(c.argv, "--mods") && has(c.argv, "/m"));
    CHECK(has(c.argv, "--drive") && has(c.argv, "CY1"));
    CHECK(!has(c.argv, "--screenshot"));   /* a window, not a photo */
    CHECK(has(c.argv, "--type") && has(c.argv, "0") && !has(c.argv, "--racers"));   /* the game's time trial (docs/track-editor.md): the player alone, no rivals, no police, no traffic */
    CHECK(has(c.envp, "TNFS_LIGHT_EDIT=1") && has(c.envp, "TNFS_LIGHT_TIME=night") && has(c.envp, "TNFS_START_NODE=1596") && has(c.envp, "TNFS_WEATHER=rain"));
    CHECK(has(c.envp, "PATH=/usr/bin") && has(c.envp, "KEEP_ME=yes"));
    CHECK(has(c.envp, "TNFS_MUSIC=0"));   /* the drive plays no music: the setting travels in this run's environment, never in a file of the person */
    CHECK(has(c.envp, "TNFS_VIEW=1"));   /* the preview's camera (the bumper by default): the drive starts from it */
    CHECK(!has(c.envp, "TNFS_PERSON=1") && !has(c.envp, "SDL_VIDEO_DRIVER=dummy"));   /* the person's own game variables do not change the drive */
    for (char *const *e = c.envp; *e != NULL; ++e) CHECK(strncmp(*e, "SDL_", 4) != 0 && strncmp(*e, "TNFS_FRAMES", 11) != 0 && strncmp(*e, "TNFS_AUTOPILOT", 14) != 0);
    car_race_command_free(&c);
    s.car = 3 + 1, s.race = 2;   /* the car of the menu and the race type the Retouch's Drive window picks */
    CHECK(light_drive_command(&s, NULL, &c, why, sizeof why) && has(c.argv, "--car") && has(c.argv, "3") && has(c.argv, "2"));
    car_race_command_free(&c);
    s.car = 0, s.race = 0;
    CHECK(light_drive_command(&s, NULL, &c, why, sizeof why) && !has(c.argv, "--car"));   /* none picked: the game's own */
    car_race_command_free(&c);
    s.view = 4;   /* Chase far */
    CHECK(light_drive_command(&s, NULL, &c, why, sizeof why) && has(c.envp, "TNFS_VIEW=4"));
    car_race_command_free(&c);
    s.view = 0;
    s.masks = "/scratch/masks";
    CHECK(light_drive_command(&s, NULL, &c, why, sizeof why) && has(c.envp, "TNFS_TRACK_MASKS=/scratch/masks"));
    car_race_command_free(&c);
    CHECK(light_drive_command(&s, NULL, &c, why, sizeof why) && !has(c.envp, "TNFS_WINDOW_POS=1500,40"));   /* no place given: the game's own */
    car_race_command_free(&c);
    s.window = "1500,40";
    CHECK(light_drive_command(&s, NULL, &c, why, sizeof why) && has(c.envp, "TNFS_WINDOW_POS=1500,40"));   /* beside Studio */
    car_race_command_free(&c);
    s.letter = 'X';
    CHECK(!light_drive_command(&s, NULL, &c, why, sizeof why) && strstr(why, "time") != NULL);
    s.letter = 'B', s.weather = 7;
    CHECK(!light_drive_command(&s, NULL, &c, why, sizeof why) && strstr(why, "weather") != NULL);
    s.weather = 0, snprintf(s.track, sizeof s.track, "cy1");
    CHECK(!light_drive_command(&s, NULL, &c, why, sizeof why) && strstr(why, "track") != NULL);
    s.mods = NULL, snprintf(s.track, sizeof s.track, "CY1");
    CHECK(!light_drive_command(&s, NULL, &c, why, sizeof why));
}

/* a whole track's stage (the Light step of a kit): the game drives the installed piece by its id, on that stage; the track is the stage's root, the light file's name */
static void test_command_own_stage(void)
{
    LightDriveSetup s = { "/g/tnfs", "/cd", "/u", "/m", "MYROAD2", 'B', 40, 0, NULL, NULL, 0, "my-road", 2, 0, 0 };
    RaceCommand c;
    char why[LIGHT_DRIVE_WHY] = "";
    CHECK(light_drive_command(&s, NULL, &c, why, sizeof why));
    CHECK(has(c.argv, "--drive") && has(c.argv, "my-road") && !has(c.argv, "MYROAD2"));
    CHECK(has(c.envp, "TNFS_DRIVE_STAGE=2") && has(c.envp, "TNFS_LIGHT_TIME=day"));
    car_race_command_free(&c);
    s.piece = "my road";
    CHECK(!light_drive_command(&s, NULL, &c, why, sizeof why) && strstr(why, "id") != NULL);
    CHECK_EQ_INT(light_drive_stage_node(2312, 0, 0), 12);
    CHECK_EQ_INT(light_drive_stage_node(100, 50, 0), 50);
    CHECK_EQ_INT(light_drive_kit_node(0, 2312, 0, 0), 12);
    CHECK_EQ_INT(light_drive_kit_node(1, 2312, 0, 0), 0);   /* a circuit's rally road counts laps: no node limit */
    CHECK_EQ_INT(light_drive_kit_node(1, 2312, 2311, 600), 2311);
    /* an added stage's race ends its run_off= before the road's end (0: the CD's 181) */
    CHECK_EQ_INT(light_drive_stage_node(2312, 2311, 0), 2312 - 181 - 3);
    CHECK_EQ_INT(light_drive_stage_node(2312, 2311, 600), 2312 - 600 - 3);
    CHECK_EQ_INT(light_drive_stage_node(2312, 2311, 60), 2312 - 60 - 3);
    CHECK_EQ_INT(light_drive_kit_node(0, 2312, 2311, 600), 2312 - 600 - 3);
    CHECK_EQ_INT(light_drive_stage_node(600, 500, 600), 500);   /* no raced part to keep to */
}

static void run_to_end(LightDriveJob *job)
{
    for (int i = 0; i < 2000 && light_drive_poll(job); ++i) usleep(10000);
}

static void wait_record(void)
{
    for (int i = 0; i < 500 && strstr(read_all(record), "masks=") == NULL; ++i) usleep(10000);   /* the script's last line: the file is written whole */
}

static void test_job(void)
{
    LightDriveJob job;
    memset(&job, 0, sizeof job);
    char why[LIGHT_DRIVE_WHY] = "";
    setenv("FAKE_RECORD", record, 1);
    setenv("TNFS_PERSON", "1", 1);
    setenv("SDL_VIDEO_DRIVER", "dummy", 1);
    setenv("KEEP_ME", "yes", 1);
    unlink(record);
    unsetenv("FAKE_MODE");
    const char light[] = "# tnfs track light 2\ntrack CY1\ntunnel 3 4\ntime B\n  brightness 1 2 90\n";
    char player[512];   /* the person's own settings: the drive shows the game as they set it up */
    snprintf(player, sizeof player, "%s/drive_player_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    CHECK(mkdtemp(player) != NULL);
    char player_cfg[560];
    snprintf(player_cfg, sizeof player_cfg, "%s/restomod.cfg", player);
    FILE *pf = fopen(player_cfg, "wb");
    CHECK(pf != NULL && fputs("fov_adjust=10\nfullscreen=1\nformat=4:3\nrender_scale=1\nlamp_flares=0\nbody_shine=0\nsun_shadow=0\nwipers=0\nanalog_pad=1\nunits=kmh\n", pf) >= 0);
    if (pf != NULL) fclose(pf);
    char player_controls[560];   /* the gamepad's map is the person's own */
    snprintf(player_controls, sizeof player_controls, "%s/controls.cfg", player);
    const char controls[] = "steer_left=axis0-\nsteer_right=axis0+\nthrottle=axis5\nbrake=axis4\n";
    write_text(player_controls, controls, 0);
    car_race_set_player(player);
    CHECK(light_drive_start(&job, fake, "/cd", "CY1", 'B', 77, 1, light, strlen(light), why, sizeof why));
    CHECK_EQ_INT(job.state, LIGHT_DRIVE_RUNNING);
    wait_record();
    char *seen = read_all(record);
    CHECK(strstr(seen, "track=CY1") != NULL && strstr(seen, "time=day") != NULL && strstr(seen, "start=77") != NULL && strstr(seen, "weather=fog") != NULL && strstr(seen, "edit=1") != NULL);
    CHECK(strstr(seen, "video= ") != NULL && strstr(seen, "audio=dummy") == NULL && strstr(seen, "frames= ") != NULL && strstr(seen, "auto= ") != NULL);   /* a real window, a person at the wheel */
    CHECK(strstr(seen, "person= ") != NULL && strstr(seen, "kept=yes") != NULL);
    CHECK(strstr(seen, "CY1.txt") != NULL);
    CHECK(strstr(seen, "brightness 1 2 90") != NULL && strstr(seen, "tunnel 3 4") != NULL);
    char file[EXPORT_PATH + 64], scratch[EXPORT_PATH];
    snprintf(scratch, sizeof scratch, "%s", job.temp);
    CHECK(scratch[0] != '\0' && access(scratch, F_OK) == 0);
    char cfg[EXPORT_PATH + 64];
    snprintf(cfg, sizeof cfg, "%s/user/restomod.cfg", scratch);
    CHECK(strstr(read_all(cfg), "fov_adjust=10\n") != NULL && strstr(read_all(cfg), "fullscreen=1") == NULL);
    /* whatever the person set, the drive is 16:9 at the person's own render scale (here 1) with every effect of Restomod on (the profile's own, written out), and the profile is Restomod */
    char *const text = read_all(cfg);
    CHECK(strstr(text, "format=16:9\n") != NULL && strstr(text, "render_scale=1\n") != NULL && strstr(text, "lamp_flares=1\n") != NULL && strstr(text, "body_shine=4\n") != NULL);
    CHECK(strstr(text, "sun_shadow=1\n") != NULL && strstr(text, "lamp_halos=1\n") != NULL && strstr(text, "shine_soft=1\n") != NULL && strstr(text, "reflectors=1\n") != NULL);
    CHECK(strstr(text, "format=4:3") == NULL && strstr(text, "render_scale=3") == NULL && strstr(text, "lamp_flares=0") == NULL && strstr(text, "body_shine=0") == NULL && strstr(text, "sun_shadow=0") == NULL);
    char port[EXPORT_PATH + 64];
    snprintf(port, sizeof port, "%s/user/port.cfg", scratch);
    CHECK(strstr(read_all(port), "profile=restomod\n") != NULL && strstr(read_all(port), "format=4:3") == NULL && strstr(read_all(port), "render_scale") == NULL);
    /* the person's whole mode file is what the drive reads (not only the graphics keys), and their controls: every key they set but the ones the drive fixes */
    const char *const whole = read_all(cfg);
    CHECK(strstr(whole, "wipers=0\n") != NULL && strstr(whole, "analog_pad=1\n") != NULL && strstr(whole, "units=kmh\n") != NULL && strstr(whole, "fov_adjust=10\n") != NULL);
    char scratch_controls[EXPORT_PATH + 64];
    snprintf(scratch_controls, sizeof scratch_controls, "%s/user/controls.cfg", scratch);
    CHECK(strcmp(read_all(scratch_controls), controls) == 0);
    /* nothing of what is fixed reaches the person's own files, which are read and never written */
    CHECK(strstr(read_all(player_cfg), "format=4:3\n") != NULL && strstr(read_all(player_cfg), "render_scale=1\n") != NULL && strstr(read_all(player_cfg), "sun_shadow=0\n") != NULL);
    CHECK(strcmp(read_all(player_controls), controls) == 0);
    car_race_set_player(NULL);
    unlink(player_cfg);
    unlink(player_controls);
    rmdir(player);
    /* an edit: the copy is rewritten whole, the game sees it, nothing half written is left beside it */
    const char light2[] = "# tnfs track light 2\ntrack CY1\ntunnel 5 6\ntime B\n  brightness 1 2 50\n";
    CHECK(light_drive_update(&job, light2, strlen(light2), why, sizeof why));
    snprintf(file, sizeof file, "%s/track_light/CY1.txt", job.mods);
    CHECK(strcmp(read_all(file), light2) == 0);
    light_drive_stop(&job);
    CHECK(job.state != LIGHT_DRIVE_RUNNING && strcmp(job.why, "stopped") == 0);
    CHECK(access(scratch, F_OK) != 0);   /* the scratch folder is gone */
    CHECK(!light_drive_update(&job, light2, strlen(light2), why, sizeof why) && why[0] != '\0');   /* nothing runs: nothing to update */
    light_drive_free(&job);
}

/* The drive with a piece (Studio M3 PR4): the tweak's zip is installed into the scratch folder by the game's installer, the edition Studio test names it, and the game runs on it with
 * the live copy of the light in front (--mods); the masks come with the piece, never as TNFS_TRACK_MASKS */
static void test_piece(void)
{
    LightDriveJob job;
    memset(&job, 0, sizeof job);
    char why[LIGHT_DRIVE_WHY] = "", edition_file[EXPORT_PATH], scratch[EXPORT_PATH], installs[EXPORT_PATH + 32];
    const char light[] = "# tnfs track light 2\ntrack CY1\ntime B\n  brightness 1 2 90\n";
    snprintf(edition_file, sizeof edition_file, "%s.edition", record);
    setenv("FAKE_RECORD", record, 1);
    unsetenv("FAKE_MODE"), unsetenv("FAKE_INSTALL");
    unlink(record), unlink(edition_file);
    snprintf(job.piece_zip, sizeof job.piece_zip, "/p/tweak-a.zip"), snprintf(job.piece_id, sizeof job.piece_id, "tweak-a"), snprintf(job.masks, sizeof job.masks, "/nowhere/masks");
    CHECK(light_drive_start(&job, fake, "/cd", "CY1", 'B', 77, 0, light, strlen(light), why, sizeof why));
    CHECK_EQ_INT(job.state, LIGHT_DRIVE_RUNNING);   /* the install counts as the drive running: the window's buttons need no new state */
    snprintf(scratch, sizeof scratch, "%s", job.temp);
    for (int i = 0; i < 500 && strstr(read_all(record), "masks=") == NULL; ++i) light_drive_poll(&job), usleep(10000);   /* the poll goes on from the installer to the game */
    char *seen = read_all(record);
    CHECK(strstr(seen, "track=CY1") != NULL && strstr(seen, "brightness 1 2 90") != NULL && strstr(seen, "masks=\n") != NULL);   /* the light is the live copy; no masks in the environment */
    snprintf(installs, sizeof installs, "%s/installs", scratch);
    CHECK(strstr(read_all(installs), "/p/tweak-a.zip") != NULL);
    char *edition = read_all(edition_file);
    CHECK(strstr(edition, "tweak-a") != NULL && strstr(edition, "edition=studio-test") != NULL);
    char file[EXPORT_PATH + 64];
    snprintf(file, sizeof file, "%s/track_light/CY1.txt", job.mods);
    const char light2[] = "# tnfs track light 2\ntrack CY1\ntime B\n  brightness 1 2 10\n";
    CHECK(light_drive_update(&job, light2, strlen(light2), why, sizeof why) && strcmp(read_all(file), light2) == 0);   /* an edit still goes to the live copy */
    light_drive_stop(&job);
    CHECK(access(scratch, F_OK) != 0);

    setenv("FAKE_INSTALL", "fail", 1);   /* an install that fails: the game does not run, the drive says why */
    unlink(record);
    CHECK(light_drive_start(&job, fake, "/cd", "CY1", 'B', 77, 0, light, strlen(light), why, sizeof why));
    run_to_end(&job);
    CHECK_EQ_INT(job.state, LIGHT_DRIVE_FAILED);
    CHECK(strstr(job.why, "install") != NULL && strstr(job.why, "tweak-a") != NULL && access(record, F_OK) != 0 && job.temp[0] == '\0');
    unsetenv("FAKE_INSTALL");
    job.piece_id[0] = '\0', snprintf(job.piece_zip, sizeof job.piece_zip, "/p/x.zip");
    CHECK(!light_drive_start(&job, fake, "/cd", "CY1", 'B', 77, 0, light, strlen(light), why, sizeof why) && strstr(why, "piece") != NULL);   /* a zip with no id */
    light_drive_free(&job);
}

static void test_ends(void)
{
    LightDriveJob job;
    memset(&job, 0, sizeof job);
    char why[LIGHT_DRIVE_WHY] = "";
    const char light[] = "# tnfs track light 2\ntrack CY1\n";
    setenv("FAKE_MODE", "fail", 1);
    CHECK(light_drive_start(&job, fake, "/cd", "CY1", 'B', 1, 0, light, strlen(light), why, sizeof why));
    run_to_end(&job);
    CHECK_EQ_INT(job.state, LIGHT_DRIVE_FAILED);
    CHECK(strstr(job.why, "code 3") != NULL && strstr(job.why, "no such track") != NULL);
    CHECK(job.temp[0] == '\0');
    setenv("FAKE_MODE", "quit", 1);   /* the person closed the game's window: not an error */
    CHECK(light_drive_start(&job, fake, "/cd", "CY1", 'B', 1, 0, light, strlen(light), why, sizeof why));
    run_to_end(&job);
    CHECK_EQ_INT(job.state, LIGHT_DRIVE_ENDED);
    CHECK(job.why[0] == '\0' && job.temp[0] == '\0');
    unsetenv("FAKE_MODE");
    CHECK(!light_drive_start(&job, "/no/such/game", "/cd", "CY1", 'B', 1, 0, light, strlen(light), why, sizeof why) && strstr(why, "game") != NULL);
    CHECK(!light_drive_start(&job, fake, "/cd", "CY1", 'B', 1, 0, NULL, 0, why, sizeof why) && strstr(why, "light file") != NULL);
    CHECK(!light_drive_start(&job, fake, "/cd", "CY1", 'Z', 1, 0, light, strlen(light), why, sizeof why) && strstr(why, "time") != NULL);
    CHECK_EQ_INT(job.state, LIGHT_DRIVE_FAILED);
    light_drive_free(&job);
}

/* tests/light_drive_results_game.sh: the scratch folder the drive makes for the player's folder `player` (read only), as the Studio makes it: the helper the game test runs the real game on */
static int make_scratch(const char *player, const char *user)
{
    char why[LIGHT_DRIVE_WHY] = "";
    car_race_set_player(player);
    const int ok = car_race_user_files(user, 0, NULL, why, sizeof why) && car_race_player_whole(user, why, sizeof why) && car_race_force_max_look(user, why, sizeof why);
    if (!ok) fprintf(stderr, "%s\n", why);
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc == 4 && strcmp(argv[1], "--scratch") == 0) return make_scratch(argv[2], argv[3]);
    snprintf(dir, sizeof dir, "%s/tnfs_light_drive_XXXXXX", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp");
    if (mkdtemp(dir) == NULL) return perror("mkdtemp"), 2;
    snprintf(fake, sizeof fake, "%s/fake_game", dir);
    snprintf(record, sizeof record, "%s/record", dir);
    write_text(fake, FAKE, 1);
    test_weather_words();
    test_playable_node();
    test_drive_render_scale();
    test_photo_and_drive_same_light();
    test_command();
    test_command_own_stage();
    test_long_inherited_word();
    test_job();
    test_piece();
    test_ends();
    char cmd[600];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", dir);
    if (system(cmd) != 0) fprintf(stderr, "could not remove %s\n", dir);
    return TEST_REPORT();
}
