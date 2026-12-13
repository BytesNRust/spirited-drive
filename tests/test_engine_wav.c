/* A car piece's engine loop: which WAVs are taken, and the samples as the mixer reads them (8-bit signed, zero bytes after the last frame). */
#include "formats/engine_wav.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

/* a WAV of `frames` frames, every sample byte `fill` as the game stores it */
static uint8_t *wav_of(uint32_t rate, int bits, int channels, size_t frames, uint8_t fill, size_t *len)
{
    const size_t bytes = frames * (size_t)bits / 8 * (size_t)channels;
    uint8_t *pcm = malloc(bytes ? bytes : 1), *file = NULL;
    memset(pcm, fill, bytes);
    const WavInfo info = { rate, bits, channels, frames };
    CHECK_EQ_INT(wav_write(pcm, &info, &file, len), WAV_OK);
    free(pcm);
    return file;
}

/* why engine_wav_read refuses such a WAV; NULL when it takes it */
static const char *why(uint32_t rate, size_t frames)
{
    size_t len = 0;
    uint8_t *file = wav_of(rate, 16, 1, frames, 0x11, &len), *pcm = NULL;
    WavInfo info;
    const char *reason = engine_wav_read(file, len, &info, &pcm);
    free(pcm);
    free(file);
    return reason;
}

static void test_samples(void)
{
    size_t len = 0;
    uint8_t *file = wav_of(22050, 8, 2, 2000, 0x85, &len), *pcm = NULL;
    WavInfo info;
    CHECK(engine_wav_read(file, len, &info, &pcm) == NULL);
    CHECK_EQ_INT(info.rate, 22050);
    CHECK_EQ_INT(info.channels, 2);
    CHECK_EQ_INT(info.bits, 8);
    CHECK_EQ_INT(info.frames, 2000);
    CHECK(pcm != NULL);
    if (pcm != NULL) {
        CHECK_EQ_INT(pcm[0], 0x85);
        CHECK_EQ_INT(pcm[3999], 0x85);
        for (int i = 0; i < ENGINE_WAV_PAD; i++) CHECK_EQ_INT(pcm[4000 + i], 0);
    }
    free(pcm);
    free(file);
}

static void test_limits(void)
{
    CHECK(why(8000, 400) == NULL);                 /* the shortest: a twentieth of a second */
    CHECK(why(8000, 399) != NULL);
    CHECK(why(16000, 0) != NULL);
    CHECK(why(8000, 80000) == NULL);               /* the longest: ten seconds */
    CHECK(why(8000, 80001) != NULL);
    CHECK(why(48000, 4800) == NULL);
    CHECK(why(48001, 4800) != NULL);
    CHECK(why(7999, 4800) != NULL);
    const uint8_t junk[16] = "not a wave file";
    uint8_t *pcm = NULL;
    WavInfo info;
    const char *reason = engine_wav_read(junk, sizeof junk, &info, &pcm);
    CHECK(reason != NULL && strcmp(reason, wav_result_str(WAV_ERR_FORMAT)) == 0);
    CHECK(pcm == NULL);
}

int main(void)
{
    test_samples();
    test_limits();
    return TEST_REPORT();
}
