/* The job of a run (car_race.h): what it starts, how it is followed and how it ends. */
#include "car_race.h"
#include "car_race_internal.h"
#include "drive_session.h"
#include "light_photo.h"
#include "formats/car_kit_paths.h"
#include "formats/car_piece.h"
#include "formats/mod_ini.h"
#include "formats/zip.h"
#include "studio/fsio.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef environ   /* MinGW's is a macro of <stdlib.h> */
extern char **environ;
#endif

/* ---- the job ---- */

static void job_log(RaceJob *j, const char *text, size_t n)
{
    if (j->log == NULL) return;
    if (n > RACE_LOG_MAX - 1) text += n - (RACE_LOG_MAX - 1), n = RACE_LOG_MAX - 1;
    if (j->log_len + n > RACE_LOG_MAX - 1) {   /* the start goes */
        const size_t drop = j->log_len + n - (RACE_LOG_MAX - 1);
        memmove(j->log, j->log + drop, j->log_len - drop);
        j->log_len -= drop;
    }
    memcpy(j->log + j->log_len, text, n);
    j->log_len += n;
    j->log[j->log_len] = '\0';
}

static void job_say(RaceJob *j, const char *format, ...) __attribute__((format(printf, 2, 3)));
static void job_say(RaceJob *j, const char *format, ...)
{
    char line[600];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (n > 0) job_log(j, line, (size_t)(n < (int)sizeof line ? n : (int)sizeof line - 1));
}

/* the game's own log of the run (its user folder's logs/spirited-drive.log), taken into the job's and removed, so the next run's is its own */
static char *take_game_log(const RaceJob *j, size_t *len)
{
    char path[EXPORT_PATH + 32];
    *len = 0;
    if (snprintf(path, sizeof path, "%s/logs/spirited-drive.log", j->own[3]) >= (int)sizeof path) return NULL;
    FILE *f = fopen(path, "rb");
    if (f == NULL) return NULL;
    char *text = malloc(PROC_LOG_MAX + 1);
    if (text != NULL) {
        *len = fread(text, 1, PROC_LOG_MAX, f);
        text[*len] = '\0';
    }
    fclose(f);
    unlink(path);
    return text;
}

static int launch(RaceJob *j, char *why, size_t why_cap)
{
    RaceSetup *s = &j->setup;
    s->game = j->own[0], s->cd = j->own[1], s->project = j->own[2], s->user = j->own[3], s->shot = j->own[4], s->track = j->track, s->track_mods = j->mods;
    s->piece = j->piece[0] != '\0' ? j->piece : NULL;
    s->car_piece = j->car_piece[0] != '\0' ? j->car_piece : NULL;
    char shot[EXPORT_PATH + 32];
    snprintf(shot, sizeof shot, "%s/frame.ppm", j->temp);
    snprintf(j->own[4], sizeof j->own[4], "%s", shot);
    car_race_command_free(&j->command);   /* a probe's words, before the next run's */
    if (!car_race_command(s, environ, &j->command, why, why_cap)) return 0;
    if (!proc_start(&j->run, j->command.argv, j->command.envp, NULL, why, why_cap)) return 0;
    if (j->keep == 1) j->keep = 2;
    return 1;
}

/* a run a person drives: Studio's own game settings into its scratch folder */
static int studio_play(RaceJob *j, const char *user, char *why, size_t why_cap)
{
    j->keep = 1;
    return car_race_studio_settings(user, why, why_cap);
}

/* what the game saved in a drive, into Studio's folder before the scratch one goes */
static void studio_keep(RaceJob *j)
{
    char why[300];
    if (j->keep == 2 && !car_race_studio_keep(j->own[3], why, sizeof why)) job_say(j, "%s\n", why);
    j->keep = 0;
}

/* nothing running and a game where `game` says */
static int job_can_start(const RaceJob *j, const char *game, char *why, size_t why_cap)
{
    if (j->state != RACE_JOB_IDLE || j->run.running) return refuse(why, why_cap, "a race is already running");
    struct stat st;
    if (game == NULL || stat(game, &st) != 0 || !S_ISREG(st.st_mode)) return refuse(why, why_cap, "the game's program is not where Studio looked (%s): use Locate game", game != NULL ? game : "nowhere");
    return 1;
}

/* a fresh job (the photo serial kept) with its log and scratch folder: own[3] is the scratch player folder; 0 with `why` and nothing left */
static int job_begin(RaceJob *j, const char *game, const char *cd, const char *project, const RaceLook *look, char *why, size_t why_cap)
{
    proc_free(&j->run);
    install_job_free(&j->install);
    car_race_command_free(&j->command);
    free(j->photo), free(j->log);
    const int serial = j->photo_serial;
    memset(j, 0, sizeof *j);
    j->run.fd = -1;
    install_job_init(&j->install);
    j->photo_serial = serial;
    j->look = look != NULL ? *look : car_race_look_default();
    j->log = malloc(RACE_LOG_MAX);
    if (j->log == NULL) return refuse(why, why_cap, "out of memory");
    j->log[0] = '\0';
    char user[EXPORT_PATH];
    if (!car_race_temp(j->temp, sizeof j->temp, user, sizeof user, why, why_cap)) {
        free(j->log), j->log = NULL;
        return 0;
    }
    snprintf(j->own[0], sizeof j->own[0], "%s", game), snprintf(j->own[1], sizeof j->own[1], "%s", cd), snprintf(j->own[2], sizeof j->own[2], "%s", project);
    snprintf(j->own[3], sizeof j->own[3], "%s", user);
    return 1;
}

