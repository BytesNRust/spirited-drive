/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see usage_race.h. */
#include "game/frontend/usage_race.h"

#include "game/frontend/race_settings.h"
#include "game/race/difficulty.h"
#include "game/race/weather.h"
#include "game/sys/port_settings.h"

#include <stddef.h>

enum { ENDED_FINISHED = 1, ENDED_OUT = 0x10, CAMERAS_TOLD = 6 };

static const char *weather_word(const DriveTold *t)
{
    if (t->snow) return "snow";
    return t->weather == WEATHER_FOG ? "fog" : t->weather == WEATHER_RAIN ? "rain" : t->weather == WEATHER_STORM ? "storm" : NULL;
}

static const char *light_word(int light)
{
    return light == LIGHT_TIME_DAWN ? "dawn" : light == LIGHT_TIME_DUSK ? "dusk" : light == LIGHT_TIME_NIGHT ? "night" : NULL;
}

UsageRaceEnd usage_race_of(const UsageRaceRaw *r)
{
    static const char *const KINDS[RACE_TYPES] = { "time_trial", "head_to_head", "single", "tournament" };
    const int finished = r->over && r->end_request == ENDED_FINISHED;
    UsageRaceEnd e = { .track = usage_track(r->track), .car = usage_car(r->car), .mode = r->mode,
                       .kind = KINDS[r->race_type >= 0 && r->race_type < RACE_TYPES ? r->race_type : RACE_SINGLE],
                       .laps = r->told.laps, .result = finished ? "finished" : r->over && r->end_request == ENDED_OUT ? "dnf" : "quit",
                       .position = finished ? r->place + 1 : 0, .seconds = r->seconds, .weather = weather_word(&r->told), .light = light_word(r->told.light),
                       .mirror = r->mirror != 0, .rally = r->rally != 0, .reverse = r->told.reverse != 0, .cheats = r->cheats != 0,
                       .difficulty = r->told.difficulty == DIFFICULTY_EASY ? "easy" : r->told.difficulty == DIFFICULTY_HARD ? "hard" : NULL,
                       .gearbox = r->automatic ? "auto" : "manual", .has_camera = r->told.camera >= 0 && r->told.camera < CAMERAS_TOLD,
                       .racers = r->racers, .fps = r->told.fps, .hz = r->told.hz };
    if (e.has_camera) e.camera = r->told.camera;
    if (r->linked) {
        e.net = r->watching ? "watch" : r->host ? "host" : "guest";
        e.humans = r->humans;
        e.drop = r->lost ? "me" : r->others_dropped ? "others" : NULL;
    }
    return e;
}
