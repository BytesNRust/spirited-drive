#include "game/race/session_rules.h"

#include "game/frontend/link_node.h"
#include "game/net/net_protocol.h"
#include "game/race/weather.h"
#include "game/sys/port_settings.h"

#include <string.h>

/* the record's version and the network protocol number move together: 0.14.0 raised the number to 2 with version 5 (the host's Warrior); the number went to 3 with the same record, for the lunar crash that falls at the moon's pace (a change of the race's computation, not of the record); 4 was the wheel's fine steering in the input words, 5 the computer rivals' grip in rain and snow, and 6 goes with record version 6 (the single race's traffic) */
/* A missed bump fails to build here: changing the rules record means raising NET_PROTOCOL (game/net/net_protocol.h); then move this pair together. */
typedef char rules_version_6_goes_with_net_protocol_6[(SESSION_RULES_VERSION == 6 && NET_PROTOCOL == 6) ? 1 : -1];

static const uint8_t MAGIC[8] = { 'T', 'N', 'F', 'S', 'S', 'Y', 'N', '1' };

int session_rules_put(const SessionRules *r, uint8_t out[SESSION_RULES_SIZE])
{
    memcpy(out, MAGIC, sizeof MAGIC);
    out[SESSION_VERSION_AT] = SESSION_RULES_VERSION;
    out[SESSION_MODE_AT] = r->mode, out[SESSION_DIFFICULTY_AT] = r->difficulty, out[SESSION_WEATHER_AT] = r->weather;
    out[12] = r->reverse, out[13] = r->lunar_springs, out[14] = r->lunar_gravity, out[15] = r->rally_gravel, out[16] = r->cheats;
    out[17] = r->rain_grip, out[18] = r->liveries, out[19] = r->time_of_day;
    out[20] = r->light_time == LIGHT_TIME_NIGHT ? LIGHT_TIME_DUSK : r->light_time;
    out[SESSION_NIGHT_AT] = r->light_time == LIGHT_TIME_NIGHT;
    memcpy(out + SESSION_PAINT_AT, r->paint, SESSION_SLOTS);
    out[SESSION_SNOW_AT] = r->snow_weather;
    out[SESSION_MIRROR_AT] = r->mirror, out[SESSION_RALLY_AT] = r->rally;
    out[SESSION_WARRIOR_AT] = r->warrior;
    out[SESSION_TRAFFIC_AT] = r->single_race_traffic;
    return SESSION_RULES_SIZE;
}

int session_rules_get(const uint8_t *d, size_t size, SessionRules *out)
{
    if (d == NULL || size < SESSION_RULES_SIZE_V1 || memcmp(d, MAGIC, sizeof MAGIC) != 0 || d[SESSION_VERSION_AT] < 1) return 0;
    const int has_snow = d[SESSION_VERSION_AT] >= 2;   /* a version 1 record is 29 bytes: no snow */
    if (has_snow && (size < SESSION_RULES_SIZE_V2 || d[SESSION_SNOW_AT] > 1)) return 0;
    const int has_variants = d[SESSION_VERSION_AT] >= 3;   /* a version 2 record is 30 bytes: the guest keeps its own */
    if (has_variants && (size < SESSION_RULES_SIZE_V3 || d[SESSION_MIRROR_AT] > 1 || d[SESSION_RALLY_AT] > 1)) return 0;
    const int has_night = d[SESSION_VERSION_AT] >= 4;   /* a version 3 record is 32 bytes: its dusk is a dusk */
    if (has_night && (size < SESSION_RULES_SIZE_V4 || d[SESSION_NIGHT_AT] > 1)) return 0;
    const int has_warrior = d[SESSION_VERSION_AT] >= 5;   /* a version 4 record is 33 bytes: the guest keeps its own */
    if (has_warrior && (size < SESSION_RULES_SIZE_V5 || d[SESSION_WARRIOR_AT] > 1)) return 0;
    const int has_traffic = d[SESSION_VERSION_AT] >= 6;   /* a version 5 record is 34 bytes: no traffic */
    if (has_traffic && (size < SESSION_RULES_SIZE || d[SESSION_TRAFFIC_AT] > 1)) return 0;
    if (d[SESSION_MODE_AT] > SESSION_RESTOMOD || d[SESSION_DIFFICULTY_AT] > 2 || d[SESSION_WEATHER_AT] >= WEATHER_COUNT) return 0;
    if (d[12] > 1 || d[13] > 1 || d[14] > 2 || d[15] > 1 || d[16] > 7 || d[17] > 1 || d[18] > 1 || d[19] > 2 || d[20] > 2) return 0;
    SessionRules r;
    r.mode = d[SESSION_MODE_AT], r.difficulty = d[SESSION_DIFFICULTY_AT], r.weather = d[SESSION_WEATHER_AT];
    r.reverse = d[12], r.lunar_springs = d[13], r.lunar_gravity = d[14], r.rally_gravel = d[15], r.cheats = d[16];
    r.rain_grip = d[17], r.liveries = d[18], r.time_of_day = d[19], r.light_time = d[20];
    if (has_night && d[SESSION_NIGHT_AT] != 0) r.light_time = LIGHT_TIME_NIGHT;
    memcpy(r.paint, d + SESSION_PAINT_AT, SESSION_SLOTS);
    r.snow_weather = has_snow ? d[SESSION_SNOW_AT] : 0;
    r.variants = (uint8_t)has_variants;
    r.warrior = has_warrior ? d[SESSION_WARRIOR_AT] : 0, r.warrior_sent = (uint8_t)has_warrior;
    r.single_race_traffic = has_traffic ? d[SESSION_TRAFFIC_AT] : 0;
    r.mirror = has_variants ? d[SESSION_MIRROR_AT] : 0, r.rally = has_variants ? d[SESSION_RALLY_AT] : 0;
    *out = r;
    return 1;
}

int session_rules_warrior(const SessionRules *rules, int own) { return rules != NULL && rules->warrior_sent != 0 ? rules->warrior != 0 : own != 0; }

static SessionRules active;
static int has_active;

void session_rules_set(const SessionRules *rules)
{
    if (rules != NULL) active = *rules;
    has_active = rules != NULL;
}

const SessionRules *session_rules_active(void) { return has_active ? &active : NULL; }

/* port: this file's share of a machine's state, for the sim (link_node.h) */
LINK_NODE_PARTS(session_rules_parts, LINK_NODE_PART(active), LINK_NODE_PART(has_active));