/* a job that could not start: its scratch folder and log go */
static int job_abandon(RaceJob *j)
{
    car_race_temp_remove(j->temp);
    j->temp[0] = '\0';
    free(j->log), j->log = NULL;
    j->state = RACE_JOB_IDLE;
    return 0;
}

/* 1 when `dir` is a directory */
static int is_dir_at(const char *dir)
{
    struct stat st;
    return stat(dir, &st) == 0 && S_ISDIR(st.st_mode);
}

int car_race_copy_folder(const char *from, const char *to)
{
    FileSet set;
    fileset_init(&set);
    ExchangeError err;
    const int ok = fsio_read_tree(from, &set, &err) && fsio_write_tree(to, &set, 1, &err);
    fileset_free(&set);
    return ok;
}

/* `from` seen as `to`: a link; where there are none (Windows), a copy */
static int folder_give(const char *from, const char *to)
{
#ifdef _WIN32
    return mkdir(to, 0777) == 0 && car_race_copy_folder(from, to);
#else
    return symlink(from, to) == 0;
#endif
}

/* A kit keeps its masks flat in art-generated/car_masks and art-generated/dash_masks; the game reads TNFS_CAR_MASKS/<stem>/<tex>_mask.png (and the same for the dash).
 * For a project that is a kit (`project` has art-generated/car_masks): a folder in the job's scratch folder with that stem level, each stem a link to the kit's folder, and
 * the job's project becomes it, so the run sees the masks as they are now and the kit is never written. Any other project is left as it is. 0 with `why` when a link fails. */
static int stage_kit_masks(RaceJob *j, const ExportCar *car, const char *project, char *why, size_t why_cap)
{
    char from[EXPORT_PATH + 64], dir[EXPORT_PATH + 64], to[EXPORT_PATH + 128];
    static const struct { CarKitPath source; const char *folder; } KINDS[] = { { CAR_KIT_GEN_CAR_MASKS, "car_masks" }, { CAR_KIT_GEN_DASH_MASKS, "dash_masks" } };
    if (snprintf(from, sizeof from, "%s/%s", project, car_kit_path(CAR_KIT_GEN_CAR_MASKS)) >= (int)sizeof from || !is_dir_at(from)) return 1;
    if (snprintf(dir, sizeof dir, "%s/masks", j->temp) >= (int)sizeof dir || mkdir(dir, 0777) != 0) return refuse(why, why_cap, "cannot make a folder for the masks: %s", strerror(errno));
    for (size_t k = 0; k < sizeof KINDS / sizeof KINDS[0]; ++k) {
        if (snprintf(from, sizeof from, "%s/%s", project, car_kit_path(KINDS[k].source)) >= (int)sizeof from || !is_dir_at(from)) continue;
        if (snprintf(to, sizeof to, "%s/masks/%s", j->temp, KINDS[k].folder) >= (int)sizeof to || mkdir(to, 0777) != 0)
            return refuse(why, why_cap, "cannot make a folder for the masks: %s", strerror(errno));
        if (snprintf(to, sizeof to, "%s/masks/%s/%s", j->temp, KINDS[k].folder, car->file) >= (int)sizeof to || !folder_give(from, to))
            return refuse(why, why_cap, "cannot link the kit's masks: %s", strerror(errno));
    }
    snprintf(j->own[2], sizeof j->own[2], "%s/masks", j->temp);
    return 1;
}

static int start_common(RaceJob *j, const char *game, const char *cd, const char *project, const ExportCar *car, const char *track, const char *mods, int night,
                        const RaceLook *look, RaceJobState state, char *why, size_t why_cap)
{
    if (!job_can_start(j, game, why, why_cap)) return 0;
    if (car == NULL) return refuse(why, why_cap, "this car is not one of the game's: Drive is for the cars Edit tweak opens");
    if (mods == NULL && car_race_track_find(track) < 0) return refuse(why, why_cap, "no such track");
    if (mods != NULL && (!car_race_piece_id_ok(track) || strlen(mods) >= EXPORT_PATH)) return refuse(why, why_cap, "%s is not an installed track's id", track);
    if (strlen(game) >= EXPORT_PATH || strlen(cd) >= EXPORT_PATH || (project != NULL && strlen(project) >= EXPORT_PATH)) return refuse(why, why_cap, "a path is too long");
    if (!job_begin(j, game, cd, project != NULL ? project : "", look, why, why_cap)) return 0;
    j->setup.tweaked = project == NULL;   /* the game's own car: no masks of a project */
    const char *user = j->own[3];
    snprintf(j->track, sizeof j->track, "%s", track);
    snprintf(j->mods, sizeof j->mods, "%s", mods != NULL ? mods : "");
    j->setup.cockpit = look != NULL && look->cockpit, j->setup.gauge_set = look != NULL && look->gauge_set, j->setup.gauge_light = look != NULL ? look->gauge_light : 0;
    j->setup.weather = look != NULL ? look->weather : 0;
    j->setup.dash_start = look != NULL && look->dash_start, j->setup.screen = look != NULL ? look->screen : 0;
    j->setup.car = car, j->setup.night = night, j->setup.photo_ticks = state == RACE_JOB_RACE ? 0 : state == RACE_JOB_PROBE ? 1 : car_race_photo_ticks(car);
    j->state = state;
    if ((project != NULL && !stage_kit_masks(j, car, project, why, why_cap)) || !car_race_user_files(user, night, &j->look, why, why_cap) || (state == RACE_JOB_RACE && !studio_play(j, user, why, why_cap)) || !launch(j, why, why_cap)) return job_abandon(j);
    return 1;
}


