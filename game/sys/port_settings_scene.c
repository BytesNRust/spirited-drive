/* The settings accessors for the scene: the screen, the weather and time, the fog and the lamps (port_settings.h; split from port_settings.c by responsibility). */
#include "formats/track_piece.h"
#include "game/sys/port_settings.h"
#include "game/platform/platform.h"
#include "game/race/session_rules.h"
#include "game/race/weather.h"
#include "game/sys/port_extras.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "game/viewer/screen_layout.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/sys/manager_start.h"
#include "game/sys/port_settings_private.h"

PlatformConfig port_platform_config(const char *title)
{
    const PortSettings s = port_settings_load();
    /* port: a launcher's big picture mode (RECOMPLAUNCHER_MODE=bigpicture) starts full screen, for this run only: the setting is not changed */
    const int fullscreen = s.fullscreen != 0 || big_picture_requested(getenv("RECOMPLAUNCHER_MODE"));
    return (PlatformConfig){ port_screen_width(s.format), SCREEN_HEIGHT, title, s.scale_integer, fullscreen, s.refresh_hz };
}

static int conditions_on, conditions_time, conditions_weather;

void port_conditions_force(int on, int light_time, int weather)
{
    conditions_on = on != 0, conditions_time = light_time, conditions_weather = weather;
}

int port_conditions_need_light(void)
{
    const SessionRules *host = session_rules_active();
    if (conditions_on) return conditions_time != LIGHT_TIME_DAY || conditions_weather != WEATHER_CLEAR;
    return host != NULL && (host->light_time != LIGHT_TIME_DAY || host->weather != WEATHER_CLEAR);
}

static int track_times, track_weathers;   /* the race's track's (track_piece.h bits), 0 none */

void port_track_conditions_set(int times, int weathers) { track_times = times, track_weathers = weathers; }

/* `light_time` when the track takes it, else the first it takes: day, dawn, dusk, night */
static int track_time_of(int light_time)
{
    static const int BIT[] = { TRACK_TIME_DAY, TRACK_TIME_DAWN, TRACK_TIME_DUSK, TRACK_TIME_NIGHT };   /* by LIGHT_TIME_* */
    if (track_times == 0 || !port_light_effects() || (track_times & BIT[light_time & 3]) != 0) return light_time;
    for (int t = 0; t < 4; t++)
        if ((track_times & BIT[t]) != 0) return t;
    return light_time;
}

static int track_weather_of(int weather)
{
    if (track_weathers == 0 || !port_light_effects() || (track_weathers & 1 << weather) != 0) return weather;
    for (int w = 0; w < WEATHER_COUNT; w++)
        if ((track_weathers & 1 << w) != 0) return w;
    return weather;
}

int port_weather(void)
{
    const char *v = getenv("TNFS_WEATHER");
    const int w = v != NULL ? weather_named(v) : -1;
    if (w >= 0) return w;
    if (conditions_on) return track_weather_of(conditions_weather);   /* port (replay conditions): a replay's own */
    const SessionRules *host = session_rules_active();   /* port (online): a link race runs the host's weather */
    if (host != NULL) return track_weather_of(host->weather);
    return port_weather_held() ? WEATHER_CLEAR : track_weather_of(port_settings_load().weather);   /* port: without the light effects every race is clear */
}

int port_render_scale(void)
{
    const char *v = getenv("TNFS_RENDER_SCALE");
    if (v != NULL && v[0] >= '1' && v[0] <= '3' && v[1] == '\0') return v[0] - '0';
    return port_settings_load().render_scale;
}

int port_light_time(void)
{
    const char *v = port_env_alias("TNFS_LIGHT_TIME", "TNFS_PSX_TIME");
    const int t = v != NULL ? port_settings_light_time_named(v) : -1;
    const SessionRules *host = session_rules_active();   /* port (online): the host's time of day */
    if (t >= 0) return t;
    if (conditions_on) return track_time_of(conditions_time);
    if (host != NULL) return track_time_of(host->light_time);
    return port_light_effects() ? track_time_of(port_settings_load().light_time) : LIGHT_TIME_DAY;   /* port: without the light effects a race is by day, and its replay says so */
}

int port_fog_sample(void)
{
    const char *v = getenv("TNFS_FOG_SAMPLE");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().fog_sample;
}

