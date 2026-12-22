/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The PlayStation's sound samples (core/formats/psx_vag.c) on bytes the test builds: the samples of a bank by name, and SPU ADPCM into PCM. */
#include "formats/psx_vag.h"
#include "od1_build.h"
#include "test.h"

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

int main(void)
{
    lists_the_samples_of_a_bank();
    decodes_the_adpcm();
    return TEST_REPORT();
}
