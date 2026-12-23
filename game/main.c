/* Entry point.
 *
 *   tnfs [--data DIR] [--mods DIR] [--user DIR] [--german] [--verbose] [--console] [--net-port N] [--net-host IP:PORT[#KEY]]... [--net-key KEY|new]
 *                                          run the game (00437540); files of the mod in DIR replace the CD's; the
 *                                          network game binds UDP port N (9495 by default) and also asks each
 *                                          --net-host (up to 8) for games besides the LAN's broadcast; --net-key hosts an
 *                                          encrypted game (guests join with IP:PORT#KEY, the key as net_invite.h writes it)
 *   tnfs --view FILE [--entry N] [--screenshot OUT.ppm]
 *                                          browse an FSH / QFS (development)
 *   tnfs --track NAME [--node N] [--screenshot OUT.ppm]
 *                                          fly along a track (development)
 *   tnfs --live NAME SHM                   Studio's live view of a track: no race, its commands on stdin, its frames in the shared memory SHM (viewer/live_run.h)
 *   tnfs --drive NAME [--car N] [--type 0..3]   a race as the menus run it, ending on the results screens; NAME
 *                                          ending in m or r (TR1m, CY2r) takes the track's "m" or "r" art and layout
 *   tnfs --drive NAME [--car N] [--racers N] --node TICKS --screenshot OUT.ppm   a headless frame
 *                                          (--car takes a number, or in Restomod an added car's id: docs/modding.md)
 *   tnfs --replay FILE.RPL|FILE.RPX        play a replay back in the drive (development); a .RPX needs its added cars' mods
 *   tnfs --movie FILE.TGV                  play a TGV movie in the menus' window (development)
 *   tnfs [--user DIR] --install FILE.zip | --check-mod [--no-cd] FILE.zip | --uninstall ID | --mods-list
 *                                          install, check, update or uninstall a mod, or list them (game/sys/mod_commands.h)
 *   tnfs --mods-format                     the mod formats this game reads, "MIN MAX" (formats/mod_ini.h) */
#include "viewer/live_run.h"
#include "game/platform/sdl3/manager_open.h"
#include "game/platform/sdl3/win_console.h"
#include "game/frontend/fullscreen_toggle.h"
#include "game/frontend/config.h"
#include "game/race/car_registry.h"
#include "formats/mod_ini.h"
#include "game/sys/car_pieces.h"
#include "game/sys/track_pieces.h"
#include "game/sys/track_registry.h"
#include "game/sys/appimage_menu.h"
#include "game/frontend/boot_screen.h"
#include "game/frontend/frontend.h"
#include "game/frontend/join_glue.h"
#include "game/viewer/engine_audition.h"
#include "game/frontend/link_game.h"
#include "game/frontend/menu_audio.h"
#include "game/frontend/net_address_saved.h"
#include "game/net/net_invite.h"
#include "game/net/net_random.h"
#include "third_party/monocypher/monocypher.h"
#include "game/frontend/menu_glue.h"
#include "game/frontend/tgv_player.h"
#include "game/platform/first_run.h"
#include "game/sys/dialog_text.h"
#include "game/sys/edition_file.h"
#include "core/update/update_check.h"
#include "game/platform/stats_sender.h"
#include "game/platform/update.h"
#include "game/sys/art_cache.h"
#include "game/sys/data_path.h"
#include "game/sys/mod_commands.h"
#include "game/sys/mod_store.h"
#include "game/sys/mod_set.h"
#include "game/sys/data_root.h"
#include "game/sys/game_name.h"
#include "game/exe/exe_tables.h"
#include "game/sys/input.h"
#include "game/sys/pointer.h"
#include "game/sys/port_extras.h"
#include "game/sys/log_header.h"
#include "game/sys/port_log.h"
#include "game/sys/port_old_files.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "game/sys/port_stats.h"
#include "game/sys/port_usage.h"
#include "game/sys/usage_run.h"
#include "game/sys/port_icon.h"
#include "game/sys/resource.h"
#include "game/sys/text.h"
#include "game/sys/timer.h"
#include "game/sys/video.h"
#include "game/race/race_sim.h"
#include "game/race/track_traits.h"
#include "platform/platform.h"
#include "sys/manager_start.h"
#include "tnfs_version.h"
#include "launcher/setup_cd.h"
#include "viewer/asset_viewer.h"
#include "viewer/drive_joy.h"
#include "viewer/track_viewer.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

typedef struct {
    const char *data_root;
    int data_explicit;   /* --data was given */
    const char *mods;
    const char *user;   /* --user DIR: the player's folder */
    int german;
    const char *view;
    const char *track;
    const char *drive;
    const char *replay;
    const char *movie;
    int car;
    int racers;
    int race_type;
    const char *screenshot;
    uint32_t entry;
    int net_port;
    const char *net_hosts[NET_UDP_HOSTS + 1];  /* NULL-terminated */
    int net_host_count;
    const char *car_text;   /* --car as given: a number, or an added car's id (resolved after the mods start, resolve_car) */
    const char *install;     /* --install FILE.zip */
    const char *check_mod;   /* --check-mod FILE.zip */
    const char *uninstall;   /* --uninstall ID */
    int mods_list;           /* --mods-list */
    int mods_format;         /* --mods-format */
    int update_check;        /* --update-check */
    int help;                /* --help, -h */
    uint8_t net_key[NET_INVITE_BYTES];   /* --net-key: this machine hosts an encrypted game with this invite key */
    int has_net_key, keyed_host;   /* --net-key given; a --net-host with a key given */
    int mode;              /* --mode: 1 + the profile (port_profile.h), 0 not given; this run alone */
    const char *edition;   /* --edition ID: Restomod with this edition, this run alone */
    int check_no_cd;         /* --check-mod --no-cd: against the table of the CD's files, for the catalogue's intake */
    const char *engine_sound, *engine_own, *wav;   /* --engine-sound WORD [--engine-own DIR] --wav OUT.wav (engine_audition.h) */
    const char *live;   /* --live NAME SHM: the live view of a track */
    int managed_updates;   /* --managed-updates: a launcher or a package keeps this copy up to date: no update notice, the start counted with no question */
    int manager;   /* --manager: open Spirited Drive Manager instead, where the package has one (the second icon of those that can pass an option only) */
    int setup_cd;           /* --setup-cd [--cd-from=PATH]: RecompLauncher's Easy Setup step (launcher/setup_cd.h) */
    const char *cd_from;    /* --cd-from=PATH: the CD (a folder, a disc or an .iso) the step copies */
} Options;

