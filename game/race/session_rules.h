/* port (online): the rules of a link session that only the host chooses, sent to every guest after the setup. The setup (004fb7bc) already holds the track, race type, laps,
 * cars, seed and track flags; these are the port's own settings that change the race or the cars' look and that each machine used to read from its own files. A guest
 * that gets none (an older host) keeps what it did before: Original difficulty, no reverse, its own settings. */
#ifndef TNFS_SESSION_RULES_H
#define TNFS_SESSION_RULES_H

#include <stddef.h>
#include <stdint.h>

enum { SESSION_STOCK = 0, SESSION_RESTORED = 1, SESSION_RESTOMOD = 2, SESSION_SLOTS = 8, SESSION_RULES_VERSION = 6 };
enum { SESSION_VERSION_AT = 8, SESSION_MODE_AT = 9, SESSION_DIFFICULTY_AT = 10, SESSION_WEATHER_AT = 11, SESSION_PAINT_AT = 21, SESSION_SNOW_AT = 29, SESSION_MIRROR_AT = 30, SESSION_RALLY_AT = 31,
       SESSION_NIGHT_AT = 32, SESSION_WARRIOR_AT = 33, SESSION_TRAFFIC_AT = 34, SESSION_RULES_SIZE_V1 = 29, SESSION_RULES_SIZE_V2 = 30, SESSION_RULES_SIZE_V3 = 32, SESSION_RULES_SIZE_V4 = 33,
       SESSION_RULES_SIZE_V5 = 34,
       SESSION_RULES_SIZE = 35 };   /* version 2 added the snow at the end, version 3 the variants after it, version 4 the night, version 5 the Warrior, version 6 the single race's traffic */

typedef struct {
    uint8_t mode;            /* SESSION_*: the host's mode, which governs the session's shared rules */
    uint8_t difficulty;      /* 0 Easy, 1 Original, 2 Hard (difficulty.h) */
    uint8_t weather;         /* WEATHER_* (weather.h) */
    uint8_t reverse;         /* the circuit driven the other way round */
    uint8_t lunar_springs;   /* the moon's textures on Rusty Springs' rally */
    uint8_t lunar_gravity;   /* the moon's pull and grip: LunarGravity (port_extras.h), 0 off, 1 the moon's race, 2 every track */
    uint8_t rally_gravel;    /* gravel noise and dust */
    uint8_t cheats;          /* EXTRAS_MARK_* (extras_marks.h): NITRO 1, EXPLODE 2, TURBO 4 */
    uint8_t rain_grip;       /* with wet weather the road's grip is reduced */
    uint8_t liveries;        /* the car colours (CUSTOMIZE) are on: every machine draws the paints below; off, the exe's colours */
    uint8_t time_of_day;     /* the exe's: 0 morning, 1 midday, 2 evening */
    uint8_t light_time;        /* the baked light's: LIGHT_TIME_* (port_settings.h); on the wire byte 20 says dusk for the night and version 4's last byte says night, since a
                                * reader refuses the whole record with a byte 20 past dusk (every release before version 4 does) */
    uint8_t snow_weather;    /* (version 2) the snow of a snowy track (weather_snow.h) and its rally on snow (rally_gravel.h): the host's, since it changes the grip; 0 from a version 1 host */
    uint8_t variants;        /* (version 3, dep56) 1: the host sent the two below and every machine races them; 0 from an older host, whose own (Control Central's link settings) stay */
    uint8_t mirror, rally;   /* (version 3) the host's 004fbad8 and 004fbadc as its race runs them: Restomod's switches, a Restomod tournament's variants, or the exe's entries */
    uint8_t warrior;         /* (version 5) the host's Warrior is on offer: the session's cars list it for everyone or for no one */
    uint8_t warrior_sent;    /* (version 5) 1: the host said; 0 from an older host, whose guest keeps its own */
    uint8_t single_race_traffic; /* (version 6) 1: the host's Single race, Traffic in a race of two players; 0 from an older host */
    uint8_t paint[SESSION_SLOTS];   /* each slot's paint (PAINT_OWN 0, PAINT_SECOND 1, PAINT_CATALOGUE + k; 0xff: the race's own draw) */
} SessionRules;

/* The record as it goes on the wire: "TNFSSYN1", the version, then the fields in the order above; SESSION_RULES_SIZE */
int session_rules_put(const SessionRules *rules, uint8_t out[SESSION_RULES_SIZE]);
/* 1 and `*out` when `data` (size bytes) is a record of this version or a later one (its extra bytes are skipped) with every field in range; else 0 and `*out` untouched */
int session_rules_get(const uint8_t *data, size_t size, SessionRules *out);

/* Whether the Warrior is on offer to a guest of the session: the host's when its rules say (`rules` with warrior_sent), else `own` (an older host, no rules yet, no session) */
int session_rules_warrior(const SessionRules *rules, int own);

/* The session the race in progress runs under: set from a guest's trailer or the host's own rules, NULL when the session has none (a solo race, an older host) */
void session_rules_set(const SessionRules *rules);
const SessionRules *session_rules_active(void);

#endif