/* 1 when the track piece zipped in `path` is a circuit, by its card's kind= (the zip Studio built, so mod.ini is at its root) */
static int zip_is_circuit(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    uint8_t *data = NULL;
    long size = 0;
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0 && (data = malloc((size_t)size)) != NULL &&
        fread(data, 1, (size_t)size, f) != (size_t)size)
        free(data), data = NULL;
    fclose(f);
    ZipArchive z;
    int circuit = 0;
    if (data != NULL && zip_open(data, (size_t)size, &z) == ZIP_OK) {
        for (size_t i = 0; i < z.count; ++i) {
            uint8_t *text = NULL;
            size_t len = 0;
            ModInfo info;
            char why[256];
            if (strcmp(z.entries[i].name, "mod.ini") != 0 || zip_extract(&z, i, &text, &len) != ZIP_OK) continue;
            circuit = mod_ini_parse(text, len, &info, why, sizeof why) && strcmp(info.kind, "circuit") == 0;
            free(text);
            break;
        }
        zip_close(&z);
    }
    free(data);
    return circuit;
}

int car_race_start_drive(RaceJob *job, const char *game, const char *cd, const char *zip, const char *piece, const ExportCar *car, const RaceLook *look,
                         char *why, size_t why_cap)
{
    if (!job_can_start(job, game, why, why_cap)) return 0;
    if (car == NULL || car->kind != EXPORT_DRIVABLE || car_race_menu_pick(car->model) < 0)
        return refuse(why, why_cap, "%s is not a car you drive", car != NULL ? car->label : "no car");
    if (piece == NULL || !car_race_piece_id_ok(piece)) return refuse(why, why_cap, "%s is not a piece's id", piece != NULL ? piece : "nothing");
    if (zip == NULL) return refuse(why, why_cap, "the drive is not set up");
    if (strlen(game) >= EXPORT_PATH || strlen(cd) >= EXPORT_PATH) return refuse(why, why_cap, "a path is too long");
    if (!job_begin(job, game, cd, "", look, why, why_cap)) return 0;
    snprintf(job->piece, sizeof job->piece, "%s", piece);
    job->drive = 1, job->queue_n = 1;
    snprintf(job->queue[0].zip, sizeof job->queue[0].zip, "%s", zip), snprintf(job->queue[0].id, sizeof job->queue[0].id, "%s", piece);
    job->setup.car = car, job->setup.piece = job->piece, job->setup.weather = look != NULL ? look->weather : 0;
    job->setup.laps = zip_is_circuit(zip) ? RACE_CIRCUIT_LAPS : 0;
    job->state = RACE_JOB_INSTALL;
    if (!car_race_user_files(job->own[3], 0, &job->look, why, why_cap) || !studio_play(job, job->own[3], why, why_cap) || !install_job_start(&job->install, game, zip, job->own[3], why, why_cap)) return job_abandon(job);
    job_say(job, "Drive of %s: you drive the %s, a time trial. A scratch player folder: installing the track.\n", piece, car->label);
    return 1;
}

static int pieces_refuse(const DrivePieces *p, char *why, size_t why_cap)
{
    if (p->track_id == NULL && p->car_id == NULL && !p->photo) return refuse(why, why_cap, "no piece to drive: the workspace's own track or car goes here");
    if (p->track_id != NULL && p->track_stem != NULL) return refuse(why, why_cap, "choose the workspace's track or one of the game's, not both");
    if (p->track_id == NULL && p->track_stem == NULL) return refuse(why, why_cap, "no track to drive on");
    if (p->car_id != NULL && p->car != NULL) return refuse(why, why_cap, "choose the workspace's car or one of the game's, not both");
    if (p->car_id == NULL && p->car == NULL) return refuse(why, why_cap, "no car to drive");
    if (p->track_id != NULL && (!car_race_piece_id_ok(p->track_id) || (p->track_zip == NULL && p->track_dir == NULL))) return refuse(why, why_cap, "%s is not a piece's id with a zip to install", p->track_id);
    if (p->car_id != NULL && (!car_race_piece_id_ok(p->car_id) || (p->car_zip == NULL && p->car_dir == NULL))) return refuse(why, why_cap, "%s is not a piece's id with a zip to install", p->car_id);
    if (p->track_id != NULL && p->car_id != NULL && (p->track_dir != NULL || p->car_dir != NULL) && strcmp(p->track_id, p->car_id) == 0) return refuse(why, why_cap, "the track and the car have the same id, %s: one player folder cannot hold both", p->car_id);
    if (p->track_stem != NULL && car_race_track_find(p->track_stem) < 0) return refuse(why, why_cap, "%s is not a track of the list", p->track_stem);
    if (p->car != NULL && (p->car->kind != EXPORT_DRIVABLE || car_race_menu_pick(p->car->model) < 0)) return refuse(why, why_cap, "%s is not a car you drive", p->car->label);
    return 1;
}