/* the usage message: a fatal for arguments that are wrong, standard output for --help; each %s is the program's name */
#define USAGE "usage: %s [--data DIR] [--mods DIR] [--user DIR] [--mode stock|restored|restomod] [--edition ID] [--german] [--verbose] [--net-port N] [--net-host IP:PORT[#KEY]]... [--net-key KEY|new] [--manager] | --view FILE [--entry N] [--screenshot OUT.ppm]\n" \
              "       %s [--data DIR] --track NAME [--node N] [--screenshot OUT.ppm]\n" \
              "       %s [--data DIR] --drive NAME[m|r|mr] [--car N] [--racers 1..8 | --type 0..3] [--node TICKS --screenshot OUT.ppm]\n" \
              "       %s [--data DIR] --live NAME SHM\n" \
              "       %s [--data DIR] [--mods DIR] --replay FILE.RPL|FILE.RPX\n" \
              "       %s [--data DIR] --movie FILE.TGV\n" \
              "       %s [--user DIR] --install FILE.zip | --check-mod [--no-cd] FILE.zip | --uninstall ID | --mods-list | --mods-format\n" \
              "       %s [--data DIR] --engine-sound WORD [--engine-own DIR] --wav OUT.wav\n" \
              "       %s --update-check | --setup-cd [--cd-from=PATH] [--user DIR] | --help\n"
#define USAGE_NAMES(program) program, program, program, program, program, program, program, program, program

/* returns 0 for a caller that goes on */
static int bad_usage(const char *program)
{
    port_fatal(USAGE, USAGE_NAMES(program));
    return 0;
}

