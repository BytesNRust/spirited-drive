/* SPDX-License-Identifier: GPL-3.0-or-later */
/* An NFS III car's dash.qfs read (core/formats/nfs3_dash.c) and made into the game's cockpit files, on a made-up bank. */
#include "cockpit_donor.h"
#include "formats/cockpit_bank.h"
#include "formats/fmm.h"
#include "formats/nfs3_dash.h"
#include "nfs3_dash_build.h"
#include "test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void reads_the_board_the_wheel_and_the_dials(void)
{
    size_t size = 0;
    uint8_t *bank = dash_bank(DASH_PAIRS, &size);
    Nfs3Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs3_dash_read(bank, size, &d, &err), 1);
    if (d.board != NULL && d.wheel != NULL) {
        CHECK_EQ_INT(d.board[3], 0);                                              /* RGBA: the road above */
        CHECK_EQ_INT(d.board[4 * (SCREEN_W * SCREEN_H - 1)], 200);                /* the red is first */
        CHECK_EQ_INT(d.wheel_w, DASH_WHEEL);
        CHECK_EQ_INT(d.pivot_x, 50);
        CHECK_EQ_INT(d.at_x, 320);
        CHECK_EQ_INT(d.at_y, 482);
        CHECK_EQ_INT(d.kmh, 0);
        CHECK_EQ_INT(d.speedo.x, 260);
        CHECK_EQ_INT(d.speedo.y, 404);
        CHECK_EQ_INT(d.speedo.radius, 28);
        CHECK_EQ_INT((int)lround(d.speedo.zero), 135);                            /* down left, clockwise from the right */
        CHECK_EQ_INT((int)lround(d.speedo.sweep), 270);                           /* round to down right */
        CHECK(fabs(d.speedo.per_100 - 270.0 * 100.0 / (200.0 * 1.609344)) < 0.01);   /* per 100 km/h of an mph dial */
        CHECK_EQ_INT(d.tach.x, 380);
        CHECK(fabs(d.tach.per_100 - 270.0 / 8.0) < 0.01);                         /* per 1000 rpm */
    }
    nfs3_dash_free(&d);
    free(bank);
}

static void refuses(const uint8_t *bank, size_t size, const char *word)
{
    Nfs3Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs3_dash_read(bank, size, &d, &err), 0);
    CHECK(strstr(err.message, word) != NULL);
    CHECK(d.board == NULL && d.wheel == NULL);
}

static void a_bank_it_cannot_use_is_refused(void)
{
    size_t size = 0;
    uint8_t *bank = dash_bank(DASH_PAIRS, &size);
    refuses(bank, size / 2, "cut short");
    refuses(bank, 10, "not a bank");
    bank[DASH_BOARD_AT + 4] = 0x40;                            /* 576 wide */
    refuses(bank, size, "640 x 480");
    free(bank);

    int32_t pairs[12][2];
    memcpy(pairs, DASH_PAIRS, sizeof pairs);
    pairs[2][0] = 700;                                    /* a needle off the screen */
    bank = dash_bank(pairs, &size);
    refuses(bank, size, "off the screen");
    free(bank);

    memset(pairs, 0, sizeof pairs);                       /* the digital ones have none */
    bank = dash_bank(pairs, &size);
    refuses(bank, size, "no needles");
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

static void the_needle_lands_on_the_painted_number_in_both_units(void)
{
    size_t donor_size = 0, size = 0;
    uint8_t *donor = donor_bank(&donor_size), *bank = dash_bank(DASH_PAIRS, &size);
    Nfs3Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs3_dash_read(bank, size, &d, &err), 1);
    for (int kmh = 0; kmh < 2 && d.board != NULL; kmh++) {
        CockpitFiles c = { 0 };
        char why[96] = "";
        CHECK_EQ_INT(nfs3_cockpit(&d, donor, donor_size, kmh, &c, &err), 1);
        if (c.fsh == NULL) break;
        CHECK_EQ_INT(cockpit_bank_check(c.fsh, c.fsh_size, 0, why, sizeof why), 1);
        CHECK_EQ_INT(fmm_check(c.fmm, c.fmm_size, SCREEN_W, SCREEN_H), 0);
        ShpiDescEntry e[64];
        size_t n = 0;
        CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 64, &n, &err), 1);
        const ShpiDescEntry *sped = named(e, n, "sped");
        CHECK(sped != NULL);
        if (sped != NULL) {
            /* the dial is in mph, 0 to 200 over 270 degrees from 135: 100 mph is straight up (270), 100 km/h (mark 5) is 62.1 mph */
            const double want = kmh ? 135.0 + 270.0 * 100.0 / 1.609344 / 200.0 : 270.0;
            CHECK(fabs(mark_angle(sped, kmh ? 5 : 10, &d.speedo) - want) < 3.0);
            CHECK(fabs(mark_angle(sped, 0, &d.speedo) - 135.0) < 3.0);
        }
        const ShpiDescEntry *wheel = named(e, n, "wstr");
        CHECK(wheel != NULL);
        if (wheel != NULL) {
            const int col = 320 - wheel->misc[2], row = 450 - wheel->misc[3];    /* 32 above the wheel's centre, still of the wheel */
            CHECK(col >= 0 && col < wheel->width && row >= 0 && row < wheel->height);
            CHECK(wheel->data[row * wheel->width + col] != 0xFF);
            CHECK_EQ_INT(wheel->data[0], 0xFF);
        }
        cockpit_files_free(&c);
    }
    nfs3_dash_free(&d);
    free(bank);
    free(donor);
}