/* an installed piece's folder into the scratch player folder, as the installer would leave it */
static int copy_installed(RaceJob *j, const char *from, const char *id, char *why, size_t why_cap)
{
    char to[EXPORT_PATH + 80];
    if (snprintf(to, sizeof to, "%s/mods", j->own[3]) >= (int)sizeof to) return refuse(why, why_cap, "a path is too long");
    mkdir(to, 0777);
    if (snprintf(to, sizeof to, "%s/mods/%s", j->own[3], id) >= (int)sizeof to || !car_race_copy_folder(from, to)) return refuse(why, why_cap, "cannot copy the installed %s", id);
    return 1;
}

static int install_next(RaceJob *j, char *why, size_t why_cap);

int car_race_start_pieces(RaceJob *job, const char *game, const char *cd, const DrivePieces *p, const RaceLook *look, char *why, size_t why_cap)
{
    if (!job_can_start(job, game, why, why_cap) || !pieces_refuse(p, why, why_cap)) return 0;
    if (strlen(game) >= EXPORT_PATH || strlen(cd) >= EXPORT_PATH) return refuse(why, why_cap, "a path is too long");
    if (!job_begin(job, game, cd, "", look, why, why_cap)) return 0;
    job->drive = !p->photo;
    if (p->photo) job->setup.stage_photo = 1, job->setup.photo_ticks = LIGHT_PHOTO_TICKS_DEFAULT;
    if (p->track_id != NULL) {
        snprintf(job->piece, sizeof job->piece, "%s", p->track_id);
        snprintf(job->queue[job->queue_n].zip, sizeof job->queue[0].zip, "%s", p->track_dir != NULL ? "" : p->track_zip), snprintf(job->queue[job->queue_n].id, sizeof job->queue[0].id, "%s", p->track_id), job->queue_n++;
    } else snprintf(job->track, sizeof job->track, "%s", p->track_stem);
    if (p->car_id != NULL) {
        snprintf(job->car_piece, sizeof job->car_piece, "%s", p->car_id);
        job->queue[job->queue_n].car = 1;
        snprintf(job->queue[job->queue_n].zip, sizeof job->queue[0].zip, "%s", p->car_dir != NULL ? "" : p->car_zip), snprintf(job->queue[job->queue_n].id, sizeof job->queue[0].id, "%s", p->car_id), job->queue_n++;
    }
    job->setup.from_stage = p->from_stage, job->setup.from_node = p->from_node;
    job->setup.car = p->car, job->setup.night = p->night != 0, job->setup.race = p->race, job->setup.weather = look != NULL ? look->weather : 0;
    job->setup.dash_start = look != NULL && look->dash_start, job->setup.screen = look != NULL ? look->screen : 0;
    job->setup.laps = p->track_id != NULL && (p->track_dir != NULL ? race_mod_is_circuit(p->track_dir) : zip_is_circuit(p->track_zip)) ? RACE_CIRCUIT_LAPS : 0;
    job->state = RACE_JOB_INSTALL;
    if (!car_race_user_files(job->own[3], p->night != 0, &job->look, why, why_cap) || (!p->photo && !studio_play(job, job->own[3], why, why_cap)) ||
        (p->track_dir != NULL && !copy_installed(job, p->track_dir, p->track_id, why, why_cap)) || (p->car_dir != NULL && !copy_installed(job, p->car_dir, p->car_id, why, why_cap)))
        return job_abandon(job);
    if (job->queue_n == 0) job_say(job, "Photo, %s: %s at node %u. A scratch player folder.\n", p->night ? "night" : "day", p->track_stem, p->from_node);   /* the original stage: nothing to install */
    else job_say(job, "Drive, %s: %s on %s, %s. A scratch player folder: %s %s.\n", p->night ? "night" : "day", p->car_id != NULL ? p->car_id : p->car->label, p->track_id != NULL ? p->track_id : p->track_stem, p->from_stage <= 0 && p->race == 1 ? "head to head" : p->from_stage <= 0 && p->race == 2 ? "a single race" : "a time trial", job->queue[0].zip[0] != '\0' ? "installing" : "copying the installed", job->queue[0].id);
    return install_next(job, why, why_cap) ? 1 : job_abandon(job);
}

