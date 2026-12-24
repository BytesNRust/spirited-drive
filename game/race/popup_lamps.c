#include "game/race/popup_lamps.h"

#include "game/race/tick_rate.h"

enum { UP = 0x10000, TRAVEL_TICKS = RACE_TICKS_A_SECOND / 2, HOLD_TICKS = 5 * RACE_TICKS_A_SECOND, TICK_STEP = (UP + TRAVEL_TICKS - 1) / TRAVEL_TICKS };

int32_t popup_step(Popup *p, int lit, int32_t tick)
{
    if (!p->stepped || tick < p->tick) *p = (Popup){ .weight = lit ? UP : 0, .stepped = 1, .tick = tick };
    if (lit) p->hold_until = tick + HOLD_TICKS;
    const int32_t elapsed = tick - p->tick < TRAVEL_TICKS ? tick - p->tick : TRAVEL_TICKS;
    p->weight += (lit || tick < p->hold_until ? TICK_STEP : -TICK_STEP) * elapsed;
    p->weight = p->weight < 0 ? 0 : p->weight > UP ? UP : p->weight;
    p->tick = tick;
    return p->weight;
}