static int parse_args(int argc, char **argv, Options *opt)
{
    *opt = (Options){ "original", 0, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, 0, TRACK_VIEWER_RACERS, -1, NULL, 0, 0, { NULL },
                      0, NULL, NULL, NULL, NULL, 0, 0, 0, 0, { 0 }, 0, 0, 0, NULL, 0, NULL, NULL, NULL, NULL, 0, 0, 0, NULL };
    for (int i = 1; i < argc; i++) {
        const int has_value = i + 1 < argc;
        if (strcmp(argv[i], "--data") == 0 && has_value) {
            opt->data_root = argv[++i];
            opt->data_explicit = 1;
        } else if (strcmp(argv[i], "--mods") == 0 && has_value) {
            opt->mods = argv[++i];
        } else if (strcmp(argv[i], "--user") == 0 && has_value) {
            opt->user = argv[++i];
        } else if (strcmp(argv[i], "--mode") == 0 && has_value && port_profile_named(argv[i + 1]) >= 0) {
            opt->mode = 1 + port_profile_named(argv[++i]);
        } else if (strcmp(argv[i], "--edition") == 0 && has_value) {
            opt->edition = argv[++i];
        } else if (strcmp(argv[i], "--manager") == 0) {
            opt->manager = 1;
        } else if (strcmp(argv[i], "--managed-updates") == 0) {
            opt->managed_updates = 1;
        } else if (strcmp(argv[i], "--german") == 0) {
            opt->german = 1;
        } else if (strcmp(argv[i], "--console") == 0) {
            /* Windows: a console of its own for the output (platform/sdl3/win_console.c, taken before the arguments are read); nothing to do here */
        } else if (strcmp(argv[i], "--verbose") == 0) {
            port_log_set_verbose(1);
        } else if (strcmp(argv[i], "--view") == 0 && has_value) {
            opt->view = argv[++i];
        } else if (strcmp(argv[i], "--track") == 0 && has_value) {
            opt->track = argv[++i];
        } else if (strcmp(argv[i], "--drive") == 0 && has_value) {
            opt->drive = argv[++i];
        } else if (strcmp(argv[i], "--live") == 0 && i + 2 < argc) {   /* port (live view): Studio's view of a track */
            opt->drive = argv[++i];
            opt->live = argv[++i];
        } else if (strcmp(argv[i], "--replay") == 0 && has_value) {
            opt->replay = argv[++i];
        } else if (strcmp(argv[i], "--install") == 0 && has_value) {
            opt->install = argv[++i];
        } else if (strcmp(argv[i], "--check-mod") == 0 && has_value) {
            if (strcmp(argv[i + 1], "--no-cd") == 0 && i + 2 < argc) opt->check_no_cd = 1, ++i;
            opt->check_mod = argv[++i];
        } else if (strcmp(argv[i], "--engine-sound") == 0 && has_value) {
            opt->engine_sound = argv[++i];
        } else if (strcmp(argv[i], "--engine-own") == 0 && has_value) {
            opt->engine_own = argv[++i];
        } else if (strcmp(argv[i], "--wav") == 0 && has_value) {
            opt->wav = argv[++i];
        } else if (strcmp(argv[i], "--uninstall") == 0 && has_value) {
            opt->uninstall = argv[++i];
        } else if (strcmp(argv[i], "--mods-list") == 0) {
            opt->mods_list = 1;
        } else if (strcmp(argv[i], "--mods-format") == 0) {
            opt->mods_format = 1;
        } else if (strcmp(argv[i], "--update-check") == 0) {
            opt->update_check = 1;
        } else if (strcmp(argv[i], "--setup-cd") == 0) {
            opt->setup_cd = 1;
        } else if (strncmp(argv[i], "--cd-from=", 10) == 0 && argv[i][10] != '\0') {
            opt->cd_from = argv[i] + 10;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            opt->help = 1;
        } else if (strcmp(argv[i], "--movie") == 0 && has_value) {
            opt->movie = argv[++i];
        } else if (strcmp(argv[i], "--racers") == 0 && has_value) {
            opt->racers = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--type") == 0 && has_value) {
            opt->race_type = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--car") == 0 && has_value) {
            opt->car_text = argv[++i];
        } else if ((strcmp(argv[i], "--entry") == 0 || strcmp(argv[i], "--node") == 0) && has_value) {
            opt->entry = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--screenshot") == 0 && has_value) {
            opt->screenshot = argv[++i];
        } else if (strcmp(argv[i], "--net-port") == 0 && has_value && atoi(argv[i + 1]) > 0 && atoi(argv[i + 1]) < 65536) {
            opt->net_port = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--net-host") == 0 && has_value && opt->net_host_count < NET_UDP_HOSTS) {
            const char *const host = argv[++i];
            uint8_t key[NET_INVITE_BYTES];
            size_t address_n = 0;
            const int keyed = net_invite_split(host, strlen(host), &address_n, key);   /* "IP:PORT#KEY": a guest of an encrypted game */
            crypto_wipe(key, sizeof key);   /* only checked here: the service reads it from the line when it opens */
            if (keyed < 0) return bad_usage(argv[0]);
            if (keyed > 0 && (opt->has_net_key || opt->keyed_host)) return bad_usage(argv[0]);   /* a host of an encrypted game is not also a guest of one; one keyed host */
            if (keyed > 0) opt->keyed_host = 1;
            opt->net_hosts[opt->net_host_count++] = host;
        } else if (strcmp(argv[i], "--net-key") == 0 && has_value && !opt->has_net_key && !opt->keyed_host &&
                   (strcmp(argv[i + 1], "new") == 0 ? net_random_fill(opt->net_key, sizeof opt->net_key) : net_invite_parse(opt->net_key, argv[i + 1], strlen(argv[i + 1])))) {
            if (strcmp(argv[i + 1], "new") == 0) {   /* a fresh key, shown here once (the log never holds it) for the host to hand to its guests */
                char text[NET_INVITE_TEXT + 1];
                net_invite_format(text, opt->net_key);
                printf("Invite key for this game: %s\n", text);
                fflush(stdout);
                crypto_wipe(text, sizeof text);
            }
            opt->has_net_key = 1;
            i++;
        } else {
            return bad_usage(argv[0]);
        }
    }
    if (opt->edition != NULL && opt->mode != 0 && opt->mode != 1 + PROFILE_RESTOMOD) return bad_usage(argv[0]);   /* editions are Restomod's */
    return 1;
}

/* --edition: 1 when the player's folder has it; else 0, said with the ones it has */
static int edition_is_there(const char *id)
{
    enum { LISTED = 64 };
    if (strcmp(id, "original") == 0) return 1;   /* the standard edition: it has no file */
    if (edition_id_ok(id)) {
        char rel[EDITION_ID_MAX + 32];
        snprintf(rel, sizeof rel, "editions/%s.ini", id);
        size_t size = 0;
        uint8_t *data = platform_user_read_file_at(rel, &size);
        if (data != NULL) {
            platform_free_file(data);
            return 1;
        }
    }
    static char ids[LISTED][EDITION_ID_MAX + 1];
    char list[LISTED * (EDITION_ID_MAX + 2)] = "";
    const int n = edition_list(ids, LISTED);
    for (int i = 0; i < n; i++) {
        const size_t at = strlen(list);
        snprintf(list + at, sizeof list - at, "%s%s", i != 0 ? ", " : "", ids[i]);
    }
    port_fatal("--edition: no edition \"%s\". Editions: %s\n", id, n != 0 ? list : "none");
    return 0;
}

static int first_play_unseen;   /* the box that says what is counted could not be shown: nothing of this start is counted */

/* --movie: the window, the menus' sound and one movie (development) */
static int run_movie(const Options *opt)
{
    const PlatformConfig config = port_platform_config(GAME_NAME);
    if (!platform_init(&config)) return 0;
    if (!video_init()) {
        platform_shutdown();
        return 0;
    }
    resource_init(opt->data_root, opt->german);
    port_icon_apply();   /* port: our icon on the window (the CD's NFSICONN.ICO without it) */
    timer_init();
    menu_audio_open();
    printf("movie %s: %s\n", opt->movie, tgv_player_play(opt->movie) ? "stopped" : "ran to its end");
    menu_audio_close();
    video_shutdown();
    platform_shutdown();
    return 1;
}