/* the tweak's zip is installed into the scratch folder first; `state` is the race in the window or the photo of the game's own car */
static int start_tweaked(RaceJob *job, const char *game, const char *cd, const ExportCar *car, const char *track, int night, const RaceLook *look,
                         const char *zip, const char *tweak, RaceJobState state, char *why, size_t why_cap)
{
    if (!job_can_start(job, game, why, why_cap)) return 0;
    if (car == NULL) return refuse(why, why_cap, "this car is not one of the game's: a tweak is driven on one of the game's cars");
    if (state != RACE_JOB_RACE && car->kind != EXPORT_DRIVABLE) return refuse(why, why_cap, "%s is not a car you drive: its tweak has no photo here", car->label);
    if (car_race_track_find(track) < 0) return refuse(why, why_cap, "no such track");
    if (tweak == NULL || !car_race_piece_id_ok(tweak)) return refuse(why, why_cap, "%s is not a piece's id", tweak != NULL ? tweak : "nothing");
    if (zip == NULL) return refuse(why, why_cap, "the drive is not set up");
    if (strlen(game) >= EXPORT_PATH || strlen(cd) >= EXPORT_PATH) return refuse(why, why_cap, "a path is too long");
    if (!job_begin(job, game, cd, "", look, why, why_cap)) return 0;
    snprintf(job->queue[0].zip, sizeof job->queue[0].zip, "%s", zip), snprintf(job->queue[0].id, sizeof job->queue[0].id, "%s", tweak), job->queue[0].tweak = 1, job->queue_n = 1;
    snprintf(job->track, sizeof job->track, "%s", track);
    job->setup.car = car, job->setup.night = night, job->setup.tweaked = 1, job->setup.weather = look != NULL ? look->weather : 0;
    job->setup.photo_ticks = state == RACE_JOB_RACE ? 0 : car_race_photo_ticks(car);
    job->setup.dash_start = look != NULL && look->dash_start, job->setup.screen = look != NULL ? look->screen : 0;
    job->setup.cockpit = look != NULL && look->cockpit, job->setup.gauge_set = look != NULL && look->gauge_set, job->setup.gauge_light = look != NULL ? look->gauge_light : 0;
    job->state = RACE_JOB_INSTALL;
    if (!car_race_user_files(job->own[3], night, &job->look, why, why_cap) || (state == RACE_JOB_RACE && !studio_play(job, job->own[3], why, why_cap)) ||
        !install_job_start(&job->install, game, zip, job->own[3], why, why_cap))
        return job_abandon(job);
    char note[500];
    car_race_note(car, track, note, sizeof note);
    if (state == RACE_JOB_RACE) job_say(job, "Drive, %s, with its tweak %s. %s A scratch player folder: installing the tweak.\n", night ? "night" : "day", tweak, note);
    else job_say(job, "In-game photo: %s on %s, %s, with its tweak %s. A scratch player folder: installing the tweak.\n", car->label, car_race_track_label(track), night ? "night" : "day", tweak);
    return 1;
}

int car_race_start_race_tweak(RaceJob *job, const char *game, const char *cd, const ExportCar *car, const char *track, int night, const RaceLook *look,
                              const char *zip, const char *tweak, char *why, size_t why_cap)
{
    return start_tweaked(job, game, cd, car, track, night, look, zip, tweak, RACE_JOB_RACE, why, why_cap);
}

int car_race_start_photo_tweak(RaceJob *job, const char *game, const char *cd, const ExportCar *car, const char *track, int night, const RaceLook *look,
                               const char *zip, const char *tweak, char *why, size_t why_cap)
{
    return start_tweaked(job, game, cd, car, track, night, look, zip, tweak, RACE_JOB_SHOOT, why, why_cap);
}

int car_race_start_race(RaceJob *job, const char *game, const char *cd, const char *project, const ExportCar *car, const char *track, int night, const RaceLook *look,
                        char *why, size_t why_cap)
{
    const int ok = start_common(job, game, cd, project, car, track, NULL, night, look, RACE_JOB_RACE, why, why_cap);
    if (ok) {
        char note[500];
        car_race_note(car, track, note, sizeof note);
        job_say(job, "Drive, %s. %s A scratch player folder.\n", night ? "night" : "day", note);
    }
    return ok;
}

int car_race_start_race_mod(RaceJob *job, const char *game, const char *cd, const char *project, const ExportCar *car, const char *id, const char *mods_dir, int night,
                            const RaceLook *look, char *why, size_t why_cap)
{
    if (mods_dir == NULL || mods_dir[0] == '\0') return refuse(why, why_cap, "the installed track has no folder");
    if (car != NULL && car->kind != EXPORT_DRIVABLE) return refuse(why, why_cap, "an installed track has no traffic here: choose a City, Coastal or Alpine stage for a traffic or police car");
    const int ok = start_common(job, game, cd, project, car, id, mods_dir, night, look, RACE_JOB_RACE, why, why_cap);
    if (ok) job_say(job, "Drive on the installed track %s, %s. A scratch player folder.\n", id, night ? "night" : "day");
    return ok;
}

static int start_still(RaceJob *job, const char *game, const char *cd, const char *project, const ExportCar *car, const char *track, int night, const RaceLook *look,
                       char *why, size_t why_cap)
{
    const int traffic = car != NULL && car->kind != EXPORT_DRIVABLE;
    const int ok = start_common(job, game, cd, project, car, track, NULL, night, look, traffic ? RACE_JOB_PROBE : RACE_JOB_SHOOT, why, why_cap);
    if (ok) job_say(job, "In-game photo: %s%s on %s, %s.\n", car->label, project == NULL ? ", the original," : "", car_race_track_label(track), night ? "night" : "day");
    return ok;
}

int car_race_start_photo(RaceJob *job, const char *game, const char *cd, const char *project, const ExportCar *car, const char *track, int night, const RaceLook *look,
                         char *why, size_t why_cap)
{
    return start_still(job, game, cd, project, car, track, night, look, why, why_cap);
}

