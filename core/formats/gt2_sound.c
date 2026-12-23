/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/gt2_sound.h"

#include <string.h>

enum { HEADER_AT = 0x08, DATA_AT = 0x10, ZONES_AT = 0x18, TABLE = 0x30, ZONE = 16 };
enum { RPM = 0, PITCH = 8, OFFSET = 12 };
enum { RATE_MIN = 8000, RATE_MAX = 48000 };   /* the game's WAV limits */

static uint32_t u16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return u16(p) | u16(p + 2) << 16; }

int gt2_sound_loop(const uint8_t *es, size_t len, Gt2Loop *out)
{
    if (len < TABLE || memcmp(es, "ENGN", 4) != 0) return 0;
    const uint32_t header = u32(es + HEADER_AT), data = u32(es + DATA_AT), zones = u32(es + ZONES_AT);
    if (zones < 1 || zones > GT2_SOUND_ZONES || header < TABLE + ZONE * zones || header > len || data > len - header) return 0;
    int best = 0, best_gap = -1;
    for (uint32_t k = 0; k < zones; k++) {
        const int gap = (int)u16(es + TABLE + ZONE * k + RPM) - GT2_SOUND_MID_RPM;
        const int far = gap < 0 ? -gap : gap;
        if (best_gap < 0 || far < best_gap) best = (int)k, best_gap = far;
    }
    const uint8_t *z = es + TABLE + ZONE * best;
    const uint32_t at = u32(z + OFFSET), rate = 44100u * u16(z + PITCH) / 4096u;
    if (at >= data || rate < RATE_MIN || rate > RATE_MAX) return 0;
    uint32_t end = data;   /* a loop runs up to the next one in the data */
    for (uint32_t k = 0; k < zones; k++) {
        const uint32_t other = u32(es + TABLE + ZONE * k + OFFSET);
        if (other > at && other < end) end = other;
    }
    out->rpm = (int)u16(z + RPM);
    out->rate = (int)rate;
    out->data = es + header + at;
    out->size = (end - at) & ~(size_t)15;
    return out->size > 0 ? (int)zones : 0;
}
