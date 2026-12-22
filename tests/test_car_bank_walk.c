/* The walk over a car's banks (formats/car_bank_walk.h) reaches every texture: an imported or added car has more than the CD's cars
 * (Over Drivin's have over forty), and one past the list's end got no mask (no lights, no paint). */
#include "formats/car_bank_walk.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

enum { TEXTURES = 48, HEADER = 16, DIR = 8, ENTRY = 16, PALETTE = 768, TEXELS = 16, SHPI = HEADER + (TEXTURES + 1) * DIR + ENTRY + PALETTE + TEXTURES * (ENTRY + TEXELS), ROOT = 8 + 4 * 4 };

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

static uint8_t cfm[ROOT + SHPI];
static int seen, last_found;

static void hook(void *user, int level, const char name[4], int width, int height, RepaintTexture *tex)
{
    (void)user, (void)level, (void)width, (void)height, (void)tex;
    seen++;
    char want[8];
    snprintf(want, sizeof want, "J%03d", TEXTURES - 1);
    if (memcmp(name, want, 4) == 0) last_found = 1;
}

static int bank(void *user, const RepaintBank *b, const CarBankMeta *meta)
{
    (void)user, (void)meta;
    return b->texture_count;
}

int main(void)
{
    memcpy(cfm, "wwww", 4), put32(cfm + 4, 4), put32(cfm + 12, ROOT);   /* child 1: the high detail bank */
    uint8_t *const s = cfm + ROOT;
    memcpy(s, "SHPI", 4), put32(s + 4, SHPI), put32(s + 8, TEXTURES + 1), memcpy(s + 12, "LN32", 4);
    uint32_t at = HEADER + (TEXTURES + 1) * DIR;
    memcpy(s + HEADER, "!PAL", 4), put32(s + HEADER + 4, at);
    s[at] = 0x24, put16(s + at + 4, 256), put16(s + at + 6, 3);
    at += ENTRY + PALETTE;
    for (int i = 0; i < TEXTURES; i++, at += ENTRY + TEXELS) {
        char name[8];
        snprintf(name, sizeof name, "J%03d", i);
        memcpy(s + HEADER + (i + 1) * DIR, name, 4), put32(s + HEADER + (i + 1) * DIR + 4, at);
        s[at] = 0x7b, put16(s + at + 4, 4), put16(s + at + 6, 4);
    }
    const CarBankHooks hooks = { hook, bank };
    CHECK_EQ_INT(car_bank_walk(cfm, sizeof cfm, &hooks, NULL), TEXTURES);
    CHECK_EQ_INT(seen, TEXTURES);
    CHECK(last_found);
    return TEST_REPORT();
}
