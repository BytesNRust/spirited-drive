/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's highlight sound: read from a bank made here (no CD), played when the highlight moves to another item. */
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "launcher/highlight_sound.h"
#include "test.h"

enum { HEADER_AT = 512, DATA_AT = 512 + 72, FRAMES = 8, SIZE = DATA_AT + FRAMES * 2 };

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static void bank(uint8_t *f, int slot)
{
    memset(f, 0, SIZE);
    put32(f + 4 * slot, HEADER_AT);
    uint8_t *h = f + HEADER_AT;
    put32(h + 4, HEADER_AT + 0x28);
    memcpy(h + 0x28, "EACS", 4);
    put32(h + 0x2c, 16000);
    h[0x30] = 2, h[0x31] = 1;
    put32(h + 0x3c, FRAMES);
    put32(h + 0x40, DATA_AT);
    for (int i = 0; i < FRAMES * 2; i++) f[DATA_AT + i] = (uint8_t)i;
}

static void test_the_sound_is_slot_47(void)
{
    uint8_t f[SIZE];
    HighlightPcm pcm;
    bank(f, HIGHLIGHT_SOUND_SLOT);
    CHECK(highlight_sound_pcm(f, SIZE, &pcm));
    CHECK_EQ_INT(pcm.rate, 16000);
    CHECK_EQ_INT(pcm.bits, 16);
    CHECK_EQ_INT(pcm.channels, 1);
    CHECK_EQ_INT((int)pcm.bytes, FRAMES * 2);
    CHECK(pcm.data == f + DATA_AT);
    bank(f, HIGHLIGHT_SOUND_SLOT + 1);
    CHECK(!highlight_sound_pcm(f, SIZE, &pcm));
    CHECK(!highlight_sound_pcm(f, 100, &pcm));
}

static int frame(const char *one, const char *two)
{
    if (one != NULL) highlight_sound_lit(one);
    if (two != NULL) highlight_sound_lit(two);
    return highlight_sound_frame();
}

static void test_only_a_move_sounds(const char *dir)
{
    char path[512];
    uint8_t f[SIZE];
    bank(f, HIGHLIGHT_SOUND_SLOT);
    snprintf(path, sizeof path, "%s/SIMDATA/SOUNDBNK", dir);
    CHECK(SDL_CreateDirectory(path));
    snprintf(path, sizeof path, "%s/SIMDATA/SOUNDBNK/FRONT_MW.BNK", dir);
    CHECK(SDL_SaveFile(path, f, SIZE));
    CHECK(highlight_sound_open(dir));
    CHECK(!frame("play", NULL));          /* what has the highlight when the window opens */
    for (int i = 0; i < 5; i++) CHECK(!frame("play", NULL));
    CHECK(!frame("edition", NULL));       /* lit for one frame only, on the way elsewhere: no sound of its own */
    CHECK(!frame("setup", NULL));
    CHECK(frame("setup", NULL));          /* it stayed: the move sounds, once */
    CHECK(!frame("setup", NULL));
    CHECK(!frame("setup", "play"));
    CHECK(frame("setup", "play"));        /* the pointer on one, the focus on another: the new one sounds */
    CHECK(!frame("setup", NULL));
    CHECK(!frame(NULL, NULL));            /* the pointer left everything */
    CHECK(!frame(NULL, NULL));
    CHECK(!frame("setup", NULL));
    CHECK(frame("setup", NULL));          /* and came back */
    highlight_sound_close();
    CHECK(!frame("play", NULL));
}

static void test_no_cd_is_silent(void)
{
    CHECK(!highlight_sound_open("no-such-folder"));
    for (int i = 0; i < 6; i++) CHECK(!frame("play", NULL));
    CHECK(!frame("setup", NULL));
    CHECK(!highlight_sound_open(""));
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    test_the_sound_is_slot_47();
    test_only_a_move_sounds(argc == 2 ? argv[1] : ".");
    test_no_cd_is_silent();
    SDL_Quit();
    return TEST_REPORT();
}