int car_race_start_photo_original(RaceJob *job, const char *game, const char *cd, const ExportCar *car, const char *track, int night, const RaceLook *look,
                                  char *why, size_t why_cap)
{
    return start_still(job, game, cd, NULL, car, track, night, look, why, why_cap);
}

static void finish(RaceJob *j, int ok, const char *format, ...) __attribute__((format(printf, 3, 4)));
static void finish(RaceJob *j, int ok, const char *format, ...)
{
    char off[120], tail[124] = "";   /* T6: what was switched off, so a picture is not taken for the whole look; it always fits, the message gives way */
    car_race_look_off(&j->look, off, sizeof off);
    if (off[0] != '\0') (void)snprintf(tail, sizeof tail, " (%s)", off);   /* off < 120 bytes: tail holds it whole */
    const size_t room = sizeof j->summary - strlen(tail);
    va_list args;
    va_start(args, format);
    vsnprintf(j->summary, room, format, args);
    va_end(args);
    memcpy(j->summary + strlen(j->summary), tail, strlen(tail) + 1);
    j->ok = ok;
    j->finished = 1;
    j->state = RACE_JOB_IDLE;
    studio_keep(j);
    car_race_temp_remove(j->temp);
    j->temp[0] = '\0';
    job_say(j, "%s\n", j->summary);
}

/* the game's output and own log of a run that ended, into the job's log */
static char *collect(RaceJob *j, size_t *game_len)
{
    if (j->run.log != NULL && j->run.log_len > 0) job_log(j, j->run.log, j->run.log_len);
    char *text = take_game_log(j, game_len);
    if (text != NULL && *game_len > 0) job_log(j, text, *game_len);
    return text;
}

/* the game's line on the followed car (drive_run_shot.c): 1 on the road at the frame (`frame` the tick), 0 parked off the road, -1 no line (a game from before it) */
static int follow_line(const char *log, unsigned *frame)
{
    const char *at = log != NULL ? strstr(log, "follow: slot ") : NULL;
    if (at == NULL) return -1;
    const char *nl = strchr(at, '\n'), *frame_at = strstr(at, "the frame at tick ");
    if (strstr(at, "is parked off the road") != NULL && (nl == NULL || strstr(at, "is parked off the road") < nl)) return 0;
    if (frame_at == NULL || (nl != NULL && frame_at > nl) || sscanf(frame_at, "the frame at tick %u", frame) != 1) return -1;
    return 1;
}

static void next_draw(RaceJob *j, const char *why_not);

static void photo_done(RaceJob *j)
{
    uint8_t *rgba = NULL;
    int w = 0, h = 0;
    char why[200];
    unsigned frame = 0;
    if (j->run.exit_code != 0) { finish(j, 0, "The game ended with exit code %d: no photo. Its output is in the log.", j->run.exit_code); return; }
    const int follow = j->setup.slot > 0 && j->setup.car->kind == EXPORT_TRAFFIC ? follow_line(j->run.log, &frame) : -1;   /* the wait is asked for a traffic car only */
    if (follow == 0) { next_draw(j, "the car stayed parked off the road (it waits there until the player comes near)"); return; }
    if (!car_race_read_ppm(j->own[4], &rgba, &w, &h, why, sizeof why)) { finish(j, 0, "No photo: %s.", why); return; }
    free(j->photo);
    j->photo = rgba;
    j->photo_w = w, j->photo_h = h;
    j->photo_serial++;
    j->photo_slot = j->setup.slot, j->photo_night = j->setup.night, j->photo_seed = j->setup.seed;
    snprintf(j->photo_track, sizeof j->photo_track, "%s", j->track);
    if (j->setup.car->kind == EXPORT_DRIVABLE) {
        char view[80] = "";   /* from the dash, and the gauge light it was given */
        if (j->setup.cockpit && j->setup.gauge_set) snprintf(view, sizeof view, ", from the cockpit, gauge light %d", j->setup.gauge_light);
        else if (j->setup.cockpit) snprintf(view, sizeof view, ", from the cockpit");
        finish(j, 1, "Photo: %s on %s, %s%s.", j->setup.car->label, j->piece[0] != '\0' ? j->piece : car_race_track_label(j->track), j->setup.night ? "night" : "day", view);
    }
    else if (follow == 1) finish(j, 1, "Photo: the %s on the road (slot %d of the traffic draw %u) on %s, %s, %u ticks in.", j->setup.car->label, j->setup.slot,
                                 (unsigned)j->setup.seed, car_race_track_label(j->track), j->setup.night ? "night" : "day", frame);
    else finish(j, 1, "Photo: the camera follows the %s (slot %d of the traffic draw %u) on %s, %s, %d ticks in. Studio cannot see whether it is on screen: look.", j->setup.car->label,
                j->setup.slot, (unsigned)j->setup.seed, car_race_track_label(j->track), j->setup.night ? "night" : "day", car_race_photo_ticks(j->setup.car));
}

