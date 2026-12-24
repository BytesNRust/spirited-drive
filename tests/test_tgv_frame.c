/* The TGV frames (tgv_frame.h) where the port parts from the original: the frames it refuses (short, over 256
 * colours, a picture that does not unpack, a move out of the last picture) decode nothing. The decoding itself is
 * checked against the original's. */
#include "game/frontend/tgv_frame.h"
#include "test.h"

#include <stdint.h>
#include <string.h>

enum { W = 8, H = 8, PIXELS = W * H };

static size_t header(uint8_t *f, const char *tag, int a, int b, int c, int d, uint32_t flags)
{
    memset(f, 0, 0x14);
    memcpy(f, tag, 4);
    const int v[4] = { a, b, c, d };
    for (int i = 0; i < 4; i++) f[8 + 2 * i] = (uint8_t)v[i], f[9 + 2 * i] = (uint8_t)(v[i] >> 8);
    for (int i = 0; i < 4; i++) f[0x10 + i] = (uint8_t)(flags >> (8 * i));
    return 0x14;
}

/* A raw 8 x 8 key frame of two colours, pixel i = i */
static size_t key_frame(uint8_t *f)
{
    size_t n = header(f, "kVGT", W, H, 0, 2, 1);
    for (int i = 0; i < 6; i++) f[n++] = (uint8_t)(0x10 + i);
    for (int i = 0; i < PIXELS; i++) f[n++] = (uint8_t)i;
    return n;
}

/* A frame of one move (dx, dy) and every block moved by it: 4 blocks, codes of 1 bit */
static size_t move_frame(uint8_t *f, int dx, int dy)
{
    size_t n = header(f, "fVGT", 1, 0, 0, 1, 0);
    const uint32_t fields = ((uint32_t)dx & 0x3ff) | ((uint32_t)dy & 0x3ff) << 10;
    for (int i = 0; i < 4; i++) f[n++] = (uint8_t)(fields >> (8 * i));
    for (int i = 0; i < 4 + 4; i++) f[n++] = 0;  /* the codes' dword, all 0, and the 4 bytes read past them */
    return n;
}

static void key_frames(void)
{
    static uint8_t f[0x200];
    TgvState *s = tgv_open();
    CHECK(s != NULL);
    if (s == NULL) return;
    const size_t n = key_frame(f);
    uint8_t *shape = tgv_decode(s, f, n);
    CHECK(shape != NULL && shape == s->shape);
    if (shape == NULL) {
        tgv_close(s);
        return;
    }
    CHECK(shape[0] == 0x7b && shape[4] == W && shape[6] == H && s->colors == 2 && s->palette[5] == 0x15);
    CHECK(shape[0x10] == 0 && shape[0x10 + PIXELS - 1] == PIXELS - 1);
    CHECK(s->rows[0] == -H * W && s->rows[2 * H - 1] == (H - 1) * W);

    CHECK(tgv_key_frame(s, f, 0x13) == 0);                   /* shorter than its header */
    CHECK(tgv_key_frame(s, f, 0x14 + 5) == 0);               /* its palette cut */
    f[0xe] = 1, f[0xf] = 1;                                  /* 257 colours */
    CHECK(tgv_key_frame(s, f, sizeof f) == 0);
    f[0xe] = 2, f[0xf] = 0, f[0x10] = 0;                     /* packed, but not QFS */
    CHECK(tgv_key_frame(s, f, n) == 0);
    CHECK(s->width == W && s->colors == 2 && shape[0x10 + 9] == 9);
    tgv_close(s);
}

static void frames(void)
{
    static uint8_t f[0x200], m[0x40];
    TgvState *s = tgv_open();
    if (s == NULL) return;
    tgv_decode(s, f, key_frame(f));
    uint8_t *const key = s->shape;
    size_t n = move_frame(m, -1, 0);                        /* every block one pixel left of the key's */
    CHECK(tgv_decode(s, m, n) != key && s->shape != NULL);
    CHECK(s->moves == 1 && s->work[0] == -1);
    CHECK(s->shape[0x10] == 0 && s->shape[0x11] == 0 && s->shape[0x12] == 1 && s->shape[0x10 + 8] == 7);
    CHECK(tgv_frame(s, m, n - 5) == 0);                      /* the codes cut (a byte short of their dword) */
    n = move_frame(m, 1, 0);                                 /* the last block's last line a byte past the picture */
    CHECK(tgv_frame(s, m, n) == 0);
    n = move_frame(m, 0, -3);                                /* three lines up: 8 bytes before the header */
    CHECK(tgv_frame(s, m, n) == 0);
    n = move_frame(m, 0, -9);                                /* above the row offsets */
    CHECK(tgv_frame(s, m, n) == 0);
    n = move_frame(m, 0, -2);                                /* two lines up: the header, still inside */
    CHECK(tgv_frame(s, m, n) == 1 && memcmp(s->shape + 0x10, s->previous, 4) == 0);

    /* a mod's movie (fuzz/tgv.c): a code past the frame's moves and blocks read a raw block that is not there */
    n = move_frame(m, 0, 0);
    memset(m + 0x18, 0xff, 4);                               /* every block's code 1: one move, no raw blocks */
    CHECK(tgv_frame(s, m, n) == 0);

    uint8_t *const last = s->shape;
    memcpy(m, "junk", 4);
    CHECK(tgv_decode(s, m, n) == last);                      /* neither tag: the last picture */
    CHECK(tgv_decode(s, m, 2) == last);
    tgv_close(s);
    tgv_close(NULL);
}

