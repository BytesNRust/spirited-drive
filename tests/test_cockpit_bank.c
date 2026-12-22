/* A car piece's own cockpit bank (formats/cockpit_bank.h): what the race's dashboard load needs of it (cockpit_load), on banks made up here. */
#include "formats/cockpit_bank.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { DASH_W = 640, DASH_H = 480, HEAD = 16, DIR = 8, ENTRY = 16, BITMAP = 0x7b, PALETTE = 0x22, POINTS = 0x7c, SHAPES = 24 };

typedef struct {
    const char *name;
    int w, h, points;   /* points: a 0x7c record of that many after the bitmap; 0 none */
} Shape;

static const Shape GOOD[] = {
    { "!pal", 256, 1, 0 }, { "dash", DASH_W, DASH_H, 10 }, { "tach", 4, 4, 8 }, { "sped", 4, 4, 16 }, { "gate", 4, 4, 9 }, { "gbak", 4, 4, 0 },
    { "smlt", 4, 4, 0 }, { "smdk", 4, 4, 0 }, { "bglt", 4, 4, 0 }, { "bgdk", 4, 4, 0 }, { "wstr", 4, 4, 0 }
};
static const char *const DIGITS[] = { "num0", "num1", "num2", "num3", "num4", "num5", "num6", "num7", "num8", "num9", "numb" };

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }

static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static size_t pixels(const Shape *s) { return strcmp(s->name, "!pal") == 0 ? 768 : (size_t)s->w * (size_t)s->h; }

/* the bank of `n` shapes; the caller frees it */
static uint8_t *build(const Shape *s, int n, size_t *size)
{
    size_t at = HEAD + DIR * (size_t)n, total = at;
    for (int i = 0; i < n; i++) total += ENTRY + pixels(&s[i]) + (s[i].points ? 8 + 8 * (size_t)s[i].points : 0);
    uint8_t *b = calloc(1, total);
    memcpy(b, "SHPI", 4), put32(b + 4, (uint32_t)total), put32(b + 8, (uint32_t)n), memcpy(b + 12, "GIMX", 4);
    for (int i = 0; i < n; i++) {
        const int pal = strcmp(s[i].name, "!pal") == 0;
        memcpy(b + HEAD + DIR * i, s[i].name, 4), put32(b + HEAD + DIR * i + 4, (uint32_t)at);
        uint8_t *e = b + at;
        const size_t block = ENTRY + pixels(&s[i]);
        put32(e, (uint32_t)(pal ? PALETTE : BITMAP) | (s[i].points ? (uint32_t)block << 8 : 0));
        e[4] = (uint8_t)s[i].w, e[5] = (uint8_t)(s[i].w >> 8), e[6] = (uint8_t)s[i].h, e[7] = (uint8_t)(s[i].h >> 8);
        at += block;
        if (s[i].points) {
            put32(b + at, POINTS), b[at + 4] = (uint8_t)s[i].points;
            at += 8 + 8 * (size_t)s[i].points;
        }
    }
    *size = total;
    return b;
}

/* the good bank with `name` changed by `edit` (NULL: left out), and the digits when `digits` */
static int check(const char *name, const Shape *edit, int digits)
{
    Shape s[SHAPES];
    int n = 0;
    for (size_t i = 0; i < sizeof GOOD / sizeof GOOD[0]; i++) {
        if (name != NULL && strcmp(GOOD[i].name, name) == 0) {
            if (edit != NULL) s[n++] = *edit;
            continue;
        }
        s[n++] = GOOD[i];
    }
    for (int i = 0; digits && i < 11; i++) s[n++] = (Shape){ DIGITS[i], 2, 2, 0 };
    size_t size = 0;
    uint8_t *bank = build(s, n, &size);
    char why[96] = "";
    const int ok = cockpit_bank_check(bank, size, digits, why, sizeof why);
    if (!ok) CHECK(why[0] != '\0');
    free(bank);
    return ok;
}

/* the good bank with dash's point `k` at x, y (the hotspot's x `hot` added by the load) */
static int check_point(int k, int32_t x, int32_t y, int hot)
{
    size_t size = 0;
    uint8_t *bank = build(GOOD, (int)(sizeof GOOD / sizeof GOOD[0]), &size);
    uint8_t *dash = bank + get32(bank + HEAD + DIR * 1 + 4);   /* GOOD[1] is dash */
    uint8_t *record = dash + ENTRY + pixels(&GOOD[1]);
    dash[8] = (uint8_t)hot, dash[9] = (uint8_t)((unsigned)hot >> 8);
    put32(record + 8 + 8 * k, (uint32_t)x), put32(record + 12 + 8 * k, (uint32_t)y);
    char why[96] = "";
    const int ok = cockpit_bank_check(bank, size, 0, why, sizeof why);
    if (!ok) CHECK(why[0] != '\0');
    free(bank);
    return ok;
}

int main(void)
{
    CHECK(check_point(1, DASH_W - 1, DASH_H - 1, 0));   /* the ten points are inside the picture */
    CHECK(!check_point(1, DASH_W, 95, 0));
    CHECK(!check_point(1, 600, DASH_H, 0));
    CHECK(!check_point(1, 8000, 6000, 0));
    CHECK(!check_point(9, -1, 0, 0));
    CHECK(!check_point(9, 0, -1, 0));
    CHECK(!check_point(2, DASH_W - 1, 0, 1));                 /* the hotspot counts */
    CHECK(!check_point(5, INT32_MAX, INT32_MIN, 1));          /* a sum past 32 bits */
    CHECK(!check_point(0, 100, 100, 0));                      /* point 1 (0, 0 here) left of and above point 0: the mirror's box turned round */

    CHECK(check(NULL, NULL, 0));
    CHECK(check(NULL, NULL, 1));   /* with the digits, wanted */
    static const char *const NEEDED[] = { "dash", "tach", "sped", "gate", "gbak", "smlt", "smdk", "bglt", "bgdk", "wstr" };
    for (size_t i = 0; i < sizeof NEEDED / sizeof NEEDED[0]; i++) CHECK(!check(NEEDED[i], NULL, 0));
    CHECK(!check("!pal", NULL, 0));   /* and nothing after the dash's block to stand for it */
    CHECK(!check("dash", &(Shape){ "dash", 320, 200, 10 }, 0));
    CHECK(!check("dash", &(Shape){ "dash", DASH_W, DASH_H, 0 }, 0));
    CHECK(!check("dash", &(Shape){ "dash", DASH_W, DASH_H, 9 }, 0));
    CHECK(!check("tach", &(Shape){ "tach", 4, 4, 0 }, 0));
    CHECK(!check("tach", &(Shape){ "tach", 4, 4, 31 }, 0));   /* more than the port keeps */
    CHECK(!check("sped", &(Shape){ "sped", 4, 4, 1 }, 0));    /* a needle needs a mark and its centre */
    CHECK(!check("gate", &(Shape){ "gate", 4, 4, 6 }, 0));
    CHECK(check("gate", &(Shape){ "gate", 4, 4, 7 }, 0));    /* as the CD's cars of five gears */

    size_t size = 0;
    uint8_t *bank = build(GOOD, (int)(sizeof GOOD / sizeof GOOD[0]), &size);
    char why[96];
    CHECK(!cockpit_bank_check(bank, size, 1, why, sizeof why));   /* digits wanted and there are none */
    CHECK(!cockpit_bank_check(bank, size / 2, 0, why, sizeof why));
    CHECK(!cockpit_bank_check(NULL, 0, 0, why, sizeof why));
    free(bank);
    return TEST_REPORT();
}
