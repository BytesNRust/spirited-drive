/* SPDX-License-Identifier: GPL-3.0-or-later */
/* An NFS II SE dashboard bank read (core/formats/nfs2_dash.c) and made into the game's cockpit files, on a made-up bank. */
#include "cockpit_donor.h"
#include "formats/cockpit_bank.h"
#include "formats/fmm.h"
#include "formats/nfs2_dash.h"
#include "nfs2_dash_build.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AT(rgba, x, y) ((rgba) + 4 * ((size_t)(y) * SCREEN_W + (size_t)(x)))

static void reads_the_board_the_mirror_and_the_dials(void)
{
    size_t size = 0;
    uint8_t *bank = nfs2_dash_bank(0, &size);
    Nfs2Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs2_dash_read(bank, size, &d, &err), 1);
    if (d.board != NULL) {
        CHECK_EQ_INT(AT(d.board, 0, 0)[3], 0);
        CHECK_EQ_INT(AT(d.board, 0, 300)[0], 200);                      /* RGBA: the red is first */
        CHECK_EQ_INT(AT(d.board, 502, 45)[0], 150);                     /* the mirror's frame is painted on the board */
        CHECK_EQ_INT(AT(d.board, 502, 40)[3], 0);                       /* but not its clear corner */
        CHECK_EQ_INT(AT(d.board, 550, 60)[3], 0);                       /* and its glass shows what is behind */
        CHECK_EQ_INT(d.mirror[0], 505);
        CHECK_EQ_INT(d.mirror[1], 45);
        CHECK_EQ_INT(d.mirror[2], 595);
        CHECK_EQ_INT(d.mirror[3], 75);
        CHECK_EQ_INT(d.tach.x, 380);
        CHECK_EQ_INT(d.tach.y, 404);
        CHECK_EQ_INT(d.tach.radius, 30);
        CHECK_EQ_INT((int)lround(d.tach.zero), 135);
        CHECK_EQ_INT((int)lround(d.tach.sweep), 225);
        CHECK_EQ_INT(d.tach_marks, 5);
        CHECK_EQ_INT((int)lround(d.tach_turn[1]), 25);
        CHECK_EQ_INT(d.speedo.x, 260);
        CHECK_EQ_INT(d.speedo_marks, 4);
        CHECK_EQ_INT((int)lround(d.speedo_turn[2]), 135);
    }
    nfs2_dash_free(&d);
    free(bank);
}

static void refuses(const uint8_t *bank, size_t size, const char *word)
{
    Nfs2Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs2_dash_read(bank, size, &d, &err), 0);
    CHECK(strstr(err.message, word) != NULL);
    CHECK(d.board == NULL && d.postures == NULL);
}

static void a_bank_it_cannot_use_is_refused(void)
{
    size_t size = 0;
    uint8_t *bank = nfs2_dash_bank(0, &size);
    refuses(bank, size / 2, "cut short");
    refuses(bank, 10, "not a");
    memcpy(bank + 16 + 8 * 4, "zzzz", 4);                     /* a posture missing */
    refuses(bank, size, "12cc");
    free(bank);
    bank = nfs2_dash_bank(1, &size);
    refuses(bank, size, "no needles");
    free(bank);
}

static void the_body_in_green_takes_the_cars_colour(void)
{
    size_t size = 0;
    uint8_t *bank = nfs2_dash_bank(0, &size);
    Nfs2Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs2_dash_read(bank, size, &d, &err), 1);
    if (d.board != NULL) {
        const uint8_t red[3] = { 250, 100, 0 };
        nfs2_dash_paint(&d, red);
        CHECK_EQ_INT(AT(d.board, 0, 475)[0], 200);             /* 204 of 255 of the colour */
        CHECK_EQ_INT(AT(d.board, 0, 475)[1], 80);
        CHECK_EQ_INT(AT(d.board, 0, 475)[2], 0);
        CHECK_EQ_INT(AT(d.board, 0, 300)[1], 0);               /* the rest stays */
    }
    nfs2_dash_free(&d);
    free(bank);
}

/* where the needle points at mark `i` of a shape's points, in degrees clockwise from the right */
static double mark_angle(const ShpiDescEntry *dial, int i, const CockpitDial *d)
{
    const uint8_t *p = dial->tail + 8 + 8 * i;
    const int x = dial->misc[2] + (int16_t)(p[0] | p[1] << 8), y = dial->misc[3] + (int16_t)(p[4] | p[5] << 8);
    const double a = atan2(y - d->y, x - d->x) * 180.0 / 3.14159265358979323846;
    return a < 0 ? a + 360.0 : a;
}

static int green_at(const ShpiDescEntry *wheel)
{
    for (int x = 0; x < wheel->width; x++)
        if (wheel->data[(N2_WHEEL_Y + 15 - wheel->misc[3]) * wheel->width + x] != 0xFF) return x + wheel->misc[2] - N2_WHEEL_X;   /* the block's row */
    return -1;
}