int port_fog_lift(void)
{
    const char *v = getenv("TNFS_FOG_LIFT");
    char *end;
    const long n = v != NULL ? strtol(v, &end, 10) : -1;
    return v != NULL && end != v && *end == '\0' && n >= 0 && n <= 100 ? (int)n : FOG_SAMPLE_LIFT_DEFAULT;
}

int port_two_sided_scenery(int automatic)
{
    const char *v = getenv("TNFS_TWO_SIDED");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return automatic != 0;
}

int port_portal_both(int automatic)
{
    const char *v = getenv("TNFS_PORTAL_BOTH");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    (void)automatic;   /* off whatever the track is seen from (a reversed circuit, the 360 camera, Mirror) until the portals' second faces are placed by hand (2026-11-25): only TNFS_PORTAL_BOTH=1 turns it on */
    return 0;
}

int port_close_boxes(int automatic)
{
    const char *v = getenv("TNFS_CLOSE_BOXES");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return automatic != 0;
}

int port_lamp_flares(void)
{
    if (!port_light_effects()) return 0;   /* the halo is the light effects' */
    const char *v = port_env_alias("TNFS_LAMP_FLARES", "TNFS_PSX_FLARES");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().lamp_flares;
}

int port_rally_gravel_shoulder(void)
{
    const char *v = getenv("TNFS_RALLY_GRAVEL_SHOULDER");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().rally_gravel_shoulder;
}

int port_close_houses(void)
{
    const char *v = getenv("TNFS_CLOSE_HOUSES");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().close_houses;
}

int port_brake_over_gas(void)
{
    const char *v = getenv("TNFS_BRAKE_OVER_GAS");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().brake_over_gas;
}

int port_rain_grip_active(void)
{
    return port_rain_grip() && weather_wet(port_weather());
}

int port_gauge_light(void)
{
    const char *v = getenv("TNFS_GAUGE_LIGHT");
    if (v != NULL && v[0] >= '0' && v[0] <= '5' && v[1] == '\0') return v[0] - '0';
    return port_settings_load().gauge_light;
}

int port_finish_gate_light(void)
{
    const char *v = getenv("TNFS_FINISH_GATE_LIGHT");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().finish_gate_light;
}

int port_rain_grip(void)
{
    const char *v = getenv("TNFS_RAIN_GRIP");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    const SessionRules *host = session_rules_active();   /* port (online): the host's grip rule */
    return host != NULL ? host->rain_grip : port_settings_load().rain_grip;
}

int port_rain_fx(void)
{
    const char *v = getenv("TNFS_RAIN_FX");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().rain_fx;
}

/* Perspective Correction on: the cone is drawn on Modern 3D's road (TNFS_MODERN_3D overrides the setting) */
static int perspective_on(void)
{
    const char *v = getenv("TNFS_MODERN_3D");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().perspective;
}

int port_headlight_cone(void)
{
    return port_light_effects() && perspective_on();   /* the cone needs perspective (Modern 3D): without it the node pool, as the exe's */
}

int port_reverse_rows(void)
{
    const char *v = getenv("TNFS_REVERSE_ROWS");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().reverse_rows;
}

int port_rain_lamps(void)
{
    const char *v = getenv("TNFS_RAIN_LAMPS");
    if (v != NULL && (v[0] == '0' || v[0] == '1') && v[1] == '\0') return v[0] - '0';
    return port_settings_load().rain_lamps;
}

int port_rally_dry_lamps(void)
{
    const char *v = getenv("TNFS_RALLY_DRY_LAMPS");
    if (v != NULL && v[0] >= '0' && v[0] <= '1' && v[1] == '\0') return v[0] - '0';
    return port_settings_load().rally_dry_lamps;
}

int port_traffic_halo(void)
{
    const char *v = getenv("TNFS_TRAFFIC_HALO");
    if (v != NULL && v[0] >= '0' && v[0] <= '1' && v[1] == '\0') return v[0] - '0';
    return port_settings_load().traffic_halo;
}

int port_rain_v2(void)
{
    const char *v = getenv("TNFS_RAIN_V2");
    if (v != NULL && v[0] >= '0' && v[0] <= '1' && v[1] == '\0') return v[0] - '0';
    return port_settings_load().rain_v2;
}
