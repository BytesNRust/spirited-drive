/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Gran Turismo 2 car reader on files made up here (nothing of a disc). */
#include "formats/gt2_model.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { CDO = 0x1000, CDP = 0x43A0 + 128 * 224 };

static uint8_t cdo[CDO], cdp[CDP];

static void le16(uint8_t *p, int v) { p[0] = (uint8_t)v, p[1] = (uint8_t)((unsigned)v >> 8); }

/* two levels: the near one with four vertices, a triangle, a quad, a textured triangle and a textured quad; the far one with a triangle.
 * Returns the file's length. */
static size_t make_cdo(void)
{
    memset(cdo, 0, sizeof cdo);
    le16(cdo + 8, 1);   /* not zero: the wheels start at 0x10 */
    size_t p = 0x10;
    for (int i = 0; i < 4; i++, p += 8) le16(cdo + p, i < 2 ? -4096 : 4096), le16(cdo + p + 2, 2048), le16(cdo + p + 4, i & 1 ? -2048 : 8192);
    p += 0x828;
    le16(cdo + p, 2), p += 28;
    for (int lod = 0; lod < 2; lod++) {
        const int near = lod == 0;
        le16(cdo + p, 4), le16(cdo + p + 2, 2), le16(cdo + p + 4, 1), le16(cdo + p + 6, near ? 1 : 0), p += 12;
        le16(cdo + p, near ? 1 : 0), le16(cdo + p + 2, near ? 1 : 0), p += 4 + 44 + 16;
        le16(cdo + p, near ? 17 : 16), p += 4;   /* 2^1 and 2^0 */
        for (int i = 0; i < 4; i++, p += 8) le16(cdo + p, 1024 * i), le16(cdo + p + 2, -512), le16(cdo + p + 4, 256);
        p += 4 * 2;
        const int counts[4] = { 1, near, near, near };
        for (int list = 0; list < 4; list++)
            for (int f = 0; f < counts[list]; f++) {
                const uint8_t corner[4] = { 0, 1, 2, 3 };
                memcpy(cdo + p, corner, 4), le16(cdo + p + 4, 32 + 17), p += 16;
                if (list < 2) continue;
                cdo[p] = 10, cdo[p + 1] = 20, le16(cdo + p + 2, 3 << 4 | 2);   /* palette 3 + 2 */
                cdo[p + 4] = 30, cdo[p + 5] = 40, cdo[p + 8] = 50, cdo[p + 9] = 60, cdo[p + 10] = 70, cdo[p + 11] = 80;
                p += 12;
            }
    }
    return p;
}

static void make_cdp(void)
{
    memset(cdp, 0, sizeof cdp);
    le16(cdp, 2);
    le16(cdp + 0x20 + 2 * (16 * 5 + 1), 0x7C1F);           /* paint 0, palette 5, colour 1 */
    le16(cdp + 0x20 + 0x240 + 2 * (16 * 15 + 15), 0x1234); /* paint 1's last */
    cdp[0x43A0] = 0x21, cdp[CDP - 1] = 0xF0;
}

static int near_to(float a, double b) { return fabs((double)a - b) < 1e-6; }

int main(void)
{
    ExchangeError err = { { 0 } };
    Gt2Mesh m;
    const size_t len = make_cdo();
    CHECK(gt2_mesh_read(cdo, len, &m, &err));
    CHECK(m.n_lods == 2);
    if (m.n_lods == 2) {
        CHECK(near_to(m.wheels[0][0], -1) && near_to(m.wheels[2][0], 1) && near_to(m.wheels[0][1], 0.5) && near_to(m.wheels[0][2], 2) &&
              near_to(m.wheels[1][2], -0.5));
        const Gt2Lod *near = &m.lods[0], *far = &m.lods[1];
        CHECK(near->n_vertices == 4 && near->n_faces == 4 && far->n_vertices == 4 && far->n_faces == 1);
        CHECK(near_to(near->vertices[1][0], 0.5) && near_to(near->vertices[1][1], -0.25) && near_to(far->vertices[1][0], 0.25));
        CHECK(near->faces[0].corners == 3 && !near->faces[0].textured && near->faces[1].corners == 4 && near->faces[0].order == 17);
        const Gt2Face *q = &near->faces[3];
        CHECK(q->textured && q->corners == 4 && q->palette == 5 && q->v[3] == 3);
        CHECK(q->u[0] == 10 && q->t[0] == 20 && q->u[1] == 30 && q->t[1] == 40 && q->u[2] == 50 && q->t[2] == 60 && q->u[3] == 70 && q->t[3] == 80);
        CHECK(near->faces[2].textured && near->faces[2].corners == 3);
    }
    gt2_mesh_free(&m);

    /* cut short anywhere, it is refused */
    int refused = 1;
    for (size_t n = 0; n < len; n += 7) {
        uint8_t *cut = malloc(n + 1);
        memcpy(cut, cdo, n);
        refused &= !gt2_mesh_read(cut, n, &m, &err);
        free(cut);
    }
    CHECK(refused);
    make_cdo();
    cdo[0x10 + 32 + 0x828] = 9;   /* more levels than a car has */
    CHECK(!gt2_mesh_read(cdo, len, &m, &err));
    make_cdo();
    size_t first_face = 0x10 + 32 + 0x828 + 28 + 12 + 64 + 4 + 4 * 8 + 2 * 4;
    cdo[first_face] = 4;   /* a corner that is no vertex */
    CHECK(!gt2_mesh_read(cdo, len, &m, &err) && err.message[0] != '\0');

    static Gt2Picture pic;
    make_cdp();
    CHECK(gt2_picture_read(cdp, CDP, &pic, &err));
    CHECK(pic.n_paints == 2 && pic.palettes[0][5][1] == 0x7C1F && pic.palettes[1][15][15] == 0x1234);
    CHECK(pic.sheet[0][0] == 1 && pic.sheet[0][1] == 2 && pic.sheet[223][254] == 0 && pic.sheet[223][255] == 15);
    CHECK(!gt2_picture_read(cdp, CDP - 1, &pic, &err));
    le16(cdp, 0);
    CHECK(!gt2_picture_read(cdp, CDP, &pic, &err));
    le16(cdp, 40);
    CHECK(!gt2_picture_read(cdp, CDP, &pic, &err));

    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