/* a probe ended: is the car in the draw? */
static void probe_done(RaceJob *j, const char *game_log)
{
    if (j->run.exit_code != 0) { finish(j, 0, "The game ended with exit code %d while looking for the %s in the traffic. Its output is in the log.", j->run.exit_code, j->setup.car->label); return; }
    if (game_log == NULL || strstr(game_log, "race car: slot") == NULL) {   /* an older game: it does not say who is in which slot */
        finish(j, 0, "No photo: this game does not say which car is in which slot of the traffic (it is older than this Studio). Drive (the window) still runs.");
        return;
    }
    const int slot = car_race_find_slot(game_log, j->setup.car->file);
    char why[300];
    if (slot < 0) {
        next_draw(j, "the car is not in it");
        return;
    }
    job_say(j, "Traffic draw %u: the car is in it.\n", (unsigned)j->setup.seed);
    j->setup.slot = slot;
    j->setup.photo_ticks = car_race_photo_ticks(j->setup.car);
    j->state = RACE_JOB_SHOOT;
    if (!launch(j, why, sizeof why)) finish(j, 0, "%s", why);
}

/* the draw tried has no photo of the car (`why_not`): a probe of the next one, or the end when every one was tried */
static void next_draw(RaceJob *j, const char *why_not)
{
    char why[300];
    job_say(j, "Traffic draw %u: %s.\n", (unsigned)j->setup.seed, why_not);
    if (j->setup.slot > 0) j->parked++;
    if (++j->probes > RACE_SEEDS || j->parked >= RACE_PARKED_DRAWS) {
        if (j->parked)
            finish(j, 0, "No photo: in the %d draws of the traffic that had it, the %s stayed parked off the road until the frame. Drive (the window) may still show it.",
                   j->parked, j->setup.car->label);
        else
            finish(j, 0, "No photo: the %s was in none of %d draws of the traffic, so there is no tick where it is on screen. Drive (the window) may still show it.",
                   j->setup.car->label, j->probes);
        return;
    }
    j->setup.seed = RACE_SEED_FIRST + (uint32_t)(j->probes - 1);
    j->setup.slot = 0;
    j->setup.photo_ticks = 1;
    j->state = RACE_JOB_PROBE;
    if (!launch(j, why, sizeof why)) finish(j, 0, "%s", why);
}

/* the game's line on a piece (track_pieces.c, car_pieces.c): "<kind> piece: <id> is track N" ("is car N") or "<kind> piece: <id> refused: ..."; kept in the job when the log has it.
 * `whole`: only a line the game has ended (while it runs, the last line may be half written: "track 1" of "track 12"). `*n` is the number it took, -1 refused */
static void line_seen(const char *log, const char *kind, const char *id, const char *is, int whole, int *n, char *line, size_t line_cap)
{
    char head[100];
    if (log == NULL || *n != 0 || snprintf(head, sizeof head, "%s piece: %s ", kind, id) >= (int)sizeof head) return;
    const char *at = strstr(log, head);
    if (at == NULL) return;
    const char *nl = strchr(at, '\n');
    if (whole && nl == NULL) return;
    const size_t len = nl != NULL ? (size_t)(nl - at) : strlen(at);
    snprintf(line, line_cap, "%.*s", (int)(len < line_cap ? len : line_cap - 1), at);
    int got = 0;
    char format[32];
    snprintf(format, sizeof format, "%s %%d", is);
    if (sscanf(at + strlen(head), format, &got) == 1 && got > 0) *n = got;
    else if (strncmp(at + strlen(head), "refused", 7) == 0) *n = -1;
}

static void piece_seen(RaceJob *j, const char *log, int whole)
{
    if (j->piece[0] != '\0') line_seen(log, "track", j->piece, "is track", whole, &j->piece_track, j->piece_line, sizeof j->piece_line);
    if (j->car_piece[0] != '\0') line_seen(log, "car", j->car_piece, "is car", whole, &j->car_piece_n, j->car_piece_line, sizeof j->car_piece_line);
}

/* what the game has not said yet of the job's pieces */
static int piece_waiting(const RaceJob *j)
{
    return (j->piece[0] != '\0' && j->piece_track == 0) || (j->car_piece[0] != '\0' && j->car_piece_n == 0);
}

/* while the game runs, its log now and then (it writes it line by line), until it says the pieces' lines */
static void piece_watch(RaceJob *j)
{
    if (!j->drive || !piece_waiting(j) || ++j->piece_polls < RACE_PIECE_POLLS) return;
    j->piece_polls = 0;
    char path[EXPORT_PATH + 32];
    if (snprintf(path, sizeof path, "%s/logs/spirited-drive.log", j->own[3]) >= (int)sizeof path) return;
    FILE *f = fopen(path, "rb");
    if (f == NULL) return;
    char *text = malloc(PROC_LOG_MAX + 1);
    if (text != NULL) {
        const size_t n = fread(text, 1, PROC_LOG_MAX, f);
        text[n] = '\0';
        piece_seen(j, text, 1);
    }
    free(text);
    fclose(f);
}

