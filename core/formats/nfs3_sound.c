/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bank: "BNKl", u16 version, u16 patches; from byte 20 one u32 per patch, the offset of its header from that u32 (0 none). A header
 * is "PT\0\0" and tags: a number, a length, the value big-endian; 0xFD opens a sound's own tags and takes no value, as 0xFE (the next
 * layer) and 0xFF (the end). */
#include "formats/nfs3_sound.h"
#include "formats/wav.h"

#include <string.h>

enum {
    BNK_VERSION = 4, TABLE_AT = 20,
    TAG_CHANNELS = 0x82, TAG_CODEC = 0x83, TAG_RATE = 0x84, TAG_FRAMES = 0x85, TAG_LOOP_FROM = 0x86, TAG_LOOP_TO = 0x87, TAG_DATA = 0x88,
    TAG_SUB = 0xfd, TAG_NEXT = 0xfe, TAG_END = 0xff,
    RATE_PLAIN = 22050, RATE_MOST = 48000
};

static uint32_t u16le(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static uint32_t u32le(const uint8_t *p) { return u16le(p) | u16le(p + 2) << 16; }

typedef struct {
    uint32_t channels, codec, rate, frames, from, to, data;
} Sound;

/* the first layer's tags from `at` */
static int tags_read(const uint8_t *b, size_t len, size_t at, Sound *s)
{
    while (at < len) {
        const int tag = b[at++];
        if (tag == TAG_END || tag == TAG_NEXT) return 1;
        if (tag == TAG_SUB) continue;
        if (at >= len || b[at] > len - at - 1) return 0;
        const size_t n = b[at++];
        uint32_t v = 0;
        for (size_t i = 0; i < n; i++) v = v << 8 | b[at++];
        if (tag == TAG_CHANNELS) s->channels = v;
        else if (tag == TAG_CODEC) s->codec = v;
        else if (tag == TAG_RATE) s->rate = v;
        else if (tag == TAG_FRAMES) s->frames = v;
        else if (tag == TAG_LOOP_FROM) s->from = v;
        else if (tag == TAG_LOOP_TO) s->to = v;
        else if (tag == TAG_DATA) s->data = v;
    }
    return 0;
}

const char *nfs3_sound_wav(const uint8_t *bnk, size_t len, int patch, uint8_t **wav, size_t *wav_len)
{
    *wav = NULL, *wav_len = 0;
    if (len < TABLE_AT || memcmp(bnk, "BNKl", 4) != 0 || u16le(bnk + 4) != BNK_VERSION) return "not a BNKl bank of version 4";
    if (patch < 0 || (uint32_t)patch >= u16le(bnk + 6)) return NULL;
    const size_t entry = TABLE_AT + 4 * (size_t)patch;
    if (entry + 4 > len) return "the bank is cut short";
    const uint32_t offset = u32le(bnk + entry);
    if (offset == 0) return NULL;
    if (offset > len - entry || len - entry - offset < 4 || memcmp(bnk + entry + offset, "PT\0\0", 4) != 0) return "no sound header where the bank says";

    Sound s = { .channels = 1, .rate = RATE_PLAIN };
    if (!tags_read(bnk, len, entry + offset + 4, &s)) return "a sound's header is cut short";
    if (s.codec != 0) return "the sound is compressed";
    if (s.channels < 1 || s.channels > 2 || s.rate == 0 || s.rate > RATE_MOST || s.frames == 0) return "the sound's header makes no sense";
    const size_t frame = 2 * (size_t)s.channels;
    if (s.data > len || s.frames > (len - s.data) / frame) return "the sound's samples are cut short";
    uint32_t from = 0, count = s.frames;
    if (s.to > s.from && s.to < s.frames) from = s.from, count = s.to - s.from + 1;

    const WavInfo info = { .rate = s.rate, .bits = 16, .channels = (int)s.channels, .frames = count };
    return wav_write(bnk + s.data + from * frame, &info, wav, wav_len) == WAV_OK ? NULL : "out of memory";
}