/* a delta frame the decoder refuses (a move out of the picture) leaves the last good picture to show, and the next frame builds on it:
 * the swap of the two pictures is undone (it showed the picture two frames old, and the next frame went on from that one) */
static void a_refused_frame_keeps_the_last_good_picture(void)
{
    static uint8_t f[0x200], m[0x40], good[PIXELS];
    TgvState *s = tgv_open();
    CHECK(s != NULL);
    if (s == NULL) return;
    tgv_decode(s, f, key_frame(f));
    size_t n = move_frame(m, -1, 0);
    uint8_t *const shown = tgv_decode(s, m, n);               /* the key moved one left: a picture unlike the key's */
    memcpy(good, shown + 0x10, PIXELS);
    CHECK(memcmp(good, s->previous + 0x10, PIXELS) != 0);     /* the key's pixels are the other picture */
    n = move_frame(m, 1, 0);                                  /* refused: the last block's line past the picture */
    CHECK_EQ_INT(tgv_frame(s, m, n), 0);
    CHECK(s->shape == shown);
    CHECK(memcmp(s->shape + 0x10, good, PIXELS) == 0);
    uint8_t *const again = tgv_decode(s, m, n);               /* the same through tgv_decode: what the player shows */
    CHECK(again == shown && memcmp(again + 0x10, good, PIXELS) == 0);
    n = move_frame(m, -1, 0);                                 /* the next good frame goes on from the good picture */
    CHECK_EQ_INT(tgv_frame(s, m, n), 1);
    CHECK(s->shape[0x10 + 8] == good[7]);
    tgv_close(s);
}

/* a mod's movie (fuzz/tgv.c): a key frame of 65535 x 65535 asked for 4 GB; a picture past 2048 x 2048 (the CD's are 320 x 240 at
 * most) or of no size is refused, and the size the movie had is kept */
static void huge_key_frame(void)
{
    static uint8_t f[0x200];
    TgvState *s = tgv_open();
    CHECK(s != NULL);
    CHECK(tgv_key_frame(s, f, key_frame(f)));
    CHECK_EQ_INT(s->width, W);
    size_t n = header(f, "kVGT", 0xffff, 0xffff, 0, 0, 1);
    CHECK(!tgv_key_frame(s, f, n + 16));
    n = header(f, "kVGT", 2049, 8, 0, 0, 1);
    CHECK(!tgv_key_frame(s, f, n + 16));
    n = header(f, "kVGT", 0, 8, 0, 0, 1);
    CHECK(!tgv_key_frame(s, f, n + 16));
    CHECK_EQ_INT(s->width, W);
    CHECK_EQ_INT(s->height, H);
    n = header(f, "kVGT", 2048, 2048, 0, 0, 1);
    CHECK(tgv_key_frame(s, f, n + 16));   /* the largest taken */
    tgv_close(s);
}

/* a mod's movie: a frame's codes are at most 18 bits (moves, copies and twos are u16s); a wider one is refused, not
 * unpacked: 16385 bits for the blocks of a 2048 x 2048 picture wrapped the count of the codes' bytes to 32 KB */
static void wide_codes(void)
{
    static uint8_t f[0x200];
    static uint8_t m[0x14 + 16 + 0x8000 + 8];   /* one raw block, the codes, the slack */
    TgvState *s = tgv_open();
    CHECK(s != NULL);
    if (s == NULL) return;
    header(f, "kVGT", 2048, 2048, 0, 0, 1);
    CHECK(tgv_key_frame(s, f, sizeof f));
    header(m, "fVGT", 0, 1, 0, 16385, 0);
    CHECK_EQ_INT(tgv_frame(s, m, sizeof m), 0);
    tgv_close(s);
}

int main(void)
{
    wide_codes();
    a_refused_frame_keeps_the_last_good_picture();
    huge_key_frame();
    key_frames();
    frames();
    return TEST_REPORT();
}
