#include "game/frontend/audio_slider.h"

enum { FIRST_STEP = 2, MORE_EVERY = 3, TOP_STEP = 12, REPEAT_TICKS = 25 };

int audio_slider_key_step(AudioSliderRun *r, int dir, int32_t now)
{
    const int32_t gap = (int32_t)((uint32_t)now - (uint32_t)r->at);
    r->run = r->dir == dir && r->run >= 0 && gap >= 0 && gap <= REPEAT_TICKS ? r->run + 1 : 0;
    r->dir = dir, r->at = now;
    const int step = FIRST_STEP + r->run / MORE_EVERY;
    return step < TOP_STEP ? step : TOP_STEP;
}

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
