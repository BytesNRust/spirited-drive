/* The command line and environment of a run (car_race.h): a car's race or photo and a Test drive of pieces, built by pure functions. */
#include "car_race.h"
#include "car_race_internal.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the weathers as TNFS_WEATHER says them */
static const char *const WEATHER_WORDS[RACE_WEATHERS] = { "clear", "fog", "rain", "storm" };
enum { RACE_WEATHER_RAIN = 2 };   /* rain and the storm above it have the wipers on */

/* `word` made from the format, appended to `list` (`*count` of `cap`) */
static int add_word(char **list, int *count, int cap, const char *format, va_list args)
{
    char buf[RACE_WORD_MAX];
    const int n = vsnprintf(buf, sizeof buf, format, args);
    if (*count >= cap || n < 0 || n >= (int)sizeof buf) return 0;
    list[*count] = strdup(buf);
    if (list[*count] == NULL) return 0;
    list[++*count] = NULL;
    return 1;
}

int car_race_add_inherited(char **list, int *count, int cap, const char *word)
{
    if (*count >= cap) return 0;
    list[*count] = strdup(word);
    if (list[*count] == NULL) return 0;
    list[++*count] = NULL;
    return 1;
}

static int add_arg(RaceCommand *c, const char *format, ...) __attribute__((format(printf, 2, 3)));
static int add_arg(RaceCommand *c, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int ok = add_word(c->argv, &c->argc, RACE_ARGS, format, args);
    va_end(args);
    return ok;
}

static int add_env(RaceCommand *c, const char *format, ...) __attribute__((format(printf, 2, 3)));
static int add_env(RaceCommand *c, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int ok = add_word(c->envp, &c->envc, RACE_ENVS, format, args);
    va_end(args);
    return ok;
}

void car_race_command_free(RaceCommand *c)
{
    for (int i = 0; i < c->argc; ++i) free(c->argv[i]);
    for (int i = 0; i < c->envc; ++i) free(c->envp[i]);
    memset(c, 0, sizeof *c);
}

/* a piece's id is a folder name: letters, digits, '-' and '_' */
int car_race_piece_id_ok(const char *id)
{
    if (id[0] == '\0' || strlen(id) >= sizeof ((RaceJob *)0)->piece) return 0;
    for (const char *c = id; *c != '\0'; ++c)
        if (!isalnum((unsigned char)*c) && *c != '-' && *c != '_') return 0;
    return 1;
}

/* the midday art, as a race from the menus takes it: a bare --drive takes the morning/evening art and its orange sky */
static const char MIDDAY[] = "TNFS_MIDDAY=1";

/* Test drive: the piece the run installed (--mods: the profile's mods are the scratch folder's, empty but for it), a time trial in the window with the menu's car */
/* the look's weather for the game: none for clear; rain and the storm with the wipers on (the dash's blades sweep: what the rain is chosen to see) */
static int add_weather(RaceCommand *out, int weather)
{
    if (weather <= 0 || weather >= RACE_WEATHERS) return 1;
    return add_env(out, "TNFS_WEATHER=%s", WEATHER_WORDS[weather]) && (weather < RACE_WEATHER_RAIN || add_env(out, "TNFS_WIPERS=1"));
}

/* a window run from the dash and in a window shape of its own (RaceLook dash_start, screen) */
static int add_dash(RaceCommand *out, const RaceSetup *s)
{
    static const char *const SCREENS[] = { "4:3", "16:10", "16:9", "21:9" };
    if (s->photo_ticks > 0) return 1;
    return (!s->dash_start || add_env(out, "TNFS_VIEW=0")) && (s->screen < 1 || s->screen > 4 || add_env(out, "TNFS_SCREEN=%s", SCREENS[s->screen - 1]));
}

