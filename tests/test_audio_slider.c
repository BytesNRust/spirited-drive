#include "game/frontend/audio_slider.h"
#include "test.h"

/* The ticks (100 Hz) a held key takes to cross the track: the first press, the system's wait of `delay` ticks, then a repeat every `gap` ticks */
static int ticks_to_cross(int delay, int gap)
{
    AudioSliderRun r = { 0, 0, 0, 0 };
    int pos = audio_slider_key_step(&r, 1, 1000), now = 1000 + delay;
    while (pos < AUDIO_SLIDER_TRACK && now < 1000 + 5000) {
        pos += audio_slider_key_step(&r, 1, now);
        now += gap;
    }
    return now - gap - 1000;
}

static void test_a_tap_is_small_and_a_held_key_crosses_in_about_a_second_at_any_repeat_rate(void)
{
    AudioSliderRun r = { 0, 0, 0, 0 };
    CHECK_EQ_INT(audio_slider_key_step(&r, 1, 1000), 2);
    CHECK_EQ_INT(audio_slider_key_step(&r, 1, 1200), 2);   /* a press 2 s on is a new tap, not a repeat */
    /* a Mac's default (a wait of 0.4 s, then 11 a second), a PC's (0.5 s, 30 a second), a slow pad's (0.4 s, 5 a second) */
    CHECK(ticks_to_cross(40, 9) <= 130);
    CHECK(ticks_to_cross(50, 3) <= 130);
    CHECK(ticks_to_cross(40, 20) <= 150);
    CHECK(ticks_to_cross(40, 9) >= 60);   /* and not in a blink: the volume can still be set by ear */
    CHECK(ticks_to_cross(50, 3) >= 60);
}

static void test_the_step_starts_again_on_a_pause_or_the_other_way(void)
{
    AudioSliderRun r = { 0, 0, 0, 0 };
    int last = 0;
    for (int i = 0; i < 40; ++i) last = audio_slider_key_step(&r, 1, 1000 + 3 * i);
    CHECK(last > 2);
    CHECK_EQ_INT(audio_slider_key_step(&r, -1, 1000 + 3 * 40), 2);     /* the other way */
    for (int i = 0; i < 40; ++i) last = audio_slider_key_step(&r, -1, 2000 + 3 * i);
    CHECK(last > 2);
    CHECK_EQ_INT(audio_slider_key_step(&r, -1, 2000 + 3 * 40 + 100), 2);   /* a pause */
    for (int i = 0; i < 400; ++i) last = audio_slider_key_step(&r, -1, 3000 + 3 * i);
    CHECK(last <= 40);                                                   /* never more than a fifth of the track a press */
}

static void test_a_late_repeat_does_not_leap(void)
{
    AudioSliderRun r = { 0, 0, 0, 0 };
    for (int i = 0; i < 30; ++i) audio_slider_key_step(&r, 1, 1000 + 3 * i);
    CHECK(audio_slider_key_step(&r, 1, 1000 + 3 * 30 + 50) <= 40);   /* half a second with no press, still the same hold */
}

static void test_a_drag_moves_the_knob_at_every_pixel(void)
{
    /* 184 pixels for 127 volumes: some neighbouring pixels have the volume of the one before, and the knob must follow them all */
    int16_t pos = 0, volume = audio_slider_volume(0);
    int same_volume = 0;
    for (int p = 1; p <= AUDIO_SLIDER_TRACK; ++p) {
        const int flags = audio_slider_drag(&pos, p, volume);
        CHECK(flags & AUDIO_SLIDER_MOVED);
        CHECK_EQ_INT(pos, p);
        if (!(flags & AUDIO_SLIDER_LOUDER)) ++same_volume;
        volume = audio_slider_volume(p);
    }
    CHECK(same_volume > 40);
    CHECK_EQ_INT(audio_slider_drag(&pos, AUDIO_SLIDER_TRACK, volume), 0);   /* nowhere new, nothing changes */
    CHECK_EQ_INT(audio_slider_drag(&pos, 500, volume), 0);                  /* past the end is the end */
    CHECK_EQ_INT(pos, AUDIO_SLIDER_TRACK);
    CHECK(audio_slider_drag(&pos, -9, volume) & AUDIO_SLIDER_MOVED);
    CHECK_EQ_INT(pos, 0);
}

static void test_the_volume_of_a_knob(void)
{
    CHECK_EQ_INT(audio_slider_volume(0), 0);
    CHECK_EQ_INT(audio_slider_volume(1), 1);
    CHECK_EQ_INT(audio_slider_volume(AUDIO_SLIDER_TRACK), AUDIO_SLIDER_TOP);
}

int main(void)
{
    test_a_tap_is_small_and_a_held_key_crosses_in_about_a_second_at_any_repeat_rate();
    test_the_step_starts_again_on_a_pause_or_the_other_way();
    test_a_late_repeat_does_not_leap();
    test_a_drag_moves_the_knob_at_every_pixel();
    test_the_volume_of_a_knob();
    return TEST_REPORT();
}
