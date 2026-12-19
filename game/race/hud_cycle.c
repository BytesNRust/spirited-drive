/* The HUD cycle of Restomod '26's F7 (hud_cycle.h). */
#include "game/race/hud_cycle.h"

static int valid(int step) { return step >= 0 && step < HUD_CYCLE_STEPS; }

int hud_cycle_next(int step) { return valid(step) ? (step + 1) % HUD_CYCLE_STEPS : 1; }
int hud_cycle_map_off(int step) { return valid(step) && step >= 1; }
int hud_cycle_tach_off(int step) { return valid(step) && step >= 2; }
int hud_cycle_top_off(int step) { return valid(step) && step >= 3; }
int hud_tach_hidden(int setting, int step, int flip) { return (setting != 0 || hud_cycle_tach_off(step)) != (flip != 0); }
int hud_map_shown(int step, int map_start, int flip) { return ((hud_cycle_map_off(step) ? 0 : map_start != 0) != (flip != 0)); }