/* a digital dashboard has no needles on its board: the figures and the rev counter are said by the caller */
static void a_digital_board_takes_figures_and_a_tach_given(void)
{
    int32_t pairs[12][2];
    memset(pairs, 0, sizeof pairs);
    size_t donor_size = 0, size = 0;
    uint8_t *donor = donor_bank(&donor_size), *bank = dash_bank(pairs, &size);
    const DashFigures figures = { .x = 300, .y = 370, .step = 13, .w = 12, .h = 18, .lit = { 20, 40, 20 }, .dark = { 120, 200, 120 } };
    const CockpitDial tach = { .x = 380, .y = 404, .radius = 28, .zero = 180, .per_100 = 22.5, .sweep = 180 };
    Nfs3Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs3_dash_read_digital(bank, size, &figures, &tach, &d, &err), 1);
    CHECK_EQ_INT(d.figures.x, 300);
    CHECK_EQ_INT(d.figures.step, 13);
    CHECK_EQ_INT(d.tach.x, 380);
    CockpitFiles c = { 0 };
    char why[96] = "";
    if (d.board != NULL && nfs3_cockpit(&d, donor, donor_size, 0, &c, &err)) {
        CHECK_EQ_INT(cockpit_bank_check(c.fsh, c.fsh_size, 1, why, sizeof why), 1);
        ShpiDescEntry e[64];
        size_t n = 0;
        CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 64, &n, &err), 1);
        const ShpiDescEntry *eight = named(e, n, "num8");
        /* the game brings to the screen only the box round each needle: the speedometer's holds all three figures */
        const ShpiDescEntry *box = named(e, n, "sped");
        CHECK(box != NULL && box->misc[2] <= 300 && box->misc[2] + box->width >= 300 + 2 * 13 + 12);
        CHECK(box != NULL && box->misc[3] <= 370 && box->misc[3] + box->height >= 370 + 18);
        /* uneven marks: 1000 rpm only 10 degrees past the zero, where even ones would put it 22.5 past */
        static const double TURN[3] = { 0, 10, 180 };
        const CockpitMarks marks = { TURN, 3, 1.0 };
        CockpitFiles uneven = { 0 };
        d.tach_marks = &marks;
        CHECK_EQ_INT(nfs3_cockpit(&d, donor, donor_size, 0, &uneven, &err), 1);
        CHECK(uneven.fsh != NULL && (uneven.fsh_size != c.fsh_size || memcmp(uneven.fsh, c.fsh, c.fsh_size) != 0));
        cockpit_files_free(&uneven);
        CHECK(eight != NULL && eight->width == 12 && eight->height == 18);
    } else
        CHECK(0);
    cockpit_files_free(&c);
    nfs3_dash_free(&d);
    free(bank);
    free(donor);
}

/* the picture to paint a wide version on: the board alone, in true colour, in the middle of 1344 x 576 */
static void the_wide_template_holds_the_board_at_its_place(void)
{
    size_t size = 0;
    uint8_t *bank = dash_bank(DASH_PAIRS, &size);
    Nfs3Dash d = { 0 };
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(nfs3_dash_read(bank, size, &d, &err), 1);
    uint8_t *art = d.board != NULL ? nfs3_dash_template(&d) : NULL;
    CHECK(art != NULL);
    if (art != NULL) {
        CHECK_EQ_INT(art[4 * (NFS3_ART_W * NFS3_ART_H - 1) + 3], 0);
        CHECK_EQ_INT(art[4 * ((96 + 479) * NFS3_ART_W + 352 + 639)], 200);
        CHECK_EQ_INT(art[4 * ((96 + 479) * NFS3_ART_W + 351) + 3], 0);
    }
    free(art);
    nfs3_dash_free(&d);
    free(bank);
}

int main(void)
{
    reads_the_board_the_wheel_and_the_dials();
    a_bank_it_cannot_use_is_refused();
    the_needle_lands_on_the_painted_number_in_both_units();
    the_wide_template_holds_the_board_at_its_place();
    a_digital_board_takes_figures_and_a_tach_given();
    return TEST_REPORT();
}
