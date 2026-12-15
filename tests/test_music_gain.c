/* The music's voice (the stream) is mixed with a make-up gain: the music files are mastered about 15 to 20 dB under the effects, so
 * at the top of the Music sliders it stayed quiet. A sample's voice keeps the original's gains. */
#include "tests/test.h"

#include "game/audio/sound_driver.h"

#include <string.h>

static SoundDriver driver;

/* the gains of a busy channel of `kind` after sound_set_volume(volume) */
static SoundGains gains_of(int kind, int volume)
{
    memset(&driver, 0, sizeof driver);
    sound_driver_wire(&driver);
    sound_channels_reset(&driver.channels);
    driver.channels.open = 1;
    SoundChannel *c = &driver.channels.channel[3];
    c->busy = 1, c->kind = (uint8_t)kind, c->sound_volume = 127, c->pan = 0x40;
    const int32_t h = sound_handle_alloc(&driver.channels, 3);
    CHECK(h >= 0);
    CHECK(sound_set_volume(&driver, h, volume) == 0);
    return driver.voice[3].gains;
}

static void test_stream_is_louder_than_sample(void)
{
    const SoundGains s = gains_of(SOUND_KIND_SAMPLE, 127), m = gains_of(SOUND_KIND_STREAM, 127);
    CHECK(s.left > 0 && s.right > 0);
    CHECK(m.left == 2 * s.left);
    CHECK(m.right == 2 * s.right);
}

static void test_stream_follows_volume(void)
{
    const SoundGains lo = gains_of(SOUND_KIND_STREAM, 40), hi = gains_of(SOUND_KIND_STREAM, 80);
    CHECK(hi.left > lo.left);
    CHECK(gains_of(SOUND_KIND_STREAM, 0).left == 0);
}

int main(void)
{
    test_stream_is_louder_than_sample();
    test_stream_follows_volume();
    return TEST_REPORT();
}
