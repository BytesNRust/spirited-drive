/* The window at rest (editor/idle.c): drawn at the frame rate while something moves, and only every IDLE_BEAT seconds once nothing has for IDLE_AFTER seconds. */
#include "idle.h"
#include "test.h"

#include <stdlib.h>

int main(void)
{
    Idle s = { 0, 0, 0 };
    CHECK(idle_draw(&s, 10.0, 0, 0));   // the first turn is drawn
    CHECK(!idle_resting(&s, 10.0));
    int drawn = 0;
    for (int i = 1; i <= 100; i++) drawn += idle_draw(&s, 10.0 + i * 0.016, 0, 0);   // 1.6 s of frames with no event: inside IDLE_AFTER, every one drawn
    CHECK(drawn == 100);
    // at rest: from 12 s on, 10 s of turns every 16 ms are drawn only every IDLE_BEAT
    drawn = 0;
    for (int i = 0; i < 625; i++) drawn += idle_draw(&s, 12.0 + i * 0.016, 0, 0);
    CHECK(idle_resting(&s, 22.0));
    CHECK(drawn >= 19 && drawn <= 21);   // about 20 in 10 s, not 625
    // an event wakes it: drawn at once and for IDLE_AFTER more seconds
    CHECK(idle_draw(&s, 30.0, 1, 0));
    drawn = 0;
    for (int i = 1; i <= 100; i++) drawn += idle_draw(&s, 30.0 + i * 0.016, 0, 0);
    CHECK(drawn == 100 && !idle_resting(&s, 31.6));
    // a busy job (an animation, the test drive) keeps every frame drawn however long it lasts
    drawn = 0;
    for (int i = 0; i < 1000; i++) drawn += idle_draw(&s, 40.0 + i * 0.016, 0, 1);
    CHECK(drawn == 1000 && !idle_resting(&s, 55.0));
    // a headless run: a frame asked for (a picture taken, --shot or --model-shot, or work going on by the clock) and a run with no --steps are drawn; a run with --steps draws one frame in HEADLESS_DRAW_EVERY
    // (the steps read the layout, never the pixels), and every frame of it still waits its pause; the mouse sweep's (scan) undrawn frames wait none
    drawn = 0;
    int paused = 0;
    for (unsigned f = 0; f < 200; f++) {
        const int d = headless_drawn(0, 1, 0, f);
        drawn += d, paused += headless_paused(d, 0);
    }
    CHECK(drawn == 200 / HEADLESS_DRAW_EVERY && paused == 200);
    drawn = paused = 0;
    for (unsigned f = 0; f < 200; f++) {
        const int d = headless_drawn(0, 1, 0, f);
        drawn += d, paused += headless_paused(d, 1);
    }
    CHECK(drawn == 200 / HEADLESS_DRAW_EVERY && paused == drawn);
    drawn = 0;
    for (unsigned f = 0; f < 200; f++) drawn += headless_drawn(1, 1, 0, f) + headless_drawn(0, 0, 0, f);
    CHECK(drawn == 400);
    // a run nobody sees (the dummy video driver, no --shot or --model-shot): only the frames with work going on by the clock are drawn, with --steps or without
    drawn = 0;
    for (unsigned f = 0; f < 200; f++) drawn += headless_drawn(0, 1, 1, f) + headless_drawn(0, 0, 1, f);
    CHECK(drawn == 0);
    for (unsigned f = 0; f < 200; f++) drawn += headless_drawn(1, 1, 1, f) + headless_drawn(1, 0, 1, f);
    CHECK(drawn == 400);
    // what moves by itself is named in app_animating: the Model's Auto-rotate, the Slow wheels (not in a headless run, which fixes them), the police lights; only in a car
    App *a = calloc(1, sizeof *a);
    CHECK(a != NULL);
    if (a != NULL) {
        CHECK(!app_animating(a));
        a->kind = APP_KIND_CAR;
        CHECK(!app_animating(a));
        a->model_auto_rotate = 1;
        CHECK(app_animating(a));
        a->model_auto_rotate = 0, a->model_wheels = 1;
        CHECK(app_animating(a));
        a->model_wheels_fixed = 1;
        CHECK(!app_animating(a));
        a->model_wheels = 0, a->night.police = 1;
        CHECK(app_animating(a));
        a->kind = APP_KIND_TRACK;
        CHECK(!app_animating(a));
        free(a);
    }
    return TEST_REPORT();
}
