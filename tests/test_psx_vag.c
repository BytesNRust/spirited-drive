/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The PlayStation's sound samples (core/formats/psx_vag.c) on bytes the test builds: the samples of a bank by name, and SPU ADPCM into PCM. */
#include "formats/psx_vag.h"
#include "od1_build.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static void lists_the_samples_of_a_bank(void)
{
    static uint8_t bank[1024];
    const char *const names[] = { "X_mid", "X_shf" };
    const int rates[] = { 44085, 22050 }, values[] = { 1, 2 };
    const size_t size = od1_build_vb(bank, names, rates, values, 3, 2);
    PsxVag list[4];
    CHECK_EQ_INT(psx_vag_list(bank, size, list, 4), 2);
    CHECK(strcmp(list[0].name, "X_mid") == 0);
    CHECK_EQ_INT(list[0].rate, 44085);
    CHECK(strcmp(list[1].name, "X_shf") == 0);
    CHECK_EQ_INT(list[1].rate, 22050);
    CHECK_EQ_INT(list[1].size, 5 * 16);
    CHECK_EQ_INT(psx_vag_list(bank, size - 8, list, 4), 1);   /* a sample that runs out is not one */
    CHECK_EQ_INT(psx_vag_list(bank, 20, list, 4), 0);
}

static void decodes_the_adpcm(void)
{
    uint8_t block[48] = { 0 };
    int16_t pcm[84];
    /* shift 0, filter 0: a nibble is its sign-extended value times 4096, low nibble first */
    block[2] = 0xF1;
    CHECK_EQ_INT(psx_vag_decode(block, 16, pcm, 84), 28);
    CHECK_EQ_INT(pcm[0], 4096);
    CHECK_EQ_INT(pcm[1], -4096);
    CHECK_EQ_INT(pcm[2], 0);
    /* shift 12: the value itself */
    block[0] = 0x0C;
    block[2] = 0x07;
    psx_vag_decode(block, 16, pcm, 84);
    CHECK_EQ_INT(pcm[0], 7);
    /* filter 1 (60/64 of the last sample) carries over to the next block */
    memset(block, 0, sizeof block);
    block[0] = 0x0C;
    block[15] = 0x70;   /* the last sample is 7 */
    block[16] = 0x1C;
    CHECK_EQ_INT(psx_vag_decode(block, 32, pcm, 84), 56);
    CHECK_EQ_INT(pcm[27], 7);
    CHECK_EQ_INT(pcm[28], 7);   /* (7 * 60 + 32) / 64, to the nearest */
    /* the mute block ends the sample and is not part of it */
    memset(block, 0, sizeof block);
    block[16 + 1] = 7;
    CHECK_EQ_INT(psx_vag_decode(block, 48, pcm, 84), 28);
    /* no room: only whole blocks */
    CHECK_EQ_INT(psx_vag_decode(block, 16, pcm, 27), 0);
}

/* the biggest step between two samples of a loop, the one from its end back to its start included */
static int biggest_step(const int16_t *pcm, size_t n)
{
    int most = 0;
    for (size_t i = 0; i < n; i++) {
        const int step = abs(pcm[(i + 1) % n] - pcm[i]);
        most = step > most ? step : most;
    }
    return most;
}

static void closes_a_loop_without_a_step(void)
{
    static int16_t pcm[8000];
    for (int i = 0; i < 8000; i++) pcm[i] = (int16_t)(i * 3);   /* a ramp: back to its start is a step of 23997 */
    const size_t n = psx_vag_loop(pcm, 8000);
    CHECK(n <= 8000 - PSX_VAG_FADE);
    CHECK(biggest_step(pcm, n) < 40);
    CHECK_EQ_INT(pcm[0], PSX_VAG_FADE * 3);   /* what is outside the fade is as it was */
    CHECK_EQ_INT(pcm[n - PSX_VAG_FADE - 1], (int)(n - 1) * 3);
    int16_t few[8] = { 0, 1, 2, 3, 4, 5, 6, 800 };
    CHECK(psx_vag_loop(few, 8) <= 6);   /* a short one fades a quarter of it */
}

/* an engine's loop is seldom a whole number of its turns: the fade must not set one end against the other, or the sound drops at every turn of the loop */
static void fades_in_step(void)
{
    static int16_t pcm[8000];
    for (int i = 0; i < 8000; i++) pcm[i] = (int16_t)(((i % 300) < 150 ? (i % 300) - 75 : 225 - (i % 300)) * 100);   /* a triangle wave, 26.7 turns of it */
    const size_t n = psx_vag_loop(pcm, 8000);
    CHECK(n > 8000 - PSX_VAG_FADE - 1024 - 1 && n <= 8000 - PSX_VAG_FADE);
    double all = 0, end = 0;
    for (size_t i = 0; i < n; i++) all += (double)pcm[i] * pcm[i];
    for (size_t i = n - PSX_VAG_FADE; i < n; i++) end += (double)pcm[i] * pcm[i];
    CHECK(end / PSX_VAG_FADE > 0.9 * all / (double)n);
    CHECK(biggest_step(pcm, n) <= 110);
}

int main(void)
{
    lists_the_samples_of_a_bank();
    decodes_the_adpcm();
    closes_a_loop_without_a_step();
    fades_in_step();
    return TEST_REPORT();
}