static void the_cockpit_has_the_discs_postures_and_uneven_marks(void)
{
    size_t donor_size = 0, size = 0;
    uint8_t *donor = donor_bank(&donor_size), *bank = nfs2_dash_bank(0, &size);
    Nfs2Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs2_dash_read(bank, size, &d, &err), 1);
    for (int kmh = 0; kmh < 2 && d.board != NULL; kmh++) {
        CockpitFiles c = { 0 };
        char why[96] = "";
        CHECK_EQ_INT(nfs2_cockpit(&d, donor, donor_size, kmh, &c, &err), 1);
        if (c.fsh == NULL) break;
        CHECK_EQ_INT(cockpit_bank_check(c.fsh, c.fsh_size, 0, why, sizeof why), 1);
        CHECK_EQ_INT(fmm_check(c.fmm, c.fmm_size, SCREEN_W, SCREEN_H), 0);
        ShpiDescEntry e[64];
        size_t n = 0;
        CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 64, &n, &err), 1);
        const ShpiDescEntry *tach = named(e, n, "tach"), *sped = named(e, n, "sped");
        CHECK(tach != NULL && sped != NULL);
        if (tach != NULL && sped != NULL) {
            CHECK(fabs(mark_angle(tach, 0, &d.tach) - 135.0) < 3.0);
            CHECK(fabs(mark_angle(tach, 1, &d.tach) - (135.0 + 25.0 * 1.024)) < 3.0);   /* 1024 rpm: just past the 1000's mark */
            CHECK(fabs(mark_angle(tach, 10, &d.tach) - 0.0) < 3.0 || fabs(mark_angle(tach, 10, &d.tach) - 360.0) < 3.0);   /* past the last: stays on it */
            /* mark 3 is 60 km/h (the dial's second mark, 270 is at 60) or 30 mph, 48.28 km/h: 180 + 90 * 18.28 / 30 */
            CHECK(fabs(mark_angle(sped, 3, &d.speedo) - (kmh ? 270.0 : 180.0 + 90.0 * (48.279 - 30.0) / 30.0)) < 3.0);
        }
        const ShpiDescEntry *straight = named(e, n, "wstr"), *left = named(e, n, "wl06"), *right = named(e, n, "wr45");
        CHECK(straight != NULL && left != NULL && right != NULL);
        if (straight != NULL && left != NULL && right != NULL) {
            CHECK_EQ_INT(green_at(straight), 0);
            CHECK_EQ_INT(green_at(left), 15);
            CHECK_EQ_INT(green_at(right), 150);
        }
        cockpit_files_free(&c);
    }
    nfs2_dash_free(&d);
    free(bank);
    free(donor);
}

/* the disc's F355 has its mirror against the screen's right side: the game takes a box whose far corner is on the screen */
static void a_mirror_against_the_edge_is_still_taken(void)
{
    size_t donor_size = 0, size = 0;
    uint8_t *donor = donor_bank(&donor_size), *bank = nfs2_dash_bank(0, &size);
    const uint8_t *entry = bank + 16 + 8 + 4;
    uint8_t *mirr = bank + (entry[0] | entry[1] << 8 | (size_t)entry[2] << 16);
    mirr[12] = 545 & 0xFF, mirr[13] = 545 >> 8;               /* its glass reaches column 640 */
    Nfs2Dash d = { 0 };
    CockpitFiles c = { 0 };
    ExchangeError err = { { 0 } };
    char why[96] = "";
    CHECK_EQ_INT(nfs2_dash_read(bank, size, &d, &err), 1);
    if (d.board != NULL) {
        CHECK_EQ_INT(d.mirror[2], 639);
        CHECK_EQ_INT(nfs2_cockpit(&d, donor, donor_size, 0, &c, &err), 1);
        if (c.fsh != NULL) CHECK_EQ_INT(cockpit_bank_check(c.fsh, c.fsh_size, 0, why, sizeof why), 1);
    }
    cockpit_files_free(&c);
    nfs2_dash_free(&d);
    free(bank);
    free(donor);
}

/* the picture to paint a wide version on: the board alone, in true colour, in the middle of 1344 x 576 */
static void the_wide_template_holds_the_board_at_its_place(void)
{
    size_t size = 0;
    uint8_t *bank = nfs2_dash_bank(0, &size);
    Nfs2Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs2_dash_read(bank, size, &d, &err), 1);
    uint8_t *art = d.board != NULL ? nfs2_dash_template(&d) : NULL;
    CHECK(art != NULL);
    if (art != NULL) {
        CHECK_EQ_INT(art[4 * ((96 + 300) * NFS2_ART_W + 352)], 200);
        CHECK_EQ_INT(art[4 * ((96 + 300) * NFS2_ART_W + 351) + 3], 0);
    }
    free(art);
    nfs2_dash_free(&d);
    free(bank);
}

int main(void)
{
    reads_the_board_the_mirror_and_the_dials();
    a_bank_it_cannot_use_is_refused();
    the_body_in_green_takes_the_cars_colour();
    the_cockpit_has_the_discs_postures_and_uneven_marks();
    a_mirror_against_the_edge_is_still_taken();
    the_wide_template_holds_the_board_at_its_place();
    return TEST_REPORT();
}