/* 004322f8's 0043c744: the joystick before config.dat is read (0042a010 writes 0052ad26 over what it leaves
 * there, so it works on a copy here) */
static void joy_start_up(int german)
{
    int16_t controls[JOY_CONTROLS] = { 0 };
    drive_joy_start(controls, (int16_t)german);
    input_on_keys(menu_audio_sound_toggle, drive_joy_menu);
}

/* --drive without --node / --screenshot: the race as the menus run it (glue_drive_race), so it ends as the
 * original's does, the car slowing to a stop and then the results screens; the track's name picks the track and
 * its variant, --car the car, --type the race type (2, the full field, when not given).
 *
 * port: the name's trailing "m"/"r" letters may be one or both ("TR1mr"), so the Mirror and Rally can be raced
 * together on one run — the state only the port reaches, since the original's screen and cheats never have both on.
 * Only the tail counts: "TR1"'s own R is part of the track's name, not a request for the rally. */
static void drive_variants(const char *name, int *variant_m, int *variant_r)
{
    size_t n = strlen(name);
    while (n > 0) {
        const char c = (char)tolower((unsigned char)name[n - 1]);
        if (c == 'm') *variant_m = 1, n--;
        else if (c == 'r') *variant_r = 1, n--;
        else break;
    }
}

/* port (dep59): --car as a number, as before, or the id of an added car of the mods in effect (car_pieces.h); 0 when it is neither */
static int resolve_car(Options *opt)
{
    const char *t = opt->car_text;
    if (t == NULL) return 1;
    size_t i = t[0] == '-' ? 1 : 0;
    while (t[i] >= '0' && t[i] <= '9') i++;
    if (t[i] == '\0' && i > 0) {
        opt->car = atoi(t);
        return 1;
    }
    car_pieces_follow();
    opt->car = car_registry_find(t);
    if (opt->car >= 0) return 1;
    port_fatal("--drive: no car %s\n", t);
    return 0;
}

/* NAME written as the CD names a track: al, cl or cy with its segment's digit or without, or tr1..tr7, then the variants' m and r */
static int is_cd_track_name(const char *name)
{
    char low[8];
    const size_t n = strlen(name);
    if (n < 2 || n >= sizeof low) return 0;
    for (size_t i = 0; i <= n; i++) low[i] = (char)tolower((unsigned char)name[i]);
    const char *rest = low + 2;
    if (strncmp(low, "tr", 2) == 0) {
        if (*rest < '1' || *rest > '7') return 0;
        rest++;
    } else {
        if (strncmp(low, "al", 2) != 0 && strncmp(low, "cl", 2) != 0 && strncmp(low, "cy", 2) != 0) return 0;
        if (*rest >= '1' && *rest <= '3') rest++;
    }
    if (*rest == 'm') rest++;
    if (*rest == 'r') rest++;
    return *rest == '\0';
}

/* port (dep59 step 5): --drive NAME as one of the CD's tracks (its root, with its variants), as before, or the id of an added track of the mods
 * in effect (track_pieces.h), which is read from the registry and found by id. Its menu number in `track`; 0 with a fatal message when it is
 * neither. */
static int resolve_drive_track(const char *name, int *track)
{
    *track = race_sim_track_index(name);   /* reads the first letters only: "alpine-pass" is its AL */
    if (*track >= 0 && is_cd_track_name(name)) return 1;
    track_pieces_follow();
    const int added = track_registry_find(name);
    if (added >= 0) *track = added;
    if (*track < 0) {
        port_fatal("--drive: no track %s\n", name);
        return 0;
    }
    return 1;   /* an added track: its menu number, which menu_race reads the piece by (stage 1 first) */
}

/* port: the stage of an added track that --drive races, 0 for its first: TNFS_DRIVE_STAGE=1..3 (Studio's Drive on the stage it shows; 2 on a circuit
 * with a rally road is that road); a number the piece does not have is the first */
static int drive_stage(const TrackPiece *piece)
{
    const char *const at = getenv("TNFS_DRIVE_STAGE");
    const int n = at != NULL ? atoi(at) : 1;
    const int roads = piece == NULL ? 0 : piece->spec.rally_road ? TRACK_PIECE_RALLY_STAGE : piece->spec.segments;
    return n >= 1 && n <= roads ? n - 1 : 0;
}

