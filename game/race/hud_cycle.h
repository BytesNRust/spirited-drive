/* port (Restomod '26 only): F7 steps the HUD through four states, one press each, then round to the first: 0 everything shown (the default),
 * 1 the map hidden, 2 the map and the rev counter hidden, 3 a clean screen: the map, the rev counter and the top row hidden. Stock '96 and Restored '96
 * keep the exe's F7 (hud_keys.c). The map is the dash box's (hud_keys' use_parts, M's), the rev counter the chase views' gauge at the bottom left, which goes
 * together with the police radar, in the same step (in the dash and bumper views the rev counter is the car's own dial and stays, and so does the radar), the top row the bar of times, speed, gear and km / lap (the start lights stay: they are the
 * signal). M keeps its own toggle of the map in steps 0 to 2; in step 3 it does nothing, the screen stays clean. */
#ifndef TNFS_HUD_CYCLE_H
#define TNFS_HUD_CYCLE_H

enum { HUD_CYCLE_STEPS = 4 };

/* the step after `step` (any value taken as 0) */
int hud_cycle_next(int step);
/* 1 when `step` has the map hidden / the rev counter hidden / the top row hidden / M ignored */
int hud_cycle_map_off(int step);
int hud_cycle_tach_off(int step);
int hud_cycle_top_off(int step);
int hud_cycle_m_acts(int step);
/* #417: the outside views' rev counter left out, by the "Rev counter" row (`setting`) or F7's step; the police radar follows the step alone (hud_cycle_tach_off).
 * T (`flip`) turns that round: a shown rev counter is hidden, a hidden one shown */
int hud_tach_hidden(int setting, int step, int flip);

#endif
