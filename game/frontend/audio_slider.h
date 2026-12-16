/* The audio screen's sliders (audio_menu.c): how far a held Left / Right moves a knob and what a drag changes. */
#ifndef TNFS_AUDIO_SLIDER_H
#define TNFS_AUDIO_SLIDER_H

#include <stdint.h>

enum {
    AUDIO_SLIDER_TRACK = 0xb8,   /* the knob's travel in pixels */
    AUDIO_SLIDER_TOP = 0x7f,     /* the volume at the end of it */
    AUDIO_SLIDER_MOVED = 1,      /* audio_slider_drag: the knob is somewhere else, so the screen is drawn again */
    AUDIO_SLIDER_LOUDER = 2      /* audio_slider_drag: ... and its volume is a new one, so the sound is told */
};

/* what a run of Left / Right presses has been doing */
typedef struct {
    int dir;        /* -1 or 1 */
    int run;        /* presses so far in the same direction, each within the repeat time of the one before */
    int32_t at;     /* the clock (100 Hz) of the last one */
    int32_t since;  /* the clock of the first one of the run */
} AudioSliderRun;

/* The pixels the knob moves for a press of `dir` (-1 or 1) at clock `now`: a tap moves it a little, and a key held (the system's repeat comes as
 * presses in quick succession) moves it at a speed that rises with the time held, whatever the repeat's rate: the whole travel takes about a second. */
int audio_slider_key_step(AudioSliderRun *r, int dir, int32_t now);

/* The key let go: the next press is a tap again, however soon it comes. */
void audio_slider_release(AudioSliderRun *r);

/* the volume a knob at `pos` gives; a knob at 1 gives 1, not 0 (the volume 0 is for the knob at 0 alone) */
int16_t audio_slider_volume(int pos);

/* A drag or a click that puts the knob at `p` (clamped to the track) when it is at `*pos` and its sound at `volume`: `*pos` set and the flags of what changed. */
int audio_slider_drag(int16_t *pos, int p, int16_t volume);

#endif
