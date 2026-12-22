/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up .dat over a made-up donor's records (formats/nfs2_physics.h). No byte here comes from a disc. */
#include "formats/nfs2_physics.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

static void put(uint8_t *r, int at, int32_t v)
{
    for (int i = 0; i < 4; ++i) r[at + i] = (uint8_t)((uint32_t)v >> (8 * i));
}

static int32_t get(const uint8_t *r, int at)
{
    return (int32_t)((uint32_t)r[at] | (uint32_t)r[at + 1] << 8 | (uint32_t)r[at + 2] << 16 | (uint32_t)r[at + 3] << 24);
}

static uint8_t pbs[PBS_SIZE], pdn[PDN_SIZE], dat[NFS2_DAT_BYTES];

/* a donor of 100 rpm a m/s at ratio 1, final drive 2, three forward-and-back slots with one gear, 50 m/s at the top; curve points every 200 rpm from 1000 */
static void make_donor(void)
{
    memset(pbs, 0x11, sizeof pbs);
    memset(pdn, 0, sizeof pdn);
    put(pbs, 0x008, 2000 << 16), put(pbs, 0x034, 100000), put(pbs, 0x054, 100 << 16), put(pbs, 0x05c, 2 << 16), put(pbs, 0x064, 1 << 16);
    put(pbs, 0x088, 26), put(pbs, 0x0b4, 1000);
    for (int i = 0; i < 26; i++) put(pbs, 0x0b8 + 8 * i, 1), put(pbs, 0x0b8 + 8 * i + 4, 1000 + 200 * (i + 1));
    put(pbs, 0x058, 3), put(pbs, 0x068, -(2 << 16)), put(pbs, 0x070, 1 << 16), put(pbs, 0x2b8, 200);
    put(pdn, 0x014, 20 << 16);
    put(pdn, 0x1ac + 4 * 5, 50 << 16);
}

/* an engine of 200 Nm + 1 Nm each 100 rpm, redline 6000, four gears at 20, 30, 40 and 60 m/s */
static void make_dat(void)
{
    static const int TOP[4] = { 20, 30, 40, 60 };
    memset(dat, 0, sizeof dat);
    put(dat, 0x00, 10), put(dat, 0x04, 6000 << 16);
    for (int g = 0; g < 4; g++) put(dat, 0x08 + 4 * g, TOP[g] << 16);
    for (int k = 0; 2 * k + 1 < 60; k++) {
        const double v = 2 * k + 1;
        int g = 0;
        while (v >= TOP[g]) g++;
        const double torque = 200 + 6000 * v / TOP[g] / 100;
        put(dat, 0x24 + 4 * k, (int32_t)(torque * 6000 * 2 / (2 * TOP[g] * 100) * 65536));
    }
}

static void test_apply(void)
{
    ExchangeError err = { { 0 } };
    make_donor();
    make_dat();
    CHECK(nfs2_physics_apply(dat, sizeof dat, pbs, pdn, &err));
    CHECK_EQ_INT(get(pbs, 0x0ac), 6000);   /* redline */
    CHECK_EQ_INT(get(pbs, 0x058), 6);      /* reverse, neutral and four */
    CHECK_EQ_INT(get(pbs, 0x068), -(2 << 16));   /* reverse is the donor's */
    CHECK_EQ_INT(get(pbs, 0x070), 3 << 16);
    CHECK_EQ_INT(get(pbs, 0x074), 2 << 16);
    CHECK_EQ_INT(get(pbs, 0x07c), 1 << 16);
    CHECK_EQ_INT(get(pbs, 0x2b8 + 4 * 3), 200);   /* a gear the donor lacks drives as its top one */
    CHECK_EQ_INT(get(pbs, 0x288 + 4 * 3), 5900);
    CHECK_EQ_INT(get(pbs, 0x008), 2000 << 16);   /* the mass is the donor's */
    CHECK(abs(get(pbs, 0x0b8 + 8 * 10) - 231) <= 5);   /* 3000..3200 rpm */
    CHECK(abs(get(pbs, 0x0b8 + 8 * 20) - 251) <= 5);   /* 5000..5200 */
    CHECK_EQ_INT(get(pbs, 0x038), 60 << 16);   /* top speed */
    CHECK(get(pbs, 0x034) != 100000);          /* drag for it */
    CHECK_EQ_INT(get(pdn, 0x1c4), 6000 << 16);
    CHECK_EQ_INT(get(pdn, 0x1ac), 20 << 16);
    CHECK_EQ_INT(get(pdn, 0x1ac + 4 * 5), 60 << 16);
}

static void test_refused(void)
{
    static uint8_t before[PBS_SIZE];
    ExchangeError err = { { 0 } };
    make_donor();
    memcpy(before, pbs, sizeof pbs);
    make_dat();
    CHECK(!nfs2_physics_apply(dat, 356, pbs, pdn, &err));   /* a police car's */
    put(dat, 0x04, 0);
    CHECK(!nfs2_physics_apply(dat, sizeof dat, pbs, pdn, &err));
    make_dat(), put(dat, 0x0c, 10 << 16);
    CHECK(!nfs2_physics_apply(dat, sizeof dat, pbs, pdn, &err));   /* gears out of order */
    make_dat(), memset(dat + 0x24, 0, 56 * 4);
    CHECK(!nfs2_physics_apply(dat, sizeof dat, pbs, pdn, &err));   /* no drive */
    CHECK(memcmp(before, pbs, sizeof pbs) == 0);
}

int main(void)
{
    test_apply();
    test_refused();
    return TEST_REPORT();
}
