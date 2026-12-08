/* The window at rest (owner's complaint 2026-11-23: 10-15 % CPU and fans on an Intel Mac with nothing happening; every frame was drawn and presented through Metal): the main loop asks
 * idle_draw each turn whether to draw and present. Drawing goes on at the frame rate while something moves: an event in the last IDLE_AFTER seconds, a job running, an animation. At
 * rest the window is drawn again only every IDLE_BEAT seconds (a result that arrived, a cursor that blinks), and the loop waits for an event instead of sleeping a frame. */
#ifndef TNFS_TRACK_EDITOR_IDLE_H
#define TNFS_TRACK_EDITOR_IDLE_H

#include "app.h"

#define IDLE_AFTER 2.0   /* seconds with no event and nothing moving before the window is at rest (a tooltip's delay and a click's reaction are inside it) */
#define IDLE_BEAT 0.5    /* at rest: the longest the picture stays undrawn */
#define IDLE_WAIT_MS 100 /* at rest: how long the loop waits for an event before it looks at the jobs again */

typedef struct {
    double last_event;   /* the clock of the last event or busy turn */
    double last_draw;    /* the clock of the last drawn frame */
    int started;
} Idle;

/* `now` in seconds; `events` 1 when this turn had an event; `busy` 1 when a job or an animation is going. 1 when this turn is to be drawn and presented. */
int idle_draw(Idle *s, double now, int events, int busy);
/* 1 when the window is at rest as of the last call to idle_draw: the loop then waits for an event (IDLE_WAIT_MS) instead of a frame's sleep */
int idle_resting(const Idle *s, double now);

/* A headless run (no display): drawing through the software renderer is nearly all a frame costs (90 % of it in a Studio test), and only a picture reads the pixels. A frame asked to be drawn
 * (`every`: a run that takes a picture, --shot or --model-shot, or work going on by the clock) and a run with no --steps (`stepping` 0) are drawn; a run with --steps draws one frame in
 * HEADLESS_DRAW_EVERY otherwise: its frames are laid out and its steps read the layout (where a widget is, what a tooltip says) as ever. A run nobody sees (`unseen`: the dummy video driver
 * and no picture) draws only the frames asked for: no pixel of the others is ever read. */
#define HEADLESS_DRAW_EVERY 20
int headless_drawn(int every, int stepping, int unseen, unsigned frame);
/* 1 when the frame waits its pause (main.c frame_pause): every drawn frame, and every frame of the steps, so what they count in frames lasts as long by the clock; not the undrawn frames of
 * the mouse sweep (`hover_only`: the scan step), which wait for nothing */
int headless_paused(int drawn, int hover_only);

/* 1 when something on screen moves by itself and so needs the frame rate with no event: the Model's Auto-rotate, the Slow wheels, the police lights of the Preview and the Model. Every
 * panel that draws from the clock (ImGui::GetTime, SDL_GetTicks, DeltaTime) must be named here: tests/editor_animated_panels.sh fails on one that is not. */
int app_animating(const App *a);

#endif
