/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The assembler of another game's dashboard into the game's cockpit files (core/formats/cockpit_make.c): the gear lever, the needles' marks and the
 * dials' places, on a made-up donor. */
#include "cockpit_donor.h"
#include "formats/cockpit_bank.h"
#include "formats/cockpit_make.h"
#include "formats/fam_image.h"

#include <math.h>

enum { MOST = 64 };

static uint8_t art[4 * SCREEN_W * SCREEN_H];

static void no_wheel(const void *ctx, uint8_t *rgba, int w, int h, int cx, int cy, int degrees)
{
    (void)ctx, (void)rgba, (void)w, (void)h, (void)cx, (void)cy, (void)degrees;
}

/* a dashboard with a light patch where the donor's lever stands, and two dials that end well under what a fast car shows */
static CockpitMake made_up(void)
{
    for (size_t i = 0; i < SCREEN_W * SCREEN_H; i++) art[4 * i] = 10, art[4 * i + 1] = 10, art[4 * i + 2] = 10, art[4 * i + 3] = 255;
    art[4 * (GATE_Y * SCREEN_W + GATE_X)] = 250;
    CockpitMake in = { 0 };
    in.screen = art, in.frame_x = 280, in.frame_y = 300, in.frame_w = 8, in.frame_h = 8, in.centre_x = 4, in.centre_y = 4, in.turn = no_wheel, in.kmh = 1;
    in.speedo = (CockpitDial){ 200, 200, 40, 135.0, 100.0, 270.0 };   /* 270 km/h at the end */
    in.tach = (CockpitDial){ 400, 200, 40, 135.0, 30.0, 240.0 };    /* 8000 rpm at the end */
    return in;
}

typedef struct {
    CockpitFiles files;
    ShpiDescEntry e[MOST];
    size_t n;
} Made;

static int make(const CockpitMake *in, Made *m)
{
    size_t size = 0;
    uint8_t *donor = donor_bank(&size);
    ExchangeError err = { { 0 } };
    memset(m, 0, sizeof *m);
    const int ok = cockpit_make(in, donor, size, &m->files, &err) && shpi_describe(m->files.fsh, m->files.fsh_size, m->e, MOST, &m->n, &err);
    free(donor);
    return ok;
}

/* the pixel of `name` at the lever's corner is the dashboard's own there */
static int own_cut(const Made *m, const char *name)
{
    const ShpiDescEntry *s = named(m->e, m->n, name), *dash = named(m->e, m->n, "dash");
    return s != NULL && dash != NULL && s->misc[2] == GATE_X && s->misc[3] == GATE_Y && s->data[0] == dash->data[GATE_Y * SCREEN_W + GATE_X] &&
           s->data[1] == dash->data[GATE_Y * SCREEN_W + GATE_X + 1];
}

static void no_lever_unless_asked(void)
{
    const CockpitMake in = made_up();
    Made m;
    CHECK_EQ_INT(make(&in, &m), 1);
    CHECK_EQ_INT(own_cut(&m, "gbak"), 1);
    CHECK_EQ_INT(own_cut(&m, "gate"), 1);
    CHECK(named(m.e, m.n, "lth1") == NULL);
    const ShpiDescEntry *gate = named(m.e, m.n, "gate");
    CHECK(gate != NULL && gate->tail_len >= 8 + 8 * 9);   /* the game reads the gate's points */
    cockpit_files_free(&m.files);
}

static void the_donors_lever_when_asked_on_the_own_dashboard(void)
{
    CockpitMake in = made_up();
    in.donor_lever = 1;
    Made m;
    CHECK_EQ_INT(make(&in, &m), 1);
    CHECK_EQ_INT(own_cut(&m, "gbak"), 1);
    CHECK_EQ_INT(own_cut(&m, "gate"), 0);
    CHECK(named(m.e, m.n, "lth1") != NULL);
    cockpit_files_free(&m.files);
}

/* mark `i` of a dial's points is at `degrees` */
static int mark_at(const ShpiDescEntry *s, const CockpitDial *d, int i, double degrees)
{
    size_t at = 0;
    while (s->tail[at] != 0x7c) at += (size_t)s->tail[at + 1];
    const uint8_t *p = s->tail + at + 8 + 8 * i;
    const int x = (int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24) + s->misc[2];
    const int y = (int32_t)((uint32_t)p[4] | (uint32_t)p[5] << 8 | (uint32_t)p[6] << 16 | (uint32_t)p[7] << 24) + s->misc[3];
    const double a = degrees * 3.14159265358979323846 / 180.0;
    return labs(x - lround(d->x + d->radius * cos(a))) <= 0 && labs(y - lround(d->y + d->radius * sin(a))) <= 0;
}

