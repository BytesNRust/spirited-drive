/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up carp.txt over a made-up donor's records (formats/nfs3_physics.h). */
#include "formats/nfs3_physics.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void put(uint8_t *r, int at, int32_t v)
{
    for (int i = 0; i < 4; ++i) r[at + i] = (uint8_t)((uint32_t)v >> (8 * i));
}

static int32_t get(const uint8_t *r, int at)
{
    return (int32_t)((uint32_t)r[at] | (uint32_t)r[at + 1] << 8 | (uint32_t)r[at + 2] << 16 | (uint32_t)r[at + 3] << 24);
}

/* a car of 1000 kg, 5 gears, final drive 4; torque 100 Nm per 256 rpm point */
static char carp[4096];

static const char *curve_row;   /* entry 10 as given, NULL: NFS III's 41 points */

/* High Stakes' curve: a point every 500 rpm, the same line as NFS III's one above to the nearest Nm */
static const char CURVE_500[] = "100,102,104,106,108,110,112,114,116,118,120,122,124,126,128,130,132,134,136,138,140";

static size_t make_carp(const char *skip)
{
    char torque[512];
    size_t n = 0;
    for (int i = 0; i < 41; i++) n += (size_t)snprintf(torque + n, sizeof torque - n, "%s%d", i ? "," : "", 100 + i);
    const struct { int tag; const char *value; } rows[] = {
        { 2, "1000.0" }, { 3, "7" }, { 7, "-200,0,240,160,120,90,70,0" }, { 8, "2,0,3,2,1.5,1,0.75,0" }, { 9, "0.8,0,1,0.9,0.8,0.7,0.6,0" },
        { 10, curve_row != NULL ? curve_row : torque }, { 11, "4.0" }, { 12, "900" }, { 13, "7000" }, { 14, "80.0" }, { 16, "0.5" }, { 17, "1" }, { 19, "0.25" }, { 24, "2.5" },
    };
    size_t used = 0;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        char tag[16];
        snprintf(tag, sizeof tag, "%d", rows[i].tag);
        if (skip != NULL && strcmp(skip, tag) == 0) continue;
        used += (size_t)snprintf(carp + used, sizeof carp - used, "name(%d)\n%s\n", rows[i].tag, rows[i].value);
    }
    return used;
}

static uint8_t pbs[PBS_SIZE], pdn[PDN_SIZE];

/* a donor of 2000 kg (60 % in front), wheel_rpm 100 at final drive 2, curve factor 1 */
static void make_donor(void)
{
    memset(pbs, 0x11, sizeof pbs);
    memset(pdn, 0, sizeof pdn);
    put(pbs, 0x000, 1200 << 16), put(pbs, 0x004, 800 << 16), put(pbs, 0x008, 2000 << 16);
    put(pbs, 0x034, 1234), put(pbs, 0x054, 100 << 16), put(pbs, 0x05c, 2 << 16), put(pbs, 0x064, 1 << 16);
    put(pbs, 0x06c, 4321), put(pbs, 0x088, 51), put(pbs, 0x0b4, 1000);
    for (int i = 0; i < 51; i++) put(pbs, 0x0b8 + 8 * i, 1), put(pbs, 0x0b8 + 8 * i + 4, 1000 + 200 * (i + 1));
    put(pdn, 0x014, 20 << 16);
    /* one gear, 1:1 with all its drive, 50 m/s at the top */
    put(pbs, 0x058, 3), put(pbs, 0x070, 1 << 16), put(pbs, 0x2b8, 256);
    put(pdn, 0x1ac + 4 * 5, 50 << 16);
}

