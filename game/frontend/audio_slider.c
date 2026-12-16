#include "game/frontend/audio_slider.h"

/* The key repeat is the system's (a Mac's default is 11 presses a second after a wait of 0.4 s; a pad's is its own), so the step is made from the time since the
 * last press and not from the count: the knob moves at a speed (pixels a tick) that starts slow, for the fine setting, and rises the longer the key is held. */
enum { FIRST_STEP = 2, SAME_RUN_TICKS = 60, MAX_GAP_TICKS = 12, RAMP_TICKS = 80, TOP_STEP = 40 };
enum { SLOW_MILLI = 500, FAST_MILLI = 4000 };   /* pixels a tick, a thousandth: 50 a second, then 400 a second (the track in under half a second) */

int audio_slider_key_step(AudioSliderRun *r, int dir, int32_t now)
{
    const int32_t gap = (int32_t)((uint32_t)now - (uint32_t)r->at);
    const int same = r->dir == dir && r->run >= 0 && gap >= 0 && gap <= SAME_RUN_TICKS;
    if (!same) r->run = 0, r->since = now;
    else r->run++;
    r->dir = dir, r->at = now;
    if (r->run < 2) return FIRST_STEP;   /* a tap, and the first repeat after the system's wait, are small */
    const int32_t held = (int32_t)((uint32_t)now - (uint32_t)r->since);
    const int32_t ramp = held < RAMP_TICKS ? held : RAMP_TICKS;
    const int32_t milli = SLOW_MILLI + (FAST_MILLI - SLOW_MILLI) * ramp / RAMP_TICKS;
    const int32_t seen = gap < MAX_GAP_TICKS ? gap : MAX_GAP_TICKS;   /* a late press does not leap */
    int step = (int)(seen * milli / 1000);
    if (step < FIRST_STEP) step = FIRST_STEP;
    return step < TOP_STEP ? step : TOP_STEP;
}

void audio_slider_release(AudioSliderRun *r) { r->dir = 0; }

int16_t audio_slider_volume(int pos)
{
    return pos == 1 ? 1 : (int16_t)(pos * AUDIO_SLIDER_TOP / AUDIO_SLIDER_TRACK);
}

int audio_slider_drag(int16_t *pos, int p, int16_t volume)
{
    if (p < 0) p = 0;
    if (p > AUDIO_SLIDER_TRACK) p = AUDIO_SLIDER_TRACK;
    int flags = 0;
    if (*pos != p) flags |= AUDIO_SLIDER_MOVED;
    *pos = (int16_t)p;
    if (audio_slider_volume(p) != volume) flags |= AUDIO_SLIDER_LOUDER;
    return flags;
}