/* the game points the needle between two marks and reads the centre past the last: marks up to the format's 30 points, the needle held at the end */
static void the_needle_stays_at_the_end_past_it(void)
{
    for (int kmh = 0; kmh < 2; kmh++) {
        CockpitMake in = made_up();
        in.kmh = kmh;
        Made m;
        CHECK_EQ_INT(make(&in, &m), 1);
        const ShpiDescEntry *sped = named(m.e, m.n, "sped"), *tach = named(m.e, m.n, "tach");
        CHECK(sped != NULL && tach != NULL);
        if (sped != NULL && tach != NULL) {
            CHECK_EQ_INT(sped->tail[4], 30);
            CHECK_EQ_INT(tach->tail[4], 30);
            CHECK_EQ_INT(mark_at(sped, &in.speedo, 28, 135.0 + 270.0), 1);
            CHECK_EQ_INT(mark_at(tach, &in.tach, 28, 135.0 + 240.0), 1);
        }
        cockpit_files_free(&m.files);
    }
}

/* a cabin drawn with no mirror housing gets a dark one round the donor's mirror box, and a line of road round it: the game takes for the
 * mirror's piece what is drawn round the box, and a roof behind it would go along */
static void a_housing_round_the_mirror_when_asked(void)
{
    static const int AT[5][2] = { { 497, 60 }, { 550, 37 }, { 550, 82 }, { 602, 60 }, { 494, 60 } };
    for (int asked = 0; asked < 2; asked++) {
        CockpitMake in = made_up();
        for (int y = 30; y < 90; y++)
            for (int x = 480; x < 620; x++) art[4 * (y * SCREEN_W + x)] = art[4 * (y * SCREEN_W + x) + 1] = 200;   /* a roof behind */
        const int box[4] = { 500, 40, 600, 80 };
        in.mirror = box, in.mirror_frame = asked;
        Made m;
        CHECK_EQ_INT(make(&in, &m), 1);
        const ShpiDescEntry *dash = named(m.e, m.n, "dash");
        CHECK(dash != NULL);
        if (dash != NULL) {
            const uint8_t *p = dash->data, roof = p[60 * SCREEN_W + 485];
            for (int i = 0; i < 4; i++) {
                const uint8_t at = p[AT[i][1] * SCREEN_W + AT[i][0]];
                CHECK_EQ_INT(at != roof && at != FAM_TRANSPARENT, asked);      /* the housing */
            }
            CHECK_EQ_INT(p[AT[4][1] * SCREEN_W + AT[4][0]] == FAM_TRANSPARENT, asked);
            CHECK_EQ_INT(p[60 * SCREEN_W + 493] == roof, 1);                    /* the roof past it */
        }
        cockpit_files_free(&m.files);
    }
}

/* a digital dashboard: the figures the game draws the speed with, ours, seven segments of the lit colour on the dark one */
static void figures_when_asked(void)
{
    CockpitMake in = made_up();
    Made m;
    CHECK_EQ_INT(make(&in, &m), 1);
    CHECK(named(m.e, m.n, "num0") == NULL);
    cockpit_files_free(&m.files);
    in.figure_w = 10, in.figure_h = 18;
    in.figure_lit[0] = in.figure_lit[1] = in.figure_lit[2] = 240;
    CHECK_EQ_INT(make(&in, &m), 1);
    /* segments lit, by their middles: top, upper left, upper right, middle, lower left, lower right, bottom */
    static const int AT[7][2] = { { 5, 1 }, { 1, 5 }, { 8, 5 }, { 5, 9 }, { 1, 13 }, { 8, 13 }, { 5, 16 } };
    static const char *const SEGMENTS[11] = { "1110111", "0010010", "1011101", "1011011", "0111010", "1101011", "1101111", "1010010",
                                              "1111111", "1111011", "0000000" };
    static const char *const NAMES[11] = { "num0", "num1", "num2", "num3", "num4", "num5", "num6", "num7", "num8", "num9", "numb" };
    const ShpiDescEntry *blank = named(m.e, m.n, "numb"), *eight = named(m.e, m.n, "num8");
    CHECK(blank != NULL && eight != NULL && blank->data[0] != eight->data[1 * 10 + 5]);
    for (int i = 0; blank != NULL && eight != NULL && i < 11; i++) {
        const ShpiDescEntry *f = named(m.e, m.n, NAMES[i]);
        CHECK(f != NULL);
        if (f == NULL) continue;
        CHECK(f->width == 10 && f->height == 18);
        for (int seg = 0; seg < 7; seg++)
            CHECK_EQ_INT(f->data[AT[seg][1] * 10 + AT[seg][0]] != blank->data[0], SEGMENTS[i][seg] == '1');
    }
    cockpit_files_free(&m.files);
}

/* a rev bar: at rest, lit and red, one size, lit pixels apart from the rest's */
static void a_rev_bar_when_asked(void)
{
    CockpitMake in = made_up();
    Made m;
    CHECK_EQ_INT(make(&in, &m), 1);
    CHECK(named(m.e, m.n, "rpmd") == NULL);
    cockpit_files_free(&m.files);
    in.bar_w = 100, in.bar_h = 8;
    in.bar_lit[0] = 240, in.bar_lit[1] = 200;
    in.bar_red[0] = 240;
    in.bar_dark[0] = in.bar_dark[1] = in.bar_dark[2] = 24;
    CHECK_EQ_INT(make(&in, &m), 1);
    const ShpiDescEntry *d = named(m.e, m.n, "rpmd"), *l = named(m.e, m.n, "rpml"), *r = named(m.e, m.n, "rpmr");
    CHECK(d != NULL && l != NULL && r != NULL);
    if (d != NULL && l != NULL && r != NULL) {
        CHECK(d->width == 100 && d->height == 8 && l->width == 100 && l->height == 8 && r->width == 100 && r->height == 8);
        CHECK(l->data[0] != d->data[0] && r->data[0] != d->data[0] && r->data[0] != l->data[0]);
        CHECK(l->data[COCKPIT_BAR_SEGMENT] == r->data[COCKPIT_BAR_SEGMENT]);   /* the gap between two segments */
    }
    cockpit_files_free(&m.files);
}