static int run_drive(const Options *opt)
{
    enum { FULL_FIELD = 2 };
    int track;
    if (!resolve_drive_track(opt->drive, &track)) return 0;
    const PlatformConfig config = port_platform_config(GAME_NAME);
    if (!platform_init(&config)) return 0;
    if (!video_init()) {
        platform_shutdown();
        return 0;
    }
    resource_init(opt->data_root, opt->german);
    port_icon_apply();   /* port: our icon on the window (the CD's NFSICONN.ICO without it) */
    resource_set_units(port_extras_load().units);   /* port: the speed's units from the mode's file, the language's by default */
    timer_init();
    pointer_load(0);
    text_init();
    pointer_start();
    pointer_on_wait(menu_audio_music_service);
    joy_start_up(opt->german);
    menu_audio_open();
    config_load();
    const char *const save = getenv("TNFS_DRIVE_SAVE");   /* port: Studio's drives keep what the player changes (music, volumes, units...) for the next one; any other --drive writes nothing */
    const bool keep_settings = save != NULL && save[0] != '\0';
    if (keep_settings) frontend_keep_on_close();
    int variant_m = 0, variant_r = 0;
    const int added = track_registry_is_added(track);   /* an id may end in m or r: no variants; the stage is the first, or TNFS_DRIVE_STAGE's */
    const int stage = added ? drive_stage(track_registry_piece(track)) : 0;
    if (!added) drive_variants(opt->drive, &variant_m, &variant_r);
    glue_drive_race(track, added ? stage : race_sim_track_variant(opt->drive), opt->car,
                    opt->race_type >= 0 ? opt->race_type : FULL_FIELD, variant_m, variant_r);
#ifdef TNFS_SOURCE_DIR   /* development builds only: TNFS_DRIVE_AGAIN=stock|restored|restomod races once more after that mode is made the one in use, as Game Mode's Yes does
                          * (port_profile_select): a change of mode with no restart, headless (tests/live_mode_switch_race.cmake) */
    const char *const again = getenv("TNFS_DRIVE_AGAIN");
    const int again_mode = again != NULL ? port_profile_named(again) : -1;
    if (again_mode >= 0 && port_profile_select(again_mode)) {
        port_log("mark:mode=%s\n", again);
        glue_drive_race(track, added ? stage : race_sim_track_variant(opt->drive), opt->car,
                        opt->race_type >= 0 ? opt->race_type : FULL_FIELD, variant_m, variant_r);
    }
#endif
    if (keep_settings) config_save();
    menu_audio_close();
    text_free();
    pointer_free();
    video_shutdown();
    platform_shutdown();
    return 1;
}

/* 00437540: the game's main(). */
/* port: where the first seconds go, in the log: milliseconds since the process started, at each step of the start (the first-run setup included) (a new install's first start once sat black for eight seconds) */
static struct timespec process_start;
static void startup_note(const char *step)
{
    struct timespec now;
    timespec_get(&now, TIME_UTC);
    port_log("startup: %s at %ld ms\n", step, (long)((now.tv_sec - process_start.tv_sec) * 1000 + (now.tv_nsec - process_start.tv_nsec) / 1000000));
}

static const char *data_word = "original";   /* port: usage statistics v2's name for where the data came from */

static int run_game(Options *opt)
{
    const PlatformConfig config = port_platform_config(GAME_NAME);
    startup_note("start");
    if (!platform_init(&config)) return 0;
    startup_note("window");
    if (!video_init()) {
        platform_shutdown();
        return 0;
    }
    startup_note("video");
    resource_init(opt->data_root, opt->german);
    port_icon_apply();   /* port: our icon on the window (the CD's NFSICONN.ICO without it) */
    /* port: the speed's units from the mode's file from the first screen (run_drive and the headless frame set them; the menus' game never did, so km/h in the file
     * read mph until CUSTOMIZE's Done was pressed in the session) */
    resource_set_units(port_extras_load().units);
    port_log("units: %s\n", resource_kmh() ? "km/h" : "mph");
    timer_init();
    config_dat_startup_volume(config_current());
    startup_note("resources");
    text_init();
    boot_screen_prepare();   /* port: the first seconds' work (the link, the pads, the audio, the menus' files; a new install's first start asks the system for more) happens behind the boot picture, not a black window */
    startup_note("boot picture");
    /* 004322f8 loads the pointer; port: its CD and memory checks have nothing to check here, the fonts are
     * text_init's and config.dat is the menus' (0042a010, config_load). The network: the link game over UDP
     * (link_game.c) */
    link_game_init((uint16_t)opt->net_port, opt->net_hosts);
    if (opt->has_net_key) link_game_host_key(opt->net_key);   /* port: an encrypted game this machine hosts */
    crypto_wipe(opt->net_key, sizeof opt->net_key);   /* the link keeps the one copy (link_game_forget_key wipes it at exit) */
    {   /* port: the address the player saved to join by is asked with the broadcast, in every mode */
        char saved[NET_ADDRESS_TEXT];
        if (net_address_saved_get(saved)) link_game_saved_host(saved);
    }
    startup_note("link");
    pointer_load(0);
    pointer_start();
    pointer_on_wait(menu_audio_music_service);
    joy_start_up(opt->german);
    startup_note("pads");
    if (first_play_unseen) {}   /* port: the box that says what is counted was not shown: this start counts nothing */
    else if (opt->managed_updates) port_stats_start_counted();   /* port: kept up to date from outside: the start is counted, nothing is asked and no notice shows */
    else if (port_extras_load().update_check) platform_update_check_start(TNFS_VERSION);   /* port: one background question to our API (it counts the start), never blocking */
    startup_note("menus");
    usage_run_menus(data_word, opt->german);   /* port: usage statistics v2 (nothing without consent) */
    frontend_run();
    join_glue_forget();   /* port: the Join screen's key wiped from memory at quit */
    usage_run_end();
    text_free();
    pointer_free();
    video_shutdown();
    platform_shutdown();
    return 1;
}

/* port: no option names something else to show: the game with its menus, the one the counters are of */
static int plays_the_game(const Options *opt)
{
    return opt->view == NULL && opt->replay == NULL && opt->movie == NULL && opt->drive == NULL && opt->track == NULL;
}

static void count_first_start(void) { port_stats_event(STATS_FIRST_START); }   /* port: once per install, only with the switch On; a dev build sends nothing */
static void usage_answered(int yes) { port_stats_event(yes ? STATS_USAGE_YES : STATS_USAGE_NO); }   /* port: the same, with no ID */

