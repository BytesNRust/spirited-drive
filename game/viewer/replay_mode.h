#pragma once
/* port (replay mode): a replay plays in the mode it was recorded in (race_replay_play_mode), forced in memory over the player's own for its
 * length (port_mode_force): port.cfg is not written, and the window takes that mode's shape and the player's own back. */
#include "game/race/race_replay_image.h"

/* before the replay's race loads. `windowed`: the menus' window is up and is reshaped (alone, the race opens its own) */
void replay_mode_begin(const ReplayConditions *c, int snow, int windowed);
/* after the replay's race; nothing when replay_mode_begin forced nothing */
void replay_mode_end(void);
