/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Need for Speed III reader on a synthetic car: an FCE3 mesh of two parts, its carp.txt and the BIGF archive around them. No byte here
 * comes from a disc. `test_nfs3 write DIR` leaves a made-up disc (a folder and an .iso of it) for tests/studio_nfs3.sh. */
#include "formats/nfs3.h"
#include "formats/nfs3_sound.h"
#include "formats/wav.h"
#include "formats/psx_bigf.h"
#include "formats/qfs.h"
#include "iso_build.h"
#include "hs_dash_build.h"
#include "nfs3_dash_build.h"
#include "nfs3_fedata_build.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir(p, 0777)
#endif

enum {
    HEAD = 0x1F04, VERTICES = 7, TRIANGLES = 3, TRIANGLE = 56,
    VERTEX_AT = HEAD, NORMAL_AT = VERTEX_AT + VERTICES * 12, TRIANGLE_AT = NORMAL_AT + VERTICES * 12, FCE = TRIANGLE_AT + TRIANGLES * TRIANGLE
};

static void le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24); }
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v; }
static void lef(uint8_t *p, float v) { uint32_t u; memcpy(&u, &v, 4); le32(p, u); }

/* Part 0 "high body": 4 vertices, 2 triangles. Part 1 "left front wheel": 3 vertices, 1 triangle, at (-1, 0.5, 2). */
static void make_fce(uint8_t *f)
{
    memset(f, 0, FCE);
    le32(f + 4, TRIANGLES), le32(f + 8, VERTICES);
    le32(f + 0x10, VERTEX_AT - HEAD), le32(f + 0x14, NORMAL_AT - HEAD), le32(f + 0x18, TRIANGLE_AT - HEAD);
    lef(f + 0x28, 1.0f), lef(f + 0x2C, 0.5f), lef(f + 0x30, 2.5f);
    le32(f + 0x34, 1), lef(f + 0x38, 0.25f), lef(f + 0x3C, 0.5f), lef(f + 0x40, 2.5f);
    le32(f + 0xF8, 2);
    lef(f + 0xFC + 12, -1.0f), lef(f + 0xFC + 16, 0.5f), lef(f + 0xFC + 20, 2.0f);
    le32(f + 0x3FC + 4, 4), le32(f + 0x4FC, 4), le32(f + 0x4FC + 4, 3);
    le32(f + 0x5FC + 4, 2), le32(f + 0x6FC, 2), le32(f + 0x6FC + 4, 1);
    le32(f + 0x7FC, 1), le32(f + 0x800, 10), le32(f + 0x804, 20), le32(f + 0x808, 30), le32(f + 0x80C, 40);
    le32(f + 0x900, 1), le32(f + 0x904, 50);
    memcpy(f + 0xA04, "HFLO", 4);
    memcpy(f + 0xE04, "high body", 9), memcpy(f + 0xE04 + 64, "left front wheel", 16);
    for (int i = 0; i < VERTICES; i++) lef(f + VERTEX_AT + 12 * i, (float)i), lef(f + NORMAL_AT + 12 * i + 4, 1.0f);
    const uint32_t indices[TRIANGLES][3] = { { 0, 1, 2 }, { 0, 2, 3 }, { 2, 1, 0 } };
    for (int i = 0; i < TRIANGLES; i++) {
        uint8_t *t = f + TRIANGLE_AT + TRIANGLE * i;
        le32(t, 0);
        for (int k = 0; k < 3; k++) le32(t + 4 + 4 * k, indices[i][k]), lef(t + 32 + 4 * k, 0.25f * (float)k), lef(t + 44 + 4 * k, 0.5f);
        le32(t + 28, 8);
    }
}

static const char CARP[] = "serial number(0)\r\n7\r\ncar mass [kg](2)\r\n1500\r\nnumber of gears (reverse + neutral + forward)(3)\r\n8\r\n"
                           "gear ratios (manual)(8)\r\n-3.5,0,3.25,2.5,2,1.5,1.25,1\r\n";

/* BIGF of car.fce and carp.txt; returns its size */
static size_t make_viv(uint8_t *v, size_t cap, const uint8_t *fce, size_t fce_size)
{
    const size_t head = 16 + 2 * 8 + sizeof "car.fce" + sizeof "carp.txt", carp = sizeof CARP - 1, total = head + fce_size + carp;
    if (total > cap) return 0;
    memcpy(v, "BIGF", 4), le32(v + 4, (uint32_t)total), be32(v + 8, 2), be32(v + 12, (uint32_t)head);
    uint8_t *e = v + 16;
    be32(e, (uint32_t)head), be32(e + 4, (uint32_t)fce_size), memcpy(e + 8, "car.fce", sizeof "car.fce"), e += 8 + sizeof "car.fce";
    be32(e, (uint32_t)(head + fce_size)), be32(e + 4, (uint32_t)carp), memcpy(e + 8, "carp.txt", sizeof "carp.txt");
    memcpy(v + head, fce, fce_size), memcpy(v + head + fce_size, CARP, carp);
    return total;
}

/* FULL: a car `nfs3 import` takes: a box of a body, four wheels, a 16 x 16 picture and its wheelbase */
enum {
    FULL_PARTS = 5, FULL_VERTICES = 8 + 4 * 4, FULL_TRIANGLES = 12 + 4 * 2,
    FULL_NORMAL_AT = HEAD + FULL_VERTICES * 12, FULL_TRIANGLE_AT = FULL_NORMAL_AT + FULL_VERTICES * 12,
    FULL_FCE = FULL_TRIANGLE_AT + FULL_TRIANGLES * TRIANGLE, TGA = 18 + 16 * 16 * 4
};

