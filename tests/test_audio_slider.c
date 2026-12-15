#include "game/frontend/audio_slider.h"
#include "test.h"

/* the pixels a held key moves the knob over, one press every `gap` ticks, until it has crossed the track or `max` presses */
static int presses_to_cross(int gap, int max)
{
    AudioSliderRun r = { 0, 0, 0 };
    int pos = 0, now = 1000, n = 0;
    while (pos < AUDIO_SLIDER_TRACK && n < max) {
        pos += audio_slider_key_step(&r, 1, now);
        now += gap, n++;
    }
    return n;
}

static void test_a_tap_is_small_and_a_held_key_crosses_in_about_a_second(void)
{
    AudioSliderRun r = { 0, 0, 0 };
    CHECK_EQ_INT(audio_slider_key_step(&r, 1, 1000), 2);
    CHECK_EQ_INT(audio_slider_key_step(&r, 1, 1200), 2);   /* a press 2 s on is a new tap, not a repeat */
    CHECK(presses_to_cross(3, 1000) <= 40);                /* the system's repeat, 30 a second: the track in about a second */
    CHECK(presses_to_cross(3, 1000) >= 20);                /* and not in a blink: the volume can still be set by ear */
    CHECK(presses_to_cross(10, 1000) <= 60);               /* a slower repeat, 10 a second */
}

static void test_the_step_starts_again_on_a_pause_or_the_other_way(void)
{
    AudioSliderRun r = { 0, 0, 0 };
    int last = 0;
    for (int i = 0; i < 20; ++i) last = audio_slider_key_step(&r, 1, 1000 + 3 * i);
    CHECK(last > 2);
    CHECK_EQ_INT(audio_slider_key_step(&r, -1, 1000 + 3 * 20), 2);     /* the other way */
    for (int i = 0; i < 20; ++i) last = audio_slider_key_step(&r, -1, 2000 + 3 * i);
    CHECK(last > 2);
    CHECK_EQ_INT(audio_slider_key_step(&r, -1, 2000 + 3 * 20 + 60), 2);   /* a pause */
    for (int i = 0; i < 200; ++i) last = audio_slider_key_step(&r, -1, 3000 + 3 * i);
    CHECK(last <= 12);                                                   /* never more than a tenth of the track a press */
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
    test_a_tap_is_small_and_a_held_key_crosses_in_about_a_second();
    test_the_step_starts_again_on_a_pause_or_the_other_way();
    test_a_drag_moves_the_knob_at_every_pixel();
    test_the_volume_of_a_knob();
    return TEST_REPORT();
}