static void a_dial_off_the_screen_is_refused(void)
{
    static const int AT[4][2] = { { 45, 200 }, { 595, 200 }, { 200, 45 }, { 200, 435 } };
    for (int i = 0; i < 4; i++) {
        CockpitMake in = made_up();
        (i & 1 ? &in.tach : &in.speedo)->x = AT[i][0];
        (i & 1 ? &in.tach : &in.speedo)->y = AT[i][1];
        Made m;
        CHECK_EQ_INT(make(&in, &m), 0);
        CHECK(m.files.fsh == NULL);
    }
}

/* the game reads the mirror's piece from the box: one off the picture, or turned inside out, is refused */
static void a_mirror_off_the_screen_is_refused(void)
{
    static const int BOXES[5][4] = { { -1, 40, 600, 80 }, { 500, 40, 641, 80 }, { 500, 440, 600, 481 }, { 600, 40, 500, 80 }, { 500, 80, 600, 80 } };
    for (int i = 0; i < 5; i++) {
        CockpitMake in = made_up();
        in.mirror = BOXES[i], in.mirror_frame = 1;
        Made m;
        CHECK_EQ_INT(make(&in, &m), 0);
        CHECK(m.files.fsh == NULL);
    }
}

/* another game's dashboard alone, with no CD car under it: every shape the game asks for is ours, and the mirror has a box and a frame of its own */
static void no_cd_car_under_it(void)
{
    const CockpitMake in = made_up();
    CockpitFiles c = { 0 };
    ShpiDescEntry e[MOST];
    size_t n = 0;
    ExchangeError err = { { 0 } };
    char why[96] = "";
    CHECK_EQ_INT(cockpit_make(&in, NULL, 0, &c, &err), 1);
    if (c.fsh == NULL) return;
    CHECK_EQ_INT(cockpit_bank_check(c.fsh, c.fsh_size, 0, why, sizeof why), 1);
    CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, MOST, &n, &err), 1);
    CHECK(named(e, n, "lth1") == NULL);
    const ShpiDescEntry *dash = named(e, n, "dash");
    CHECK(dash != NULL);
    if (dash != NULL) {   /* the mirror's frame: dark, beside the box's left edge */
        const uint8_t *p = dash->tail + 8;
        const int left = p[0] | p[1] << 8, top = p[4] | p[5] << 8;
        CHECK(left > 320 && top > 0);
        CHECK(dash->data[(top + 1) * SCREEN_W + left - 2] != 0xFF);
    }
    cockpit_files_free(&c);
}

/* a disc whose dashboard has a mirror of its own (NFS II SE): with no CD car under it the box is the art's, and nothing is drawn over its housing */
static void a_mirror_of_the_art_keeps_it_with_no_cd_car(void)
{
    static const int AT[5][2] = { { 497, 60 }, { 550, 37 }, { 550, 82 }, { 602, 60 }, { 494, 60 } };
    CockpitMake in = made_up();
    for (int y = 30; y < 90; y++)
        for (int x = 480; x < 620; x++) art[4 * (y * SCREEN_W + x)] = art[4 * (y * SCREEN_W + x) + 1] = 200;
    const int box[4] = { 500, 40, 600, 80 };
    in.mirror = box;
    CockpitFiles c = { 0 };
    ShpiDescEntry e[MOST];
    size_t n = 0;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(cockpit_make(&in, NULL, 0, &c, &err), 1);
    if (c.fsh == NULL) return;
    CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, MOST, &n, &err), 1);
    const ShpiDescEntry *dash = named(e, n, "dash");
    CHECK(dash != NULL);
    if (dash != NULL) {
        const uint8_t roof = dash->data[60 * SCREEN_W + 485];
        for (int i = 0; i < 5; i++) CHECK_EQ_INT(dash->data[AT[i][1] * SCREEN_W + AT[i][0]] == roof, 1);
    }
    cockpit_files_free(&c);
}

int main(void)
{
    a_mirror_of_the_art_keeps_it_with_no_cd_car();
    a_mirror_off_the_screen_is_refused();
    no_cd_car_under_it();
    no_lever_unless_asked();
    the_donors_lever_when_asked_on_the_own_dashboard();
    the_needle_stays_at_the_end_past_it();
    a_dial_off_the_screen_is_refused();
    figures_when_asked();
    a_rev_bar_when_asked();
    a_housing_round_the_mirror_when_asked();
    return TEST_REPORT();
}
