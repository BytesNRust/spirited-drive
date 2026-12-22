/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/psx_vag.h"

#include <string.h>

enum { HEADER = 48, BLOCK = 16, SAMPLES = 28, MUTE_FLAGS = 7, FILTERS = 5 };

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

int psx_vag_list(const uint8_t *bank, size_t size, PsxVag *out, int cap)
{
    int n = 0;
    for (size_t at = 0; n < cap && at + HEADER <= size; at++) {
        if (memcmp(bank + at, "VAGp", 4) != 0) continue;
        const uint32_t bytes = be32(bank + at + 12);
        if (bytes > size - at - HEADER) continue;
        PsxVag *v = &out[n++];
        memset(v, 0, sizeof *v);
        memcpy(v->name, bank + at + 32, PSX_VAG_NAME - 1);
        v->rate = (int)be32(bank + at + 16);
        v->data = bank + at + HEADER;
        v->size = bytes;
        at += HEADER + (size_t)bytes - 1;
    }
    return n;
}

size_t psx_vag_decode(const uint8_t *data, size_t size, int16_t *pcm, size_t cap)
{
    static const int K0[FILTERS] = { 0, 60, 115, 98, 122 }, K1[FILTERS] = { 0, 0, -52, -55, -60 };
    int last = 0, before = 0;
    size_t n = 0;
    for (size_t at = 0; at + BLOCK <= size && n + SAMPLES <= cap; at += BLOCK) {
        const uint8_t *b = data + at;
        if (b[1] == MUTE_FLAGS) break;
        const int shift = b[0] & 15, filter = (b[0] >> 4) < FILTERS ? b[0] >> 4 : 0;
        for (int i = 0; i < SAMPLES; i++) {
            const int nibble = (b[2 + i / 2] >> (4 * (i & 1))) & 15;
            int s = (((nibble < 8 ? nibble : nibble - 16) * 4096) >> shift) + (last * K0[filter] + before * K1[filter] + 32) / 64;
            s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
            pcm[n++] = (int16_t)s;
            before = last;
            last = s;
        }
    }
    return n;
}