/* port: where the CD's files are, without asking: the folder (in `out`) and which it is; `copy` gets the place of the player's own copy */
static DataRootSource find_data_root(const Options *opt, char *copy, size_t copy_size, int *has_copy, char *out, size_t out_size)
{
    *has_copy = first_run_user_copy(copy, copy_size);
#ifdef TNFS_SOURCE_DIR
    const char *const dev = "original";   /* a development build, run from the repository */
#else
    const char *const dev = NULL;
#endif
    return data_root_resolve(opt->data_explicit ? opt->data_root : NULL, *has_copy ? copy : NULL, dev, out, out_size);
}

/* port (the first-run wizard): --data as given, else the player's own copy of the CD (<user dir>/gamedata), else a development build's original/, else the wizard asks for the
 * CD's folder and makes the copy. `players_copy`: the data is the player's own copy, made now or before.
 * 1 found or made, 0 failed, -1 the player cancelled the wizard. */
static int resolve_data_root(const Options *opt, char *out, size_t out_size, int *players_copy, const char **kind, int new_install)
{
    char copy[1024];
    int has_copy = 0;
    const DataRootSource source = find_data_root(opt, copy, sizeof copy, &has_copy, out, out_size);
    *kind = source == DATA_ROOT_EXPLICIT ? "the folder given with --data" : source == DATA_ROOT_USER_COPY ? "your copy of the CD" : "the development original/ folder";
    if (source != DATA_ROOT_NEEDS_SETUP) {
        *players_copy = source == DATA_ROOT_USER_COPY;
        /* port: a copy made before this start (RecompLauncher's Easy Setup runs no wizard): the question the wizard would have asked comes now, once */
        if (*players_copy && new_install && plays_the_game(opt) && !port_stats_usage_was_asked()) {
            if (first_run_ask_usage(usage_answered)) port_stats_usage_mark_asked();
            else first_play_unseen = 1;
        }
        return 1;
    }
    startup_note("setup begins");
    /* port: a new player's first start is counted at the wizard, so one who gives up there is counted too; after its start box, which says so, never before */
    const FirstRunResult set_up = !has_copy ? FIRST_RUN_FAILED : first_run_setup(copy, plays_the_game(opt) ? count_first_start : NULL, new_install && plays_the_game(opt), usage_answered);
    startup_note("setup ends");
    if (set_up == FIRST_RUN_CANCELLED) {   /* port: the player's own choice: the run ends well (a launcher reads any other code as a crash) */
        port_log("first run: setup cancelled\n");
        return -1;
    }
    if (set_up != FIRST_RUN_DONE) {
        port_fatal("no game data: run it once without --data on a machine with a display and choose the CD's folder, or give --data DIR\n");
        return 0;
    }
    *kind = "your copy of the CD, made on this start";
    *players_copy = 1;   /* port: counted as data_ready once the mods directory is in place (below) */
    snprintf(out, out_size, "%s", copy);
    return 1;
}

/* port: `--setup-cd [--cd-from=PATH]` (RecompLauncher's Easy Setup): the CD at PATH (a folder, a disc or an .iso) is checked and copied into the player's own folder, no window, no
 * question and no counter: the first start and the usage question stay the game's own, at its first start. The path is its own argument, so a launcher that runs the step again
 * with the copy gone (keeps_copy) leaves it out and the step still never opens the game: a copy that is there is enough. Exit 0 when the copy is there, 2 when PATH is not the PC
 * Special Edition's (the last line is "wrong-input game <why>"), 1 for any other failure. */
static int setup_cd_command(const char *source)
{
    char copy[1024];
    if (!first_run_user_copy(copy, sizeof copy)) {
        printf("The player's folder is not there.\n");
        return SETUP_CD_FAILED;
    }
    if (data_looks_installed(copy)) {
        printf("progress 1 Already built\n");
        return SETUP_CD_OK;
    }
    if (source == NULL) {
        printf("No CD was given and there is no copy of it yet.\n");
        return SETUP_CD_FAILED;
    }
    return setup_cd_run(source, copy, NULL, 0, stdout);
}

/* port: `--update-check` runs the update check once in the foreground, no window and no game data, and says what it found in one line:
 * the tests of the update notice (a release build stamped with an old version, TNFS_UPDATE_TEST_VERSION) and a player's bug report use it. Exit 0 when the
 * check ended (a notice or not), 3 when it gave no answer in time. */
static int update_check_command(void)
{
    enum { WAIT_MS = 20000, STEP_MS = 50 };
    if (update_is_dev_build(TNFS_VERSION)) {
        printf("update check: off (a development build, %s)\n", TNFS_VERSION);
        return 0;
    }
    platform_update_check_start(TNFS_VERSION);
    char latest[32] = "";
    UpdateState state = platform_update_check_poll(latest, sizeof latest);
    for (int waited = 0; state == UPDATE_PENDING && waited < WAIT_MS; waited += STEP_MS) {
        platform_sleep_ms(STEP_MS);
        state = platform_update_check_poll(latest, sizeof latest);
    }
    if (state == UPDATE_NEWER) printf("update check: newer version available: %s (this is %s)\n", latest, TNFS_VERSION);
    else if (state == UPDATE_NONE) printf("update check: no newer version (this is %s; %s)\n", TNFS_VERSION, platform_update_check_why());
    else printf("update check: no answer in %d s (this is %s)\n", WAIT_MS / 1000, TNFS_VERSION);
    fflush(stdout);
    return state == UPDATE_PENDING ? 3 : 0;
}