static void full_part(uint8_t *f, int part, const char *name, const float centre[3], int first_vertex, const float (*v)[3], int n_v,
                      int first_triangle, const int (*tri)[3], int n_t)
{
    memcpy(f + 0xE04 + 64 * part, name, strlen(name));
    for (int k = 0; k < 3; k++) lef(f + 0xFC + 12 * part + 4 * k, centre[k]);
    le32(f + 0x3FC + 4 * part, (uint32_t)first_vertex), le32(f + 0x4FC + 4 * part, (uint32_t)n_v);
    le32(f + 0x5FC + 4 * part, (uint32_t)first_triangle), le32(f + 0x6FC + 4 * part, (uint32_t)n_t);
    for (int i = 0; i < n_v; i++)
        for (int k = 0; k < 3; k++) lef(f + HEAD + 12 * (first_vertex + i) + 4 * k, v[i][k]);
    for (int i = 0; i < n_t; i++) {
        uint8_t *t = f + FULL_TRIANGLE_AT + TRIANGLE * (first_triangle + i);
        for (int k = 0; k < 3; k++) {
            le32(t + 4 + 4 * k, (uint32_t)tri[i][k]);
            lef(t + 32 + 4 * k, k == 1 ? 0.9f : 0.1f), lef(t + 44 + 4 * k, k == 2 ? 0.9f : 0.1f);
        }
    }
}

