/* The dashboard mask (.FMM) check: every run list stays inside the file and reads and writes inside the screen. */
#include "formats/fmm.h"

#include "test.h"

#include <stdint.h>
#include <string.h>

enum { W = 640, H = 480, SIZE = 0x200, LIST = 0x40, RUN = LIST + 0x16 };

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, v), put16(p + 2, v >> 16); }

/* four words at +8 all naming one list: one block of one run */
static void make(uint8_t *d, uint32_t from, uint32_t to, uint32_t count, uint32_t blocks, uint32_t step)
{
    memset(d, 0, SIZE);
    for (int i = 0; i < 4; i++) put32(d + 8 + 4 * i, LIST);
    put16(d + LIST + 8, blocks);
    put32(d + LIST + 0xc, step);
    put16(d + LIST + 0x14, 1);
    put32(d + RUN, from), put16(d + RUN + 4, to), put16(d + RUN + 6, count);
}

static int run(uint32_t from, uint32_t to, uint32_t count, uint32_t blocks, uint32_t step)
{
    uint8_t d[SIZE];
    make(d, from, to, count, blocks, step);
    return fmm_check(d, sizeof d, W, H);
}

int main(void)
{
    CHECK_EQ_INT(run(0, 0, 640, 1, 0x10000), 0);
    CHECK_EQ_INT(run(W * H - 10, 0, 10, 1, 0x10000), 0);
    CHECK_EQ_INT(run(600, 600, 100, 1, 0x10000), 0);           /* wraps to the next row */
    CHECK_EQ_INT(run(W * H - 9, 0, 10, 1, 0x10000), -1);       /* reads past the screen */
    CHECK_EQ_INT(run(W * H, 0, 0, 1, 0x10000), -1);
    CHECK_EQ_INT(run(0xffffffffu, 0, 4, 1, 0x10000), -1);      /* a negative source */
    CHECK_EQ_INT(run(W * (H - 1), 600, 100, 1, 0x10000), -1);  /* wraps to a source row past the screen */
    CHECK_EQ_INT(run(0, 0, 640, 1, 0xffffffffu), -1);          /* a step out of range */

    uint8_t d[SIZE];
    make(d, 0, 65535, 2, 1, 0x10000);
    CHECK_EQ_INT(fmm_check(d, sizeof d, 256, 256), -1);        /* writes past the screen */
    make(d, 0, 0, 1, 1, 0x10000);
    CHECK_EQ_INT(fmm_check(d, 0x17, W, H), -1);                /* shorter than its header */
    CHECK_EQ_INT(fmm_check(d, RUN + 7, W, H), -1);             /* the run is cut */
    put32(d + 8 + 4 * 3, SIZE);
    CHECK_EQ_INT(fmm_check(d, sizeof d, W, H), -1);            /* a list past the end */
    put32(d + 8 + 4 * 3, 0xfffffff0u);
    CHECK_EQ_INT(fmm_check(d, sizeof d, W, H), -1);
    make(d, 0, 0, 1, 1, 0x10000);
    put16(d + LIST + 0x14, 0xffff);                            /* more runs than the file holds */
    CHECK_EQ_INT(fmm_check(d, sizeof d, W, H), -1);

    /* one list alone (a MASKHI.Bxx part) */
    make(d, 0, 0, 16, 1, 0x10000);
    CHECK_EQ_INT(fmm_list_check(d, sizeof d, LIST, W, H), 0);
    CHECK_EQ_INT(fmm_list_check(d, sizeof d, SIZE, W, H), -1);
    put32(d + RUN, W * H);
    CHECK_EQ_INT(fmm_list_check(d, sizeof d, LIST, W, H), -1);

    /* an .MMB: twelve words from +8 */
    make(d, 0, 0, 16, 1, 0x10000);
    for (int i = 0; i < 12; i++) put32(d + 8 + 4 * i, LIST);
    CHECK_EQ_INT(mmb_check(d, sizeof d, W, H), 0);
    CHECK_EQ_INT(mmb_check(d, 8 + 4 * 12 - 1, W, H), -1);      /* shorter than its twelve words */
    put32(d + 8 + 4 * 11, SIZE);
    CHECK_EQ_INT(mmb_check(d, sizeof d, W, H), -1);            /* the last list past the end */

    /* how far down the view must be drawn: one past the last row any run writes */
    make(d, 90 * W, 90 * W, 80, 1, 0x10000);
    CHECK_EQ_INT(fmm_view_floor(d, sizeof d, W, H), 91);
    make(d, 100 * W + 600, 100 * W + 600, 100, 1, 0x10000);
    CHECK_EQ_INT(fmm_view_floor(d, sizeof d, W, H), 102);      /* a run that goes on in the next row */
    make(d, 0, 0, 0, 1, 0x10000);
    CHECK_EQ_INT(fmm_view_floor(d, sizeof d, W, H), 0);        /* nothing written */
    make(d, W * H, 0, 4, 1, 0x10000);
    CHECK_EQ_INT(fmm_view_floor(d, sizeof d, W, H), 0);        /* a mask the check refuses */
    make(d, 0, 0, 0, 4, 0x10000);                              /* row 335 is in the fourth block of 64 KiB */
    put16(d + LIST + 0x14, 0);
    uint8_t *const fourth = d + LIST + 0x14 + 3 * 2;
    put16(fourth, 1);
    put32(fourth + 2, 335 * W), put16(fourth + 6, (335 * W) & 0xffff), put16(fourth + 8, 80);
    CHECK_EQ_INT(fmm_view_floor(d, sizeof d, W, H), 336);
    return TEST_REPORT();
}