/* a test drive ended: what the game said of the piece */
static void drive_done(RaceJob *j, const char *game_log)
{
    piece_seen(j, game_log, 0);
    const char *ended = j->run.stopped ? "Stopped" : j->run.exit_code == 0 ? "The game ended" : "The game ended with an error";
    if (j->car_piece[0] != '\0' || j->piece[0] == '\0') {   /* an own car in it: both pieces' lines are told */
        if (j->car_piece_n < 0) finish(j, 0, "%s. The game says: %s.", ended, j->car_piece_line + strlen("car piece: "));
        else if (j->piece_track < 0) finish(j, 0, "%s. The game says: %s.", ended, j->piece_line + strlen("track piece: "));
        else if (!piece_waiting(j)) {
            char track[160] = "";
            if (j->piece[0] != '\0') snprintf(track, sizeof track, ", on %s as track %d", j->piece, j->piece_track);
            finish(j, j->run.stopped || j->run.exit_code == 0, "%s. The game took %s as car %d%s.", ended, j->car_piece, j->car_piece_n, track);
        } else if (j->run.stopped) finish(j, 0, "Stopped before the game said whether it took %s.", j->car_piece);
        else finish(j, 0, "%s before the game said whether it took %s (exit code %d). Its output is in the log.", ended, j->car_piece, j->run.exit_code);
        return;
    }
    if (j->piece_track > 0) finish(j, j->run.stopped || j->run.exit_code == 0, "%s. The game took %s as track %d, driven with the %s.", ended, j->piece, j->piece_track, j->setup.car->label);
    else if (j->piece_track < 0) finish(j, 0, "%s. The game says: %s.", ended, j->piece_line + strlen("track piece: "));
    else if (j->run.stopped) finish(j, 0, "Stopped before the game said whether it took %s.", j->piece);
    else finish(j, 0, "%s before the game said whether it took %s (exit code %d). Its output is in the log.", ended, j->piece, j->run.exit_code);
}

/* every piece is in the scratch folder: the edition that names them, then the game */
static int pieces_run(RaceJob *j, char *why, size_t why_cap)
{
    j->state = j->setup.photo_ticks > 0 ? RACE_JOB_SHOOT : RACE_JOB_RACE;   /* a tweak's In-game photo ends in its picture; the others are a race in a window */
    DriveSession session;   /* the pieces in the scratch folder, named by the edition the game starts with */
    memset(&session, 0, sizeof session);
    int ok = 1;
    for (int i = 0; ok && i < j->queue_n; ++i) ok = j->queue[i].car ? drive_session_add_car(&session, j->queue[i].id, why, why_cap) : j->queue[i].tweak ? drive_session_add_tweak(&session, j->queue[i].id, why, why_cap) : drive_session_add_track(&session, j->queue[i].id, why, why_cap);
    return ok && drive_session_write(j->own[3], &session, why, why_cap) && launch(j, why, why_cap);
}

/* the installer on the next piece that comes as a zip (into the same scratch folder); none left: the game */
static int install_next(RaceJob *j, char *why, size_t why_cap)
{
    while (j->queue_at < j->queue_n && j->queue[j->queue_at].zip[0] == '\0') ++j->queue_at;
    if (j->queue_at >= j->queue_n) return pieces_run(j, why, why_cap);
    install_job_free(&j->install);
    return install_job_start(&j->install, j->own[0], j->queue[j->queue_at].zip, j->own[3], why, why_cap);
}

/* a test drive's install: while it runs nothing else; ended, its output into the log, then the game, or the end of the job saying why not */
static void install_step(RaceJob *j)
{
    char why[300];
    const char *id = j->queue[j->queue_at].id;
    if (install_job_poll(&j->install)) return;
    if (j->install.run.log != NULL && j->install.run.log_len > 0) job_log(j, j->install.run.log, j->install.run.log_len);
    if (j->install.run.stopped) { finish(j, 0, "Stopped while the game installed %s.", id); return; }
    if (!j->install.ok) { finish(j, 0, "The game did not install %s: %s. Its output is in the log.", id, j->install.why); return; }
    ++j->queue_at;
    if (!install_next(j, why, sizeof why)) finish(j, 0, "%s", why);
}

int car_race_installing(const RaceJob *j)
{
    return j->state == RACE_JOB_INSTALL;
}

int car_race_poll(RaceJob *j)
{
    if (j->state == RACE_JOB_IDLE) return 0;
    if (j->state == RACE_JOB_INSTALL) {
        install_step(j);
        return j->state != RACE_JOB_IDLE;
    }
    if (proc_poll(&j->run)) {
        piece_watch(j);
        return 1;
    }
    size_t n = 0;
    char *game_log = collect(j, &n);
    const RaceJobState was = j->state;
    if (j->drive) drive_done(j, game_log);
    else if (j->run.stopped && was != RACE_JOB_RACE) finish(j, 0, "Stopped.");
    else if (was == RACE_JOB_RACE) finish(j, j->run.exit_code == 0 || j->run.stopped, j->run.stopped ? "Stopped." : j->run.exit_code == 0 ? "The game ended." : "The game ended with exit code %d.", j->run.exit_code);
    else if (was == RACE_JOB_PROBE) probe_done(j, game_log);
    else photo_done(j);
    free(game_log);
    return j->state != RACE_JOB_IDLE;
}

void car_race_stop(RaceJob *j)
{
    if (j->state == RACE_JOB_INSTALL) install_job_stop(&j->install);
    else proc_stop(&j->run);
}

int car_race_busy(const RaceJob *j)
{
    return j->state != RACE_JOB_IDLE;
}

void car_race_free(RaceJob *j)
{
    proc_free(&j->run);
    install_job_free(&j->install);
    car_race_command_free(&j->command);
    if (j->temp[0] != '\0') studio_keep(j), car_race_temp_remove(j->temp);
    free(j->photo);
    free(j->log);
    memset(j, 0, sizeof *j);
    j->run.fd = -1;
    install_job_init(&j->install);
}