int main(void)
{
    ExchangeError err = { { 0 } };
    make_donor();
    int abs = 0;
    size_t size = make_carp(NULL);
    CHECK(nfs3_physics_apply((const uint8_t *)carp, size, pbs, pdn, &abs, &err));
    CHECK(abs == 1 && get(pbs, 0x334) == 1);

    /* the mass, shared as the donor's */
    CHECK(get(pbs, 0x000) == 600 << 16 && get(pbs, 0x004) == 400 << 16 && get(pbs, 0x008) == 1000 << 16);
    CHECK(get(pbs, 0x00c) == 65536 / 600 && get(pbs, 0x010) == 65536 / 400 && get(pbs, 0x014) == 65536 / 1000);

    CHECK(get(pbs, 0x018) == 32768 && get(pbs, 0x01c) == 16384);
    CHECK(get(pbs, 0x040) == 163840);   /* 2.5 m */
    CHECK(get(pbs, 0x054) == 80 << 16);   /* 240 / 3 */
    CHECK(get(pbs, 0x058) == 7);
    CHECK(get(pbs, 0x05c) == 4 << 16);
    /* the wheels' size: (80 / 4) / (100 / 2) of the donor's factor */
    CHECK(get(pbs, 0x064) == 26214);
    CHECK(get(pbs, 0x068) == -(2 << 16) && get(pbs, 0x06c) == 4321 && get(pbs, 0x070) == 3 << 16 && get(pbs, 0x080) == 49152);
    CHECK(get(pbs, 0x2b8) == 256 && get(pbs, 0x2bc) == 230 && get(pbs, 0x2c8) == 154);

    /* the curve every 200 rpm from the middle of each bin: 1100 rpm is point 4.296875 of carp's */
    CHECK(get(pbs, 0x0b8) == 104 && get(pbs, 0x0bc) == 1200);
    CHECK(get(pbs, 0x0b8 + 8 * 50) == 140);   /* past carp's last point: it stays */
    CHECK(get(pbs, 0x0ac) == 7000 && get(pbs, 0x0b0) == 900);
    for (int slot = 3; slot < 7; slot++) CHECK(get(pbs, 0x288 + 4 * slot) == 6900);
    /* the drag that lets it reach its top speed as the donor reaches its own: the donor pushes 2 at 50 m/s; this car 87.5 x 4 x 0.4 = 140
     * at 80 m/s in fourth (6400 rpm), so 1234 x 70 x (50 / 80)^2 */
    CHECK(get(pbs, 0x034) >= 33702 && get(pbs, 0x034) <= 33706);
    CHECK(get(pbs, 0x038) == 80 << 16);   /* past it the race holds the car back */

    CHECK(pdn_i32(pdn, 0x014) == 20 << 16);   /* the bend tolerance stays the donor's: it is no weight */
    CHECK(pdn_i32(pdn, 0x1c4) == 7000 << 16);
    /* the speed at the redline in each gear, never over the car's top speed: 7000 / (80 * 3) m/s in first, 80 m/s cap */
    CHECK(pdn_i32(pdn, 0x1ac) == (int32_t)(7000.0 / 240.0 * 65536.0));
    CHECK(pdn_i32(pdn, 0x1ac + 4 * 4) == 80 << 16 && pdn_i32(pdn, 0x1ac + 4 * 5) == 80 << 16);

    /* a carp.txt without the torque curve is refused and changes nothing */
    make_donor();
    size = make_carp("10");
    CHECK(!nfs3_physics_apply((const uint8_t *)carp, size, pbs, pdn, &abs, &err) && err.message[0] != '\0');
    CHECK(get(pbs, 0x008) == 2000 << 16);

    /* High Stakes' 21 points: 1100 rpm is point 2.2 of them */
    make_donor();
    curve_row = CURVE_500;
    size = make_carp(NULL);
    CHECK(nfs3_physics_apply((const uint8_t *)carp, size, pbs, pdn, &abs, &err));
    CHECK(get(pbs, 0x0b8) == 104 && get(pbs, 0x0b8 + 8 * 50) == 140);

    /* neither 21 nor 41 points */
    make_donor();
    curve_row = "100,102,104,106,108,110,112,114,116,118,120,122,124,126,128,130,132,134,136,138,140,142";
    size = make_carp(NULL);
    CHECK(!nfs3_physics_apply((const uint8_t *)carp, size, pbs, pdn, &abs, &err));
    CHECK(get(pbs, 0x008) == 2000 << 16);

    printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