static int drive_command(const RaceSetup *s, char *const *base, RaceCommand *out, char *why, size_t why_cap)
{
    if (s->weather < 0 || s->weather >= RACE_WEATHERS) return refuse(why, why_cap, "the weather is 0 to %d", RACE_WEATHERS - 1);
    if (s->game == NULL || s->cd == NULL || s->cd[0] == '\0' || s->user == NULL || (s->car == NULL && s->car_piece == NULL)) return refuse(why, why_cap, "the drive is not set up (no game files)");
    if (s->piece != NULL && !car_race_piece_id_ok(s->piece)) return refuse(why, why_cap, "%s is not a piece's id", s->piece);
    if (s->car_piece != NULL && !car_race_piece_id_ok(s->car_piece)) return refuse(why, why_cap, "%s is not a piece's id", s->car_piece);
    if (s->piece == NULL && (s->track == NULL || car_race_track_find(s->track) < 0)) return refuse(why, why_cap, "%s is not a track of the list", s->track != NULL ? s->track : "no track");
    if (s->car_piece == NULL && (s->car->kind != EXPORT_DRIVABLE || car_race_menu_pick(s->car->model) < 0)) return refuse(why, why_cap, "%s is not a car you drive", s->car->label);
    const int photo = s->photo_ticks > 0;
    if (photo && (s->shot == NULL || s->car_piece != NULL)) return refuse(why, why_cap, "no file for the photo, or a car that is not one of the game's");
    int ok = add_arg(out, "%s", s->game) && add_arg(out, "--data") && add_arg(out, "%s", s->cd) && add_arg(out, "--user") && add_arg(out, "%s", s->user) &&
             add_arg(out, "--drive") && add_arg(out, "%s", s->piece != NULL ? s->piece : car_race_track(car_race_track_find(s->track))->stem) && add_arg(out, "--car");
    if (photo)   /* a photo takes the car's model, alone, and one frame after `photo_ticks` */
        ok = ok && add_arg(out, "%d", s->car->model) && add_arg(out, "--racers") && add_arg(out, "1") && add_arg(out, "--node") && add_arg(out, "%d", s->photo_ticks) && add_arg(out, "--screenshot") && add_arg(out, "%s", s->shot);
    else
        ok = ok && (s->car_piece != NULL ? add_arg(out, "%s", s->car_piece) : add_arg(out, "%d", car_race_menu_pick(s->car->model))) && add_arg(out, "--type") && add_arg(out, "%d", s->from_stage > 0 || s->race < 0 || s->race > 2 ? 0 : s->race);
    for (char *const *e = base; ok && e != NULL && *e != NULL; ++e)
        if (strncmp(*e, "TNFS_", 5) != 0 && !(photo && strncmp(*e, "SDL_", 4) == 0)) ok = car_race_add_inherited(out->envp, &out->envc, RACE_ENVS, *e);
    ok = ok && add_env(out, MIDDAY) && add_weather(out, s->weather) && add_dash(out, s) && (s->laps <= 0 || add_env(out, "TNFS_LAPS=%d", s->laps));
    ok = ok && (s->from_stage <= 0 || add_env(out, "TNFS_DRIVE_STAGE=%d", s->from_stage));
    ok = ok && (photo || add_env(out, "TNFS_DRIVE_SAVE=1"));   /* the music, volumes... a person changes are saved for Studio to keep */
    ok = ok && ((s->from_stage <= 0 && !photo) || add_env(out, "TNFS_START_NODE=%u", s->from_node));
    if (photo)   /* headless, from the bumper (TNFS_VIEW 1, light_photo.c's first view), the car standing */
        ok = ok && add_env(out, "TNFS_AUTOPILOT=1") && add_env(out, "TNFS_FRAMES=1") && add_env(out, "TNFS_NO_HUD=1") && add_env(out, "TNFS_VIEW=1") && add_env(out, "SDL_VIDEO_DRIVER=dummy") &&
             add_env(out, "SDL_AUDIO_DRIVER=dummy") && add_env(out, "SDL_AUDIODRIVER=dummy");
    if (ok) return 1;
    car_race_command_free(out);
    return refuse(why, why_cap, "the command is too long");
}