int main(int argc, char **argv)
{
    timespec_get(&process_start, TIME_UTC);
    platform_set_fullscreen_toggle(fullscreen_toggle_now);   /* Alt+Enter (Cmd+Ctrl+F on macOS) */
    win_console_attach(argc, argv);   /* Windows release: a GUI program, its output goes to the shell that started it, or to a console of --console's own */
    Options opt;
    if (!parse_args(argc, argv, &opt)) return EXIT_FAILURE;
    if (opt.help) {   /* port: asked for, so no failure: nothing is opened or written */
        printf(USAGE, USAGE_NAMES(argv[0]));
        return EXIT_SUCCESS;
    }
    if (opt.mods_format) {   /* port: for the Studio and for scripts: nothing is opened or written */
        printf("%d %d\n", MOD_FORMAT_MIN, MOD_FORMAT_MAX);
        return EXIT_SUCCESS;
    }
    port_settings_set_display_probe(platform_desktop_size);   /* the profiles' widescreen is the display's own shape */
    stats_sender_set();
    platform_set_user_dir(opt.user);   /* port: before the log opens in it */
    port_log_set_command_run(opt.update_check || opt.setup_cd || opt.install != NULL || opt.check_mod != NULL || opt.uninstall != NULL || opt.mods_list || opt.engine_sound != NULL);   /* no window: the game's runs stay as they are */
    char data_dir[1200];   /* port: the player's data folder is held for the run: not while it is being moved, and never a new one in place of one that is not there */
    const PlatformDataFolder data_folder = platform_data_folder_hold(data_dir, sizeof data_dir);
    if (data_folder != PLATFORM_DATA_HELD) return platform_data_folder_says(GAME_NAME, data_folder, data_dir), EXIT_FAILURE;
    platform_open_log(opt.mods);   /* before anything can stop the run: the report of a run with no game data is in spirited-drive.log too */
    if (opt.mods != NULL && opt.user == NULL) {   /* port: a run with --mods but no --user writes to the player's own folder (settings, records, log): say which, so a test run does not surprise */
        char user[1200];
        if (platform_user_dir(user, sizeof user)) fprintf(stderr, "user folder: %s (--user DIR uses another)\n", user);
    }
    if (opt.update_check) return update_check_command();
    if (opt.setup_cd) return setup_cd_command(opt.cd_from);
    if (opt.install != NULL || opt.check_mod != NULL || opt.uninstall != NULL || opt.mods_list) {   /* port (dep59 step 2): the installed mods, no window nor game data */
        if (opt.check_mod == NULL) port_old_files_migrate();
        char copy[1024], cd[1200];
        int has_copy = 0;
        if ((opt.install != NULL || (opt.check_mod != NULL && !opt.check_no_cd)) && find_data_root(&opt, copy, sizeof copy, &has_copy, cd, sizeof cd) != DATA_ROOT_NEEDS_SETUP) mod_store_set_cd(cd);
        if (opt.check_mod != NULL) return opt.check_no_cd ? mod_commands_check_no_cd(opt.check_mod) : mod_commands_check(opt.check_mod);
        return opt.install != NULL ? mod_commands_install(opt.install) : opt.uninstall != NULL ? mod_commands_uninstall(opt.uninstall)
                                                                                                : mod_commands_list();
    }
    if (opt.engine_sound != NULL) {   /* port: what Studio's Listen plays: the CD's banks mixed to a WAV, no window nor device */
        char copy[1024], cd[1200];
        int has_copy = 0;
        if (opt.wav == NULL) return bad_usage(argv[0]);
        if (find_data_root(&opt, copy, sizeof copy, &has_copy, cd, sizeof cd) == DATA_ROOT_NEEDS_SETUP) {
            fprintf(stderr, "no game data: give --data DIR\n");
            return EXIT_FAILURE;
        }
        return engine_audition_run(cd, opt.engine_sound, opt.engine_own, opt.wav);
    }
    if (opt.manager && manager_open(opt.user, opt.managed_updates, 0)) return EXIT_SUCCESS;
    if (opt.edition != NULL && !edition_is_there(opt.edition)) return EXIT_FAILURE;   /* before any data is read or asked for */
    {   /* port: the pictures made from the CD's art are kept in <user folder>/cache/ (art_cache.h) */
        char cache[1100];
        if (platform_user_dir(cache, sizeof cache - 8)) art_cache_set_dir(strcat(cache, "cache/"));
    }
    int ok;
    static char data_root[1024];
    int players_copy = 0;
    const char *data_kind = "unknown";
    port_old_files_migrate();   /* before any setting is read (the switch of the counters, at the wizard or just below), and before there are threads */
    /* port: a player's start with nothing to play goes to the package's Manager, which copies the CD; without one, or if it cannot show, the game's own setup */
    const int may_open_manager = plays_the_game(&opt) && manager_start_normal(argc, argv);
    if (may_open_manager) {
        char copy[1024], found[1200];
        int has_copy = 0;
        if (find_data_root(&opt, copy, sizeof copy, &has_copy, found, sizeof found) == DATA_ROOT_NEEDS_SETUP && manager_open(opt.user, opt.managed_updates, 0)) {
            port_log("no game data: opened the Manager\n");
            return EXIT_SUCCESS;
        }
    }
    /* port: before anything writes a settings file; a first start after Easy Setup stays one until its question was asked, whatever was saved meanwhile */
    const int new_install = port_usage_new_install() || (port_stats_first_play_pending() && !port_stats_usage_was_asked());
    /* port: a copy of the CD made before this start with no assistant (RecompLauncher's Easy Setup) on a new install: nobody has picked a profile, so Restored is kept in
     * port.cfg now (the game would start in Stock), and the Manager opens once on its own welcome and the usage question. No Manager: the game's own box asks it, below. */
    if (may_open_manager && new_install && !opt.data_explicit && !port_stats_usage_was_asked()) {
        char copy[1024], found[1200];
        int has_copy = 0;
        if (find_data_root(&opt, copy, sizeof copy, &has_copy, found, sizeof found) == DATA_ROOT_USER_COPY) {
            port_stats_first_play_mark_pending();
            const PortSettings kept = port_settings_load();
            if (!port_settings_profile_chosen()) (void)port_machine_save(PROFILE_RESTORED, kept.psx_dir);   /* a mode picked since an earlier unseen start stays */
            if (manager_open(opt.user, opt.managed_updates, 1)) {
                port_log("first play: opened the Manager\n");
                return EXIT_SUCCESS;
            }
        }
    }
    if (plays_the_game(&opt)) {
        usage_run_setup();
        port_usage_start();                              /* port: a session that ended badly is told; this one is marked (only with consent) */
        (void)appimage_menu_start(opt.managed_updates);   /* port: an AppImage with the Manager puts both in the applications menu */
    }
    const int rooted = resolve_data_root(&opt, data_root, sizeof data_root, &players_copy, &data_kind, new_install);
    if (rooted <= 0) return rooted < 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    mod_store_set_cd(data_root);   /* port: an install from the game's menus takes a format 2 mod's CD files from here */
    if (plays_the_game(&opt) && !first_play_unseen) count_first_start();   /* a start with no wizard; with one it is already counted */
    if (opt.mode != 0 || opt.edition != NULL)   /* after the wizard, whose choice of mode is the player's own and stays saved */
        port_settings_run_mode(opt.mode != 0 ? opt.mode - 1 : PROFILE_RESTOMOD, opt.edition);
    opt.data_root = data_root;
    data_word = players_copy ? "gamedata" : opt.data_explicit ? "data" : "original";
    startup_note("data root");
    {   /* port: the tables of the original's exe, from the player's own copy */
        char tables_error[1200];
        if (exe_tables_install(opt.data_root, tables_error, sizeof tables_error) != 0) {
            if (may_open_manager && manager_open(opt.user, opt.managed_updates, 0)) {
                port_log("%s\nopened the Manager\n", tables_error);
                return EXIT_SUCCESS;
            }
            port_fatal("%s\n", tables_error);
            char shown[600];
            dialog_exe_problem(tables_error, shown, sizeof shown);
            first_run_tell("The game's files", shown);   /* a window that vanishes with only a log line is a bug report (issue #7) */
            return EXIT_FAILURE;
        }
    }
    startup_note("tables");
    if (!mod_set_start(opt.data_root, opt.mods)) return EXIT_FAILURE;   /* port: --mods DIR, then the edition in use's; followed with the settings (mod_set.h) */
    log_header_write(opt.data_root, data_kind);   /* port: the mode and the data folder, at the head of the log (the settings are read by now) */
    if (!resolve_car(&opt)) return EXIT_FAILURE;
    startup_note("mods");
    if (players_copy && plays_the_game(&opt) && !first_play_unseen) port_stats_event(STATS_DATA_READY);   /* port: the player's copy of the CD ready (once per install, the switch On); stats.cfg goes to the player's folder (--user DIR) */
    if (opt.view != NULL) ok = asset_viewer_main(opt.view, opt.entry, opt.screenshot);
    else if (opt.replay != NULL) ok = track_viewer_drive_replay(opt.data_root, opt.replay);
    else if (opt.movie != NULL) ok = run_movie(&opt);
    else if (opt.drive != NULL && opt.live == NULL && opt.screenshot == NULL && opt.entry == 0) ok = run_drive(&opt);
    else if (opt.drive != NULL) {
        /* port: the headless frame takes the language and the speed's units as the race does (run_drive's setup) */
        resource_init(opt.data_root, opt.german);
        resource_set_units(port_extras_load().units);
        int pick = 0;
        char root[16];
        if (!resolve_drive_track(opt.drive, &pick)) return EXIT_FAILURE;
        const TrackPiece *const piece = track_registry_is_added(pick) ? track_registry_piece(pick) : NULL;
        if (piece != NULL) {   /* port (dep59 step 5, T4): an added track's stage (the first, or TNFS_DRIVE_STAGE's), as its root is loaded, with the piece's traits for the race */
            snprintf(root, sizeof root, "%s%d", piece->stem, drive_stage(piece) + 1);
            const TrackPieceFields fields = track_piece_fields(&piece->spec);
            track_traits_race_set(root, pick, &fields);
        }
        live_run_wanted(opt.live);
        ok = track_viewer_drive(opt.data_root, piece != NULL ? root : opt.drive, opt.car, opt.racers, opt.race_type, opt.entry, opt.screenshot);
        if (piece != NULL) track_traits_race_set(NULL, 0, NULL);
        /* port (dev, env only): TNFS_DRIVE_THEN=NAME races a second track in the same process, as the menus do after a race (the tests for what a track leaves behind) */
        const char *then = getenv("TNFS_DRIVE_THEN");
        if (ok && then != NULL && then[0] != '\0') ok = track_viewer_drive(opt.data_root, then, opt.car, opt.racers, opt.race_type, opt.entry, opt.screenshot);
    }
    else if (opt.track != NULL) ok = track_viewer_main(opt.data_root, opt.track, opt.entry, opt.screenshot);
    else ok = run_game(&opt);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
