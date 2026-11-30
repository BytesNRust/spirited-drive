/* port (replay mode): replay_mode.h */
#include "game/viewer/replay_mode.h"

#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"
#include "platform/platform.h"

static int forcing, reshaping;

static void window_follows(const PortSettings *was)
{
    const PortSettings now = port_settings_load();
    if (was->format == now.format && was->refresh_hz == now.refresh_hz && was->scale_integer == now.scale_integer && was->fullscreen == now.fullscreen) return;
    const PlatformConfig config = port_platform_config(NULL);
    if (!platform_reconfigure(&config)) port_log("replay: the window keeps its old settings\n");
}

void replay_mode_begin(const ReplayConditions *c, int snow, int windowed)
{
    const int current = port_settings_profile(), mode = race_replay_play_mode(c, snow, current);
    forcing = mode != current;
    reshaping = forcing && windowed;
    if (!forcing) return;
    const PortSettings was = port_settings_load();
    port_mode_force(mode, "a replay");
    if (reshaping) window_follows(&was);
}

void replay_mode_end(void)
{
    if (!forcing) return;
    const PortSettings was = port_settings_load();
    port_mode_force_end();
    if (reshaping) window_follows(&was);
    forcing = reshaping = 0;
}