int car_race_command(const RaceSetup *s, char *const *base, RaceCommand *out, char *why, size_t why_cap)
{
    memset(out, 0, sizeof *out);
    if (s->piece != NULL || s->car_piece != NULL || s->stage_photo) return drive_command(s, base, out, why, why_cap);
    const int traffic = s->car != NULL && s->car->kind != EXPORT_DRIVABLE;
    const int mod = s->track_mods != NULL && s->track_mods[0] != '\0';
    const int ti = mod ? -1 : car_race_track_find(s->track);
    if (s->car == NULL || s->game == NULL || s->cd == NULL || s->project == NULL || s->user == NULL || s->track == NULL) return refuse(why, why_cap, "the race is not set up");
    if (ti < 0 && !mod) return refuse(why, why_cap, "%s is not a track of the list", s->track);
    if (mod && !car_race_piece_id_ok(s->track)) return refuse(why, why_cap, "%s is not an installed track's id", s->track);
    if (traffic && mod) return refuse(why, why_cap, "an installed track has no traffic here: choose a City, Coastal or Alpine stage for a traffic or police car");
    if (traffic && !car_race_track(ti)->stage) return refuse(why, why_cap, "%s has no traffic: choose a City, Coastal or Alpine stage for a traffic or police car", car_race_track(ti)->label);
    if (s->photo_ticks > 0 && s->shot == NULL) return refuse(why, why_cap, "no file for the photo");
    if (s->weather < 0 || s->weather >= RACE_WEATHERS) return refuse(why, why_cap, "the weather is 0 to %d", RACE_WEATHERS - 1);
    int ok = add_arg(out, "%s", s->game) && add_arg(out, "--data") && add_arg(out, "%s", s->cd) && add_arg(out, "--user") && add_arg(out, "%s", s->user);
    if (ok && mod) ok = add_arg(out, "--mods") && add_arg(out, "%s", s->track_mods);   /* the installed track's folder: the game finds the track by its id there */
    ok = ok && add_arg(out, "--drive") && add_arg(out, "%s", mod ? s->track : car_race_track(ti)->stem);
    const int model = traffic ? RACE_TRAFFIC_PLAYER_MODEL : s->car->model;   /* the player's car; for a traffic or police car the traffic is the test */
    const int number = s->photo_ticks > 0 ? model : car_race_menu_pick(model);   /* a photo takes the model, a race in a window the menu's number */
    if (number < 0) {
        car_race_command_free(out);
        return refuse(why, why_cap, "%s has no number in the game's car menu", s->car->label);
    }
    ok = ok && add_arg(out, "--car") && add_arg(out, "%d", number);
    if (traffic) ok = ok && add_arg(out, "--type") && add_arg(out, "1");
    else if (s->photo_ticks > 0) ok = ok && add_arg(out, "--racers") && add_arg(out, "1");
    else ok = ok && add_arg(out, "--type") && add_arg(out, "0");   /* T4: the window's race is Control Central's: a time trial has the car alone */
    if (s->photo_ticks > 0) ok = ok && add_arg(out, "--node") && add_arg(out, "%d", s->photo_ticks) && add_arg(out, "--screenshot") && add_arg(out, "%s", s->shot);
    for (char *const *e = base; ok && e != NULL && *e != NULL; ++e) {
        if (strncmp(*e, "TNFS_", 5) == 0 || (s->photo_ticks > 0 && strncmp(*e, "SDL_", 4) == 0)) continue;
        ok = car_race_add_inherited(out->envp, &out->envc, RACE_ENVS, *e);
    }
    if (s->photo_ticks <= 0) ok = ok && add_env(out, "TNFS_DRIVE_SAVE=1");
    if (!s->tweaked) {   /* a tweak installed in the player folder brings its masks itself */
        ok = ok && add_env(out, "TNFS_CAR_MASKS=%s/car_masks", s->project);
        if (!traffic) ok = ok && add_env(out, "TNFS_DASH_MASKS=%s/dash_masks", s->project);
    }
    if (s->photo_ticks > 0)   /* headless, the follow camera behind the car as the car card's picture has it */
        ok = ok && add_env(out, "SDL_VIDEO_DRIVER=dummy") && add_env(out, "SDL_RENDER_DRIVER=software") && add_env(out, "SDL_AUDIO_DRIVER=dummy") &&
             add_env(out, "SDL_AUDIODRIVER=dummy") && add_env(out, "TNFS_VIEW=%d", s->cockpit && !traffic ? 0 : 3);
    if (s->photo_ticks > 0 && !traffic && s->gauge_set) ok = ok && add_env(out, "TNFS_GAUGE_LIGHT=%d", s->gauge_light);
    if (s->car->kind == EXPORT_POLICE && s->photo_ticks > 0) ok = ok && add_env(out, "TNFS_POLICE_NEAR=%d", RACE_POLICE_NEAR);   /* chasing the player from behind: a camera on it sees it */
    if (s->slot > 0) ok = ok && add_env(out, "TNFS_FOLLOW_CAR=%d", s->slot);
    if (s->slot > 0 && s->photo_ticks > 0 && s->car->kind == EXPORT_TRAFFIC) ok = ok && add_env(out, "TNFS_FOLLOW_SETTLE=%d", RACE_FOLLOW_SETTLE);   /* parked until the player nears */
    if (s->seed != 0) ok = ok && add_env(out, "TNFS_DRIVE_SEED=%u", (unsigned)s->seed);
    ok = ok && add_env(out, MIDDAY) && add_weather(out, s->weather) && add_dash(out, s);
    if (ok) return 1;
    car_race_command_free(out);
    return refuse(why, why_cap, "the command is too long");
}