static void make_full_fce(uint8_t *f)
{
    static const float box[8][3] = { { -0.9f, -0.4f, -2 }, { 0.9f, -0.4f, -2 }, { 0.9f, 0.4f, -2 }, { -0.9f, 0.4f, -2 },
                                     { -0.9f, -0.4f, 2 },  { 0.9f, -0.4f, 2 },  { 0.9f, 0.4f, 2 },  { -0.9f, 0.4f, 2 } };
    static const int sides[12][3] = { { 0, 2, 1 }, { 0, 3, 2 }, { 4, 5, 6 }, { 4, 6, 7 }, { 0, 1, 5 }, { 0, 5, 4 },
                                      { 3, 7, 6 }, { 3, 6, 2 }, { 1, 2, 6 }, { 1, 6, 5 }, { 0, 4, 7 }, { 0, 7, 3 } };
    static const float square[4][3] = { { 0, -0.3f, -0.3f }, { 0, 0.3f, -0.3f }, { 0, 0.3f, 0.3f }, { 0, -0.3f, 0.3f } };
    static const int quad[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    static const char *const names[4] = { "left front wheel", "right front wheel", "left rear wheel", "right rear wheel" };
    memset(f, 0, FULL_FCE);
    le32(f + 4, FULL_TRIANGLES), le32(f + 8, FULL_VERTICES);
    le32(f + 0x10, 0), le32(f + 0x14, FULL_NORMAL_AT - HEAD), le32(f + 0x18, FULL_TRIANGLE_AT - HEAD);
    lef(f + 0x28, 0.9f), lef(f + 0x2C, 0.6f), lef(f + 0x30, 2.0f);
    le32(f + 0xF8, FULL_PARTS);
    le32(f + 0x7FC, 2), le32(f + 0x800, 0), le32(f + 0x804, 255), le32(f + 0x808, 255);
    le32(f + 0x810, 170), le32(f + 0x814, 255), le32(f + 0x818, 255);   /* red and blue */
    const float middle[3] = { 0, 0.7f, 0 };
    full_part(f, 0, "high body", middle, 0, box, 8, 0, sides, 12);
    for (int w = 0; w < 4; w++) {
        const float at[3] = { w % 2 == 0 ? -0.9f : 0.9f, 0.3f, w < 2 ? 1.3f : -1.3f };
        full_part(f, 1 + w, names[w], at, 8 + 4 * w, square, 4, 12 + 2 * w, quad, 2);
    }
}

static const char FULL_CARP[] =
    "car entry(2)\r\n" "1500\r\n"
    "car entry(3)\r\n" "8\r\n"
    "car entry(7)\r\n" "-200,0,240,160,120,90,70,60\r\n"
    "car entry(8)\r\n" "2,0,3,2,1.5,1.125,0.875,0.75\r\n"
    "car entry(9)\r\n" "0.8,0,1,1,0.9,0.9,0.8,0.8\r\n"
    "car entry(10)\r\n" "200,205,210,215,220,225,230,235,240,245,250,255,260,265,270,275,280,285,290,295,300,305,310,315,320,325,330,335,340,345,350,355,360,365,370,375,380,385,390,395,400\r\n"
    "car entry(11)\r\n" "4\r\n"
    "car entry(12)\r\n" "900\r\n"
    "car entry(13)\r\n" "7000\r\n"
    "car entry(14)\r\n" "80\r\n"
    "car entry(16)\r\n" "0.5\r\n"
    "car entry(17)\r\n" "1\r\n"
    "car entry(19)\r\n" "0.5\r\n"
    "car entry(24)\r\n" "2.5\r\n";

/* 16 x 16, 32 bits: the lower half paint (alpha 117), the upper a fixed blue */
static void make_tga(uint8_t *tga)
{
    memset(tga, 0, TGA);
    tga[2] = 2, tga[12] = 16, tga[14] = 16, tga[16] = 32, tga[17] = 8;
    for (int i = 0; i < 16 * 16; i++) {
        uint8_t *p = tga + 18 + 4 * i;
        if (i < 16 * 8) p[0] = p[1] = p[2] = (uint8_t)(60 + i), p[3] = 117;
        else p[0] = 200, p[3] = 255;
    }
}

/* make_full_fce's car laid out as High Stakes does, under its part names; returns its size */
static size_t make_full_fce4(uint8_t *f)
{
    static const char *const names[FULL_PARTS] = { ":HB", ":HLFW", ":HRFW", ":HLRW", ":HRRW" };
    static uint8_t old[FULL_FCE];
    make_full_fce(old);
    const size_t data = FULL_FCE - HEAD;
    memset(f, 0, 0x2038);
    le32(f, 0x00101014u);
    memcpy(f + 0x08, old + 4, 8), memcpy(f + 0x14, old + 0x10, 12), memcpy(f + 0x4C, old + 0x28, 12);
    memcpy(f + 0x11C, old + 0xF8, 0x704);   /* the parts' count, centres and runs */
    le32(f + 0x820, 2);
    for (int i = 0; i < 2; i++)
        for (int k = 0; k < 4; k++) f[0x824 + 4 * i + k] = old[0x800 + 16 * i + 4 * k];
    for (int i = 0; i < FULL_PARTS; i++) memcpy(f + 0xE28 + 64 * i, names[i], strlen(names[i]));
    memcpy(f + 0x2038, old + HEAD, data);
    return 0x2038 + data;
}

/* BIGF of the members; returns its size */
static size_t make_archive(uint8_t *v, size_t cap, int n, const char *const names[], const void *const data[], const size_t sizes[])
{
    size_t head = 16, total;
    for (int i = 0; i < n; i++) head += 8 + strlen(names[i]) + 1;
    total = head;
    for (int i = 0; i < n; i++) total += sizes[i];
    if (total > cap) return 0;
    memcpy(v, "BIGF", 4), le32(v + 4, (uint32_t)total), be32(v + 8, (uint32_t)n), be32(v + 12, (uint32_t)head);
    uint8_t *e = v + 16;
    for (size_t i = 0, at = head; i < (size_t)n; at += sizes[i], i++) {
        be32(e, (uint32_t)at), be32(e + 4, (uint32_t)sizes[i]), memcpy(e + 8, names[i], strlen(names[i]) + 1), e += 8 + strlen(names[i]) + 1;
        memcpy(v + at, data[i], sizes[i]);
    }
    return total;
}

/* A tag of a sound's header: its number, the length of the value, the value big-endian */
static uint8_t *tag(uint8_t *p, int t, uint32_t v)
{
    *p++ = (uint8_t)t, *p++ = 4, be32(p, v);
    return p + 4;
}

/* a sound's header at `p`: `channels` (1 when not said), `frames` of which [from, to] loops (to 0: no loop), its samples at `data` */
static uint8_t *sound_header(uint8_t *p, int channels, uint32_t frames, uint32_t from, uint32_t to, uint32_t data, uint32_t codec)
{
    *p++ = 0xfd;
    p = tag(p, 0x85, frames);
    if (channels > 1) p = tag(p, 0x82, (uint32_t)channels);
    if (to != 0) p = tag(tag(p, 0x86, from), 0x87, to);
    if (codec != 0) p = tag(p, 0x83, codec);
    return tag(tag(p, 0x88, data), 0x8a, 0);
}

enum { BANK_HEAD = 512, FRAMES = 1200, FROM = 50, TO = 1199, ONCE = 1150, BANK = BANK_HEAD + FRAMES * 4 * 2 + ONCE * 4 };

/* a car.bnk of four patches: the engine (a second layer after it), the engine off the throttle, the gear change, and none. Each sample
 * of the first three is its patch * 4096 + its place in the sound. */
static void make_bank(uint8_t *b, uint32_t codec)
{
    memset(b, 0, BANK);
    memcpy(b, "BNKl", 4), b[4] = 4, b[6] = 4, le32(b + 8, BANK_HEAD), le32(b + 12, BANK - BANK_HEAD);
    uint8_t *p = b + 64;
    uint32_t data = BANK_HEAD;
    for (int i = 0; i < 3; i++) {
        const uint32_t frames = i == 2 ? ONCE : FRAMES;
        le32(b + 20 + 4 * i, (uint32_t)(p - (b + 20 + 4 * i)));
        memcpy(p, "PT\0\0", 4), p += 4;
        *p++ = 6, *p++ = 1, *p++ = 100;
        p = sound_header(p, 2, frames, FROM, i == 2 ? 0 : TO, data, codec);
        if (i == 0) *p++ = 0xfe, p = sound_header(p, 1, 9, 1, 8, data, 0);
        *p++ = 0xff;
        for (uint32_t s = 0; s < frames * 2; s++) b[data + s * 2] = (uint8_t)(i * 4096 + s / 2), b[data + s * 2 + 1] = (uint8_t)((i * 4096 + s / 2) >> 8);
        data += frames * 4;
    }
}

/* the patch as a WAV: its frames, and the first of them */
static void sound_is(const uint8_t *bank, int patch, int frames, int first)
{
    uint8_t *wav = NULL, *pcm = NULL;
    size_t wav_len = 0;
    WavInfo info = { 0 };
    CHECK(nfs3_sound_wav(bank, BANK, patch, &wav, &wav_len) == NULL);
    CHECK(wav != NULL);
    if (wav == NULL) return;
    CHECK_EQ_INT(wav_read(wav, wav_len, &info, &pcm), WAV_OK);
    CHECK_EQ_INT((int)info.rate, 22050);
    CHECK_EQ_INT(info.channels, 2);
    CHECK_EQ_INT(info.bits, 16);
    CHECK_EQ_INT((int)info.frames, frames);
    if (pcm != NULL) CHECK_EQ_INT(pcm[0] | pcm[1] << 8, first);
    free(pcm), free(wav);
}

static void test_sound(void)
{
    static uint8_t bank[BANK];
    make_bank(bank, 0);
    sound_is(bank, NFS3_SOUND_ENGINE, TO - FROM + 1, FROM);
    sound_is(bank, NFS3_SOUND_ENGINE_OFF, TO - FROM + 1, 4096 + FROM);
    sound_is(bank, NFS3_SOUND_SHIFT, ONCE, 8192);

    uint8_t *wav = bank;
    size_t wav_len = 1;
    CHECK(nfs3_sound_wav(bank, BANK, 3, &wav, &wav_len) == NULL);
    CHECK(wav == NULL);
    CHECK(nfs3_sound_wav(bank, BANK, 9, &wav, &wav_len) == NULL);
    CHECK(wav == NULL);
    CHECK(nfs3_sound_wav(bank, 10, 0, &wav, &wav_len) != NULL);           /* a header cut short */
    CHECK(nfs3_sound_wav(bank, BANK_HEAD + 8, 0, &wav, &wav_len) != NULL);   /* the samples cut short */
    CHECK(nfs3_sound_wav(bank, 70, 0, &wav, &wav_len) != NULL);           /* a sound's header cut short */
    bank[0] = 'X';
    CHECK(nfs3_sound_wav(bank, BANK, 0, &wav, &wav_len) != NULL);
    make_bank(bank, 7);
    CHECK(nfs3_sound_wav(bank, BANK, 0, &wav, &wav_len) != NULL);         /* a compressed sound */
    CHECK(wav == NULL);
}

/* the whole car; a traffic car (`traffic`) has no names, a traffic car no sounds and no gearing either, a police car (2) its sounds */
static size_t make_full_viv(uint8_t *v, size_t cap, int traffic, const uint8_t *dash, size_t dash_size)
{
    static uint8_t fce[FULL_FCE], tga[TGA], eng[1024], bank[BANK];
    make_full_fce(fce), make_tga(tga), make_bank(bank, 0);
    static const char *const COLOURS[] = { "Scarlet", "Sea Blue" };
    const size_t eng_size = build_fedata(eng, "Made Up Car", COLOURS, 2);
    static char carp[sizeof FULL_CARP];
    memcpy(carp, FULL_CARP, sizeof FULL_CARP);
    if (traffic == 1) memcpy(strstr(carp, "2,0,3,2,1.5,1.125,0.875,0.75"), "0,0,0,0,0.0,0.000,0.000,0.00", 28);
    const char *names[] = { "car.fce", "carp.txt", "car00.tga", "car.bnk", "fedata.eng", "dash.qfs" };
    const void *data[] = { fce, carp, tga, bank, eng, dash };
    const size_t sizes[] = { sizeof fce, sizeof FULL_CARP - 1, sizeof tga, sizeof bank, eng_size, dash_size };
    return make_archive(v, cap, traffic == 0 ? (dash != NULL ? 6 : 5) : traffic == 1 ? 3 : 4, names, data, sizes);
}

static void test_mesh(void)
{
    uint8_t f[FCE];
    make_fce(f);
    Nfs3Car car;
    ExchangeError err = { { 0 } };
    CHECK(nfs3_fce_read(f, sizeof f, &car, &err));
    CHECK_EQ_INT(car.n_vertices, VERTICES);
    CHECK_EQ_INT(car.n_triangles, TRIANGLES);
    CHECK_EQ_INT(car.n_parts, 2);
    CHECK(!car.high_stakes);
    CHECK(car.tga_mark_wrong);
    CHECK_EQ_INT(car.n_dummies, 1);
    CHECK_EQ_INT(car.n_colours, 1);
    if (car.n_parts == 2 && car.vertices != NULL && car.triangles != NULL) {
        CHECK(strcmp(car.parts[1].name, "left front wheel") == 0);
        CHECK_EQ_INT(car.parts[1].first_vertex, 4);
        CHECK_EQ_INT(car.parts[1].vertices, 3);
        CHECK_EQ_INT(car.parts[1].first_triangle, 2);
        CHECK_EQ_INT(car.parts[1].triangles, 1);
        CHECK(car.parts[1].centre[0] == -1.0f && car.parts[1].centre[2] == 2.0f);
        CHECK(car.vertices[5][0] == 5.0f && car.normals[5][1] == 1.0f);
        CHECK_EQ_INT(car.triangles[1].v[2], 3);
        CHECK_EQ_INT((int)car.triangles[1].flags, 8);
        CHECK(car.triangles[1].u[2] == 0.5f && car.triangles[1].t[0] == 0.5f);
        CHECK(strcmp(car.dummies[0].name, "HFLO") == 0 && car.dummies[0].at[2] == 2.5f);
        CHECK(car.half[2] == 2.5f);
        CHECK_EQ_INT(car.primary[0].transparency, 40);
        CHECK_EQ_INT(car.secondary[0].hue, 50);
    }
    nfs3_car_free(&car);
}

/* each breakage is refused with a reason and leaves nothing behind */
static void refused(size_t at, uint32_t value, size_t size)
{
    uint8_t f[FCE];
    make_fce(f);
    le32(f + at, value);
    Nfs3Car car;
    ExchangeError err = { { 0 } };
    CHECK(!nfs3_fce_read(f, size, &car, &err));
    CHECK(err.message[0] != '\0');
    CHECK(car.vertices == NULL && car.triangles == NULL && car.n_vertices == 0);
}

static void test_broken(void)
{
    refused(0x04, TRIANGLES, HEAD - 1);                  /* cut inside the header */
    refused(0x04, TRIANGLES, FCE - 1);                   /* cut inside the triangles */
    refused(0x04, 0x7fffffffu, FCE);                     /* more triangles than the file holds */
    refused(0x08, 0xffffffffu, FCE);
    refused(0x10, 0xfffffff0u, FCE);                     /* a table outside the file */
    refused(0xF8, NFS3_PARTS + 1, FCE);
    refused(0x34, NFS3_DUMMIES + 1, FCE);
    refused(0x7FC, NFS3_COLOURS + 1, FCE);
    refused(0x4FC, VERTICES + 1, FCE);                   /* a part past the vertices */
    refused(0x6FC + 4, 2, FCE);                          /* a part past the triangles */
    refused(TRIANGLE_AT + 4, 4, FCE);                    /* a corner outside its part */
}

/* make_fce's car as High Stakes lays it out (FCE4): 0x2038 bytes of header, four-byte colours and its own part names. */
enum {
    HEAD4 = 0x2038, PARTS4 = 6, VERTEX4_AT = HEAD4, NORMAL4_AT = VERTEX4_AT + VERTICES * 12, TRIANGLE4_AT = NORMAL4_AT + VERTICES * 12,
    FCE4 = TRIANGLE4_AT + TRIANGLES * TRIANGLE
};

static void make_fce4(uint8_t *f)
{
    static const char *const names[PARTS4] = { ":HB", ":HLFW", ":MRRW", ":MB", ":OD", ":HLMW" };
    uint8_t old[FCE];
    make_fce(old);
    memset(f, 0, FCE4);
    le32(f, 0x00101014u), le32(f + 0x08, TRIANGLES), le32(f + 0x0C, VERTICES);
    le32(f + 0x14, VERTEX4_AT - HEAD4), le32(f + 0x18, NORMAL4_AT - HEAD4), le32(f + 0x1C, TRIANGLE4_AT - HEAD4);
    memcpy(f + 0x4C, old + 0x28, 12);
    memcpy(f + 0x58, old + 0x34, 4), memcpy(f + 0x5C, old + 0x38, 12);
    le32(f + 0x11C, PARTS4);
    memcpy(f + 0x120 + 12, old + 0xFC + 12, 12);
    memcpy(f + 0x420, old + 0x3FC, 8), memcpy(f + 0x520, old + 0x4FC, 8);
    memcpy(f + 0x620, old + 0x5FC, 8), memcpy(f + 0x720, old + 0x6FC, 8);
    le32(f + 0x820, 1);
    f[0x824] = 10, f[0x825] = 200, f[0x826] = 30, f[0x827] = 127;
    memcpy(f + 0xA28, "HWYN550", 7);
    for (int i = 0; i < PARTS4; i++) memcpy(f + 0xE28 + 64 * i, names[i], strlen(names[i]));
    memcpy(f + VERTEX4_AT, old + VERTEX_AT, FCE - VERTEX_AT);
}

static void test_mesh4(void)
{
    uint8_t f[FCE4];
    make_fce4(f);
    lef(f + TRIANGLE4_AT + 44, 0.25f);                   /* the first corner's V, counted from the picture's other edge than NFS III's */
    Nfs3Car car;
    ExchangeError err = { { 0 } };
    CHECK(nfs3_fce_read(f, sizeof f, &car, &err));
    CHECK_EQ_INT(car.n_vertices, VERTICES);
    CHECK_EQ_INT(car.n_triangles, TRIANGLES);
    CHECK_EQ_INT(car.n_parts, PARTS4);
    CHECK(car.high_stakes);
    CHECK(!car.tga_mark_wrong);
    CHECK_EQ_INT(car.n_dummies, 1);
    CHECK_EQ_INT(car.n_colours, 1);
    if (car.n_parts == PARTS4 && car.vertices != NULL && car.triangles != NULL) {
        /* the body and the four-wheeled parts take NFS III's names, so one importer serves both games; a truck's middle wheel stays
         * out of the four */
        CHECK(strcmp(car.parts[0].name, "high body") == 0);
        CHECK(strcmp(car.parts[1].name, "wheel HLFW") == 0);
        CHECK(strcmp(car.parts[2].name, "medium wheel MRRW") == 0);
        CHECK(strcmp(car.parts[3].name, "medium body") == 0);
        CHECK(strcmp(car.parts[4].name, ":OD") == 0);
        CHECK(strcmp(car.parts[5].name, ":HLMW") == 0);
        CHECK_EQ_INT(car.parts[1].first_vertex, 4);
        CHECK_EQ_INT(car.parts[1].triangles, 1);
        CHECK(car.parts[1].centre[0] == -1.0f && car.parts[1].centre[2] == 2.0f);
        CHECK(car.vertices[5][0] == 5.0f && car.normals[5][1] == 1.0f);
        CHECK_EQ_INT(car.triangles[1].v[2], 3);
        CHECK_EQ_INT((int)car.triangles[1].flags, 8);
        CHECK(strcmp(car.dummies[0].name, "HWYN550") == 0 && car.dummies[0].at[2] == 2.5f);
        CHECK(car.half[2] == 2.5f);
        CHECK_EQ_INT(car.primary[0].hue, 10);
        CHECK_EQ_INT(car.primary[0].saturation, 200);
        CHECK_EQ_INT(car.primary[0].brightness, 30);
        CHECK_EQ_INT(car.primary[0].transparency, 127);
        CHECK(car.triangles[0].t[0] == 0.75f && car.triangles[0].t[1] == 0.5f && car.triangles[0].u[1] == 0.25f);
    }
    nfs3_car_free(&car);
}

static void refused4(size_t at, uint32_t value, size_t size)
{
    uint8_t f[FCE4];
    make_fce4(f);
    le32(f + at, value);
    Nfs3Car car;
    ExchangeError err = { { 0 } };
    CHECK(!nfs3_fce_read(f, size, &car, &err));
    CHECK(err.message[0] != '\0');
    CHECK(car.vertices == NULL && car.triangles == NULL && car.n_vertices == 0);
}

static void test_broken4(void)
{
    refused4(0x08, TRIANGLES, HEAD4 - 1);                /* cut inside the header */
    refused4(0x08, TRIANGLES, FCE4 - 1);                 /* cut inside the triangles */
    refused4(0x0C, 0xffffffffu, FCE4);
    refused4(0x14, 0xfffffff0u, FCE4);                   /* a table outside the file */
    refused4(0x11C, NFS3_PARTS + 1, FCE4);
    refused4(0x58, NFS3_DUMMIES + 1, FCE4);
    refused4(0x820, NFS3_COLOURS + 1, FCE4);
    refused4(0x520, VERTICES + 1, FCE4);                 /* a part past the vertices */
    refused4(0x720 + 4, 2, FCE4);                        /* a part past the triangles */
    refused4(TRIANGLE4_AT + 4, 4, FCE4);                 /* a corner outside its part */
}

static void test_carp(void)
{
    double v[16];
    const uint8_t *text = (const uint8_t *)CARP;
    const size_t n = sizeof CARP - 1;
    CHECK_EQ_INT(nfs3_carp_values(text, n, 2, v, 16), 1);
    CHECK(v[0] == 1500.0);
    CHECK_EQ_INT(nfs3_carp_values(text, n, 8, v, 16), 8);
    CHECK(v[0] == -3.5 && v[7] == 1.0);
    CHECK_EQ_INT(nfs3_carp_values(text, n, 8, v, 2), 8);
    CHECK_EQ_INT(nfs3_carp_values(text, n, 9, v, 16), 0);
    CHECK_EQ_INT(nfs3_carp_values(text, 0, 2, v, 16), 0);
}

static void test_archive(void)
{
    uint8_t f[FCE], viv[FCE + 512];
    make_fce(f);
    const size_t n = make_viv(viv, sizeof viv, f, sizeof f);
    const uint8_t *member = NULL;
    size_t length = 0;
    CHECK(psx_bigf_member(viv, n, "car.fce", &member, &length));
    CHECK_EQ_INT((int)length, FCE);
}

/* DIR/disc (GameData/CarModel/TEST/Car.viv and a broken BAD/Car.viv) and DIR/disc.iso with the same */
/* High Stakes' car of make_full_viv: its mesh, fedata and curve, and paint under alpha 223; no car.bnk, but careng.bnk (its patches 0 and 1
 * empty) and ocareng.bnk */
static size_t make_hs_viv(uint8_t *v, size_t cap)
{
    static uint8_t fce[0x2038 + FULL_FCE], tga[TGA], eng[2048], own[BANK], other[BANK];
    make_bank(own, 0), make_bank(other, 0);
    le32(own + 20, 0), le32(own + 24, 0);
    const size_t fce_size = make_full_fce4(fce);
    le32(fce + 0x2038 + (FULL_TRIANGLE_AT - HEAD) + 28, 0x2a);   /* the body's first triangle is a window */
    make_tga(tga);
    for (int i = 0; i < 16 * 8; i++) tga[18 + 4 * i + 3] = 223;
    static const char *const COLOURS[] = { "Scarlet", "Sea Blue" };
    const size_t eng_size = build_fedata_hs(eng, "Made Up Stakes", COLOURS, 2);
    const char *names[] = { "car.fce", "carp.txt", "car00.tga", "fedata.eng", "careng.bnk", "ocareng.bnk" };
    const void *data[] = { fce, FULL_CARP, tga, eng, own, other };
    const size_t sizes[] = { fce_size, sizeof FULL_CARP - 1, sizeof tga, eng_size, sizeof own, sizeof other };
    return make_archive(v, cap, 6, names, data, sizes);
}

/* a High Stakes traffic car: no fedata (the disc gives it no name) and no sounds */
static size_t make_hs_traffic_viv(uint8_t *v, size_t cap)
{
    static uint8_t fce[0x2038 + FULL_FCE], tga[TGA];
    const size_t fce_size = make_full_fce4(fce);
    make_tga(tga);
    for (int i = 0; i < 16 * 8; i++) tga[18 + 4 * i + 3] = 223;
    const char *names[] = { "car.fce", "carp.txt", "car00.tga" };
    const void *data[] = { fce, FULL_CARP, tga };
    const size_t sizes[] = { fce_size, sizeof FULL_CARP - 1, sizeof tga };
    return make_archive(v, cap, 3, names, data, sizes);
}

/* hs/ and hs.iso: a High Stakes disc with four cars (P911, which is not a numbered police car, the Pursuit PCAM
 * and PFIR, Pontiac's Firebird: a P that is no police), a traffic car, a police car and
 * the helicopter's folder, which holds no car */
static int write_hs_disc(const char *dir)
{
    static const char *const FOLDERS[] = { "hs", "hs/Data", "hs/Data/Cars", "hs/Data/Cars/STAK", "hs/Data/Cars/P911", "hs/Data/Cars/PCAM", "hs/Data/Cars/PFIR", "hs/Data/Cars/TRAFFIC",
                                           "hs/Data/Cars/TRAFFIC/PICKUP", "hs/Data/Cars/TRAFFIC/CHOPPERS", "hs/Data/Cars/TRAFFIC/CHOPPERS/0000",
                                           "hs/Data/Cars/TRAFFIC/Pursuit", "hs/Data/Cars/TRAFFIC/Pursuit/SUV" };
    char path[1024];
    for (size_t i = 0; i < sizeof FOLDERS / sizeof FOLDERS[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, FOLDERS[i]);
        if (make_dir(path) != 0) return 0;
    }
    static uint8_t viv[FULL_FCE + TGA + 2 * BANK + 8192], other[FULL_FCE + TGA + 8192];
    const size_t n = make_hs_viv(viv, sizeof viv), other_n = make_hs_traffic_viv(other, sizeof other);
    if (n == 0 || other_n == 0) return 0;
    static const char *const CARS[] = { "STAK", "P911", "PCAM", "PFIR", "TRAFFIC/PICKUP", "TRAFFIC/Pursuit/SUV" };
    for (int i = 0; i < 6; i++) {
        snprintf(path, sizeof path, "%s/hs/Data/Cars/%s/Car.viv", dir, CARS[i]);
        FILE *to = fopen(path, "wb");
        if (to == NULL) return 0;
        const int ok = fwrite(i < 4 ? viv : other, 1, i < 4 ? n : other_n, to) == (i < 4 ? n : other_n);
        if (fclose(to) != 0 || !ok) return 0;
    }
    const IsoBuildFile files[] = { { "DATA/CARS/STAK/CAR.VIV", viv, n }, { "DATA/CARS/P911/CAR.VIV", viv, n }, { "DATA/CARS/PCAM/CAR.VIV", viv, n }, { "DATA/CARS/PFIR/CAR.VIV", viv, n },
                                   { "DATA/CARS/TRAFFIC/CHOPPERS/0000/CAR.VIV", other, other_n }, { "DATA/CARS/TRAFFIC/PICKUP/CAR.VIV", other, other_n },
                                   { "DATA/CARS/TRAFFIC/PURSUIT/SUV/CAR.VIV", other, other_n } };
    snprintf(path, sizeof path, "%s/hs.iso", dir);
    return iso_build(path, files, (int)(sizeof files / sizeof files[0]));
}

/* dash/: a disc of cars for `nfs3 dash`: F355 with a dashboard (packed, as the disc keeps it), MERC and DIGI with digital ones, NODA with none, and LCOP
 * and PELN, police cars */
static int write_dash_disc(const char *dir)
{
    static const char *const FOLDERS[] = { "dash", "dash/GameData", "dash/GameData/CarModel", "dash/GameData/CarModel/F355", "dash/GameData/CarModel/MERC",
                                           "dash/GameData/CarModel/NODA", "dash/GameData/CarModel/LCOP",
                                           "dash/GameData/CarModel/PELN", "dash/GameData/CarModel/DIGI" };
    char path[1024];
    for (size_t i = 0; i < sizeof FOLDERS / sizeof FOLDERS[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, FOLDERS[i]);
        if (make_dir(path) != 0) return 0;
    }
    static const int32_t none[12][2];
    static const char *const CARS[] = { "F355", "MERC", "NODA", "LCOP", "PELN", "DIGI" };
    int ok = 1;
    for (int c = 0; ok && c < 6; c++) {
        size_t size = 0, packed_size = 0, n = 0;
        uint8_t *bank = dash_bank(c == 1 || c == 5 ? none : DASH_PAIRS, &size), *packed = malloc(qfs_compress_bound(size)), *viv = NULL;
        ok = bank != NULL && packed != NULL && qfs_compress(bank, size, packed, qfs_compress_bound(size), &packed_size) == QFS_OK &&
             (viv = malloc(packed_size + 512)) != NULL;
        if (ok) {
            const char *names[] = { c == 2 ? "carp.txt" : "dash.qfs" };
            const void *data[] = { packed };
            const size_t sizes[] = { packed_size };
            n = make_archive(viv, packed_size + 512, 1, names, data, sizes);
            snprintf(path, sizeof path, "%s/dash/GameData/CarModel/%s/Car.viv", dir, CARS[c]);
            FILE *to = fopen(path, "wb");
            ok = n > 0 && to != NULL && fwrite(viv, 1, n, to) == n;
            if (to != NULL && fclose(to) != 0) ok = 0;
        }
        free(bank), free(packed), free(viv);
    }
    return ok;
}

/* hsdash/: High Stakes cars with a cabin in 3D: BMW5 and BCAM, STAK whose dials' ends are not known, and MCF1 with a digital speedometer */
static int write_cabin_disc(const char *dir)
{
    static const char *const FOLDERS[] = { "hsdash", "hsdash/Data", "hsdash/Data/Cars", "hsdash/Data/Cars/BMW5", "hsdash/Data/Cars/STAK",
                                           "hsdash/Data/Cars/PELN", "hsdash/Data/Cars/BCAM", "hsdash/Data/Cars/MCF1" };
    static const char *const PARTS[HS_PARTS] = { ":F :L dash", ":F_W wheel", ":F_RPM (0.0 to 0.5)", ":F_MPH (0.0 to 0.75)" };
    char path[1024];
    for (size_t i = 0; i < sizeof FOLDERS / sizeof FOLDERS[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, FOLDERS[i]);
        if (make_dir(path) != 0) return 0;
    }
    size_t mesh_size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(PARTS, &mesh_size), *picture = hs_picture(&picture_size);
    static uint8_t viv[0x2038 + 4096];
    const char *names[] = { "dash.fce", "dash00.tga" };
    const void *data[] = { mesh, picture };
    const size_t sizes[] = { mesh_size, picture_size };
    const size_t n = make_archive(viv, sizeof viv, 2, names, data, sizes);
    int ok = n > 0;
    for (int c = 0; ok && c < 5; c++) {
        snprintf(path, sizeof path, "%s/%s/Car.viv", dir, FOLDERS[3 + c]);
        FILE *to = fopen(path, "wb");
        ok = to != NULL && fwrite(viv, 1, n, to) == n;
        if (to != NULL && fclose(to) != 0) ok = 0;
    }
    free(mesh), free(picture);
    return ok;
}

static int write_disc(const char *dir)
{
    if (!write_dash_disc(dir) || !write_hs_disc(dir) || !write_cabin_disc(dir)) return 0;
    uint8_t f[FCE], viv[FCE + 512];
    make_fce(f);
    const size_t n = make_viv(viv, sizeof viv, f, sizeof f);
    static const char *const FOLDERS[] = { "disc", "disc/GameData", "disc/GameData/CarModel", "disc/GameData/CarModel/TEST", "disc/GameData/CarModel/BAD", "disc/GameData/CarModel/TRAFFIC",
                                          "disc/GameData/CarModel/TRAFFIC/0003", "disc/GameData/CarModel/TRAFFIC/Pursuit", "disc/GameData/CarModel/TRAFFIC/Pursuit/0001",
                                          "disc/GameData/CarModel/FULL", "disc/FeData", "disc/FeData/Art", "disc/FeData/Art/Showcase" };
    char path[1024];
    for (size_t i = 0; i < sizeof FOLDERS / sizeof FOLDERS[0]; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, FOLDERS[i]);
        if (make_dir(path) != 0) return 0;
    }
    /* FULL keeps its dashboard too, as the disc's cars do */
    size_t board_size = 0, dash_size = 0;
    uint8_t *board = dash_bank(DASH_PAIRS, &board_size), *dash = board != NULL ? malloc(qfs_compress_bound(board_size)) : NULL;
    const int dashed = dash != NULL && qfs_compress(board, board_size, dash, qfs_compress_bound(board_size), &dash_size) == QFS_OK;
    static uint8_t full[FULL_FCE + TGA + BANK + 65536];
    const size_t full_n = dashed ? make_full_viv(full, sizeof full, 0, dash, dash_size) : 0;
    free(board), free(dash);
    static uint8_t traffic[sizeof full], police[sizeof full];
    const size_t traffic_n = make_full_viv(traffic, sizeof traffic, 1, NULL, 0),
                 police_n = make_full_viv(police, sizeof police, 2, NULL, 0);
    if (full_n == 0 || traffic_n == 0 || police_n == 0) return 0;
    const struct { const char *name; const void *data; size_t size; } out[] = { { "TEST", viv, n }, { "BAD", "junk", 4 }, { "FULL", full, full_n },
                                                                        { "TRAFFIC/0003", traffic, traffic_n }, { "TRAFFIC/Pursuit/0001", police, police_n } };
    for (int i = 0; i < 5; i++) {
        snprintf(path, sizeof path, "%s/disc/GameData/CarModel/%s/Car.viv", dir, out[i].name);
        FILE *to = fopen(path, "wb");
        if (to == NULL) return 0;
        const int ok = fwrite(out[i].data, 1, out[i].size, to) == out[i].size;
        if (fclose(to) != 0 || !ok) return 0;
    }
    /* the showroom's slides of FULL: the first packed as the disc's are, the second not */
    static uint8_t slide[SLIDE_MAX], packed[SLIDE_MAX * 2];
    build_slide(slide);
    size_t packed_size = 0;
    if (qfs_compress(slide, sizeof slide, packed, sizeof packed, &packed_size) != QFS_OK) return 0;
    for (int i = 1; i <= 2; i++) {
        snprintf(path, sizeof path, "%s/disc/FeData/Art/Showcase/SlFull0%d.qfs", dir, i);
        FILE *to = fopen(path, "wb");
        if (to == NULL) return 0;
        const size_t n_slide = i == 1 ? packed_size : sizeof slide;
        const int ok = fwrite(i == 1 ? packed : slide, 1, n_slide, to) == n_slide;
        if (fclose(to) != 0 || !ok) return 0;
    }
    const IsoBuildFile files[] = { { "GAMEDATA/CARMODEL/TEST/CAR.VIV", viv, n }, { "GAMEDATA/CARMODEL/BAD/CAR.VIV", "junk", 4 },
                                  { "GAMEDATA/CARMODEL/TRAFFIC/README", "a folder with no car of its own", 31 },
                                  { "GAMEDATA/CARMODEL/FULL/CAR.VIV", full, full_n },
                                  { "GAMEDATA/CARMODEL/TRAFFIC/0003/CAR.VIV", traffic, traffic_n },
                                  { "GAMEDATA/CARMODEL/TRAFFIC/PURSUIT/0001/CAR.VIV", police, police_n },
                                  { "FEDATA/ART/SHOWCASE/SLFULL01.QFS", packed, packed_size }, { "FEDATA/ART/SHOWCASE/SLFULL02.QFS", slide, sizeof slide } };
    snprintf(path, sizeof path, "%s/disc.iso", dir);
    return iso_build(path, files, (int)(sizeof files / sizeof files[0]));
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "write") == 0) return write_disc(argv[2]) ? 0 : 1;
    test_mesh();
    test_broken();
    test_mesh4();
    test_broken4();
    test_carp();
    test_archive();
    test_sound();
    return TEST_REPORT();
}
