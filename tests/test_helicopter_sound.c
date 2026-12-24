/* The helicopter's sound (helicopter_sound.h): the volume by the distance, the side it comes from, and the loop itself (data/sounds/helicopter.wav). */
#include "game/audio/thunder.h"
#include "game/race/helicopter_sound.h"
#include "test.h"

#include <stdlib.h>

static int volume(int right, int up, int ahead, int cockpit)
{
    return helicopter_sound_volume((int32_t[3]){ right * 32, up * 32, ahead * 32 }, cockpit);
}

static int pan(int right, int ahead)
{
    return helicopter_sound_pan((int32_t[3]){ right * 32, 0, ahead * 32 });
}

static void test_volume(void)
{
    CHECK_EQ_INT(volume(0, 0, 0, 0), 100);
    CHECK_EQ_INT(volume(0, 20, 30, 0), 100);
    CHECK(abs(volume(0, 0, 80, 0) - 50) <= 2);
    CHECK(abs(volume(0, 0, -80, 0) - 50) <= 2);
    CHECK_EQ_INT(volume(0, 0, 400, 0), 0);
    CHECK_EQ_INT(volume(30000, 0, 30000, 0), 0);
    int before = 100;
    for (int m = 0; m <= 400; m++) {
        const int now = volume(0, 0, m, 0);
        CHECK(now <= before && before - now <= 5);
        before = now;
    }
    CHECK_EQ_INT(volume(0, 20, 30, 1), 50);
}

static void test_pan(void)
{
    CHECK_EQ_INT(pan(0, 90), 0x40);
    CHECK_EQ_INT(pan(0, 0), 0x40);
    CHECK_EQ_INT(pan(0, -90), 0x40);
    CHECK(pan(60, 60) > 0x48 && pan(60, 60) < 0x7f);
    CHECK_EQ_INT(pan(60, 60) - 0x40, 0x40 - pan(-60, 60));
    CHECK(pan(90, 0) > pan(60, 60) && pan(90, 0) <= 0x70);
}

/* a 16-bit mono WAV at the mixer's rate whose end meets its start */
static void test_loop(void)
{
    FILE *const f = fopen(TNFS_SOURCE_DIR "/data/sounds/helicopter.wav", "rb");
    CHECK(f != NULL);
    if (f == NULL) return;
    static uint8_t bytes[1 << 20];
    const size_t size = fread(bytes, 1, sizeof bytes, f);
    fclose(f);
    Thunder t = { 0 };
    CHECK_EQ_INT(thunder_load(&t, bytes, size, 22050), 1);
    if (t.frames < 2) return;
    CHECK(t.frames >= 22050);
    int most = 0, loudest = 0;
    for (uint32_t i = 1; i < t.frames; i++) {
        const int step = abs(t.pcm[i] - t.pcm[i - 1]);
        if (step > most) most = step;
        if (abs(t.pcm[i]) > loudest) loudest = abs(t.pcm[i]);
    }
    CHECK(abs(t.pcm[0] - t.pcm[t.frames - 1]) <= most);
    CHECK(loudest > 6000 && loudest < 30000);
    thunder_free(&t);
}

int main(void)
{
    test_volume();
    test_pan();
    test_loop();
    return TEST_REPORT();
}
