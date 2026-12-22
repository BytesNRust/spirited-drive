/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game's cockpit files made of a PS1 dashboard and a donor's (core/formats/od1_cockpit.c), on made-up pictures. */
#include "formats/cockpit_bank.h"
#include "formats/fmm.h"
#include "formats/od1_cockpit.h"
#include "formats/shpi_build.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SCREEN_W = 640, SCREEN_H = 480 };

/* a points record: its header, the count, then the places */
static size_t points_record(uint8_t *at, int count)
{
    memset(at, 0, 8 + 8 * (size_t)count);
    at[0] = 0x7c, at[4] = (uint8_t)count;
    for (int i = 0; i < count; i++) at[8 + 8 * i] = (uint8_t)(10 + i), at[12 + 8 * i] = 20;
    return 8 + 8 * (size_t)count;
}

/* a donor: dash (with its ten points, the palette after it in a !pal), the gate with nine, and the small shapes, one pixel each of colour 7 and 100 */
static uint8_t *donor_bank(size_t *size)
{
    static const char *const names[] = { "!pal", "dash", "gate", "gbak", "smlt", "smdk", "bglt", "bgdk", "lth1" };
    static uint8_t pal[768], screen[SCREEN_W * SCREEN_H], two[2] = { 7, 100 }, dash_pts[96], gate_pts[96];
    for (int i = 0; i < 256; i++) pal[3 * i] = (uint8_t)(i / 4), pal[3 * i + 1] = 1, pal[3 * i + 2] = 2;
    ShpiDescEntry e[9];
    memset(e, 0, sizeof e);
    for (int i = 0; i < 9; i++) {
        memcpy(e[i].name, names[i], 4);
        e[i].type = 0x7b, e[i].width = 2, e[i].height = 1, e[i].data = two, e[i].block_size = SHPI_BLOCK_AUTO, e[i].dir_index = (uint32_t)i;
    }
    e[0].type = 0x22, e[0].width = 256, e[0].height = 3, e[0].data = pal;
    e[1].width = SCREEN_W, e[1].height = SCREEN_H, e[1].data = screen, e[1].tail = dash_pts, e[1].tail_len = points_record(dash_pts, 10);
    e[2].tail = gate_pts, e[2].tail_len = points_record(gate_pts, 9);
    uint8_t *out = NULL;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(shpi_build(e, 9, &out, size, &err), 1);
    return out;
}

/* a board whose lower half is red and whose upper half is see-through, and a green wheel */
static Od1Dash *made_up_dash(void)
{
    Od1Dash *d = calloc(1, sizeof *d);
    for (int i = OD1_BOARD_W * OD1_BOARD_H / 2; i < OD1_BOARD_W * OD1_BOARD_H; i++) d->board[i] = 0x801F;
    d->wheel_w = d->wheel_h = 40;
    for (int i = 0; i < 40 * 40; i++) d->wheel[i] = 0x83E0;
    return d;
}

static const ShpiDescEntry *named(const ShpiDescEntry *e, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (memcmp(e[i].name, name, 4) == 0) return &e[i];
    return NULL;
}

static void makes_files_the_game_takes(void)
{
    size_t donor_size = 0;
    uint8_t *donor = donor_bank(&donor_size);
    Od1Dash *d = made_up_dash();
    ExchangeError err = { { 0 } };
    char why[96] = "";
    for (int kmh = 0; kmh < 2; kmh++) {
        Od1Cockpit c = { 0 };
        CHECK_EQ_INT(od1_cockpit(d, od1_measures("BCNR"), donor, donor_size, kmh, &c, &err), 1);
        if (c.fsh == NULL) break;
        CHECK_EQ_INT(cockpit_bank_check(c.fsh, c.fsh_size, 0, why, sizeof why), 1);
        CHECK_EQ_INT(fmm_check(c.fmm, c.fmm_size, SCREEN_W, SCREEN_H), 0);
        ShpiDescEntry e[64];
        size_t n = 0;
        CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 64, &n, &err), 1);
        const ShpiDescEntry *dash = named(e, n, "dash"), *sped = named(e, n, "sped"), *wheel = named(e, n, "wr45"), *lit = named(e, n, "smlt");
        CHECK(dash != NULL && sped != NULL && wheel != NULL && lit != NULL && named(e, n, "nob1") == NULL && named(e, n, "lth1") != NULL);
        if (dash == NULL || sped == NULL || wheel == NULL || lit == NULL) break;
        CHECK_EQ_INT(dash->data[100], 0xFF);                                        /* the road shows above */
        CHECK(dash->data[SCREEN_W * SCREEN_H - 1] < 48);                            /* the board's colours are the first 48 */
        CHECK(lit->data[0] < 48);                                                   /* a donor's colour of those is found again */
        CHECK_EQ_INT(lit->data[1], 100);                                            /* and one past them is the donor's still */
        CHECK_EQ_INT(sped->tail[4], kmh ? 16 : 20);                                 /* the marks, then the centre */
        od1_cockpit_free(&c);
    }
    free(d);
    free(donor);
}

/* the mask's first list copies exactly the see-through pixels */
static void the_mask_is_where_the_road_shows(void)
{
    size_t donor_size = 0;
    uint8_t *donor = donor_bank(&donor_size);
    Od1Dash *d = made_up_dash();
    ExchangeError err = { { 0 } };
    Od1Cockpit c = { 0 };
    CHECK_EQ_INT(od1_cockpit(d, od1_measures("BCNR"), donor, donor_size, 0, &c, &err), 1);
    if (c.fsh != NULL && c.fmm != NULL) {
        ShpiDescEntry e[64];
        size_t n = 0;
        CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 64, &n, &err), 1);
        const ShpiDescEntry *dash = named(e, n, "dash");
        long clear = 0, copied = 0;
        for (long i = 0; dash != NULL && i < (long)SCREEN_W * SCREEN_H; i++) clear += dash->data[i] == 0xFF;
        const uint8_t *list = c.fmm + (c.fmm[8] | c.fmm[9] << 8);
        const int blocks = list[8] | list[9] << 8;
        const uint8_t *at = list + 0x14;
        for (int b = 0; b < blocks; b++) {
            int runs = at[0] | at[1] << 8;
            for (at += 2; runs > 0; runs--, at += 8) copied += at[6] | at[7] << 8;
        }
        CHECK(clear > 0);
        CHECK_EQ_INT(copied, clear);
    }
    od1_cockpit_free(&c);
    free(d);
    free(donor);
}

/* the game paints the dials' boxes over the wheel, so each wheel frame brings the piece of itself that lies on each box */
/* where the PS1 game puts them (its program: the board at (-16, 128), the wheel's centre (160, 241) and radius 94, the needle (182, 184),
 * on a 320 x 240 screen), so the wheel's rim passes over the dials and leaves them in sight */
/* the wheel and the needle's centre (the rev counter's) are the PS1 game's own tables', drawn at twice their size */
static void every_car_of_the_disc_has_its_measures(void)
{
    static const struct { const char *code; int wheel_x, wheel_y, radius, needle_x, needle_y; } CARS[] = {
        { "KPGC", 324, 466, 176, 282, 400 }, { "BCNR", 320, 482, 188, 364, 368 }, { "KHGC", 332, 472, 168, 260, 368 },
        { "EHR", 324, 474, 184, 362, 366 },  { "KBNR", 318, 460, 192, 362, 396 }, { "KDR", 316, 428, 192, 372, 356 },
        { "PGC", 326, 480, 172, 242, 414 },  { "S54B", 320, 468, 160, 252, 368 },
    };
    for (size_t i = 0; i < sizeof CARS / sizeof CARS[0]; i++) {
        const Od1Measures *m = od1_measures(CARS[i].code);
        CHECK(m != NULL);
        if (m == NULL) continue;
        CHECK_EQ_INT(m->board_x, -32);
        CHECK_EQ_INT(m->board_y, 256);
        CHECK_EQ_INT(m->wheel_x, CARS[i].wheel_x);
        CHECK_EQ_INT(m->wheel_y, CARS[i].wheel_y);
        CHECK_EQ_INT(m->wheel_radius, CARS[i].radius);
        CHECK_EQ_INT(m->tach.x, CARS[i].needle_x);
        CHECK_EQ_INT(m->tach.y, CARS[i].needle_y);
        const int dx = m->speedo.x - m->tach.x, dy = m->speedo.y - m->tach.y, apart = m->speedo.radius + m->tach.radius;
        CHECK(dx * dx + dy * dy >= apart * apart);       /* two dials, not one over the other */
        const Od1Dial *dials[] = { &m->speedo, &m->tach };
        for (int g = 0; g < 2; g++) {
            const Od1Dial *d = dials[g];
            CHECK(d->x - d->radius >= 0 && d->x + d->radius < 640 && d->y - d->radius >= m->board_y && d->y + d->radius < 480);
            CHECK(d->per_100 > 0 && d->sweep > 180 && d->sweep < 360);
        }
    }
}

static void the_dials_are_in_sight_over_the_wheels_rim(void)
{
    const Od1Measures *m = od1_measures("BCNR");
    CHECK_EQ_INT(m->board_x, -32);
    CHECK_EQ_INT(m->board_y, 256);
    CHECK_EQ_INT(m->wheel_x, 320);
    CHECK_EQ_INT(m->wheel_y, 482);
    CHECK_EQ_INT(m->wheel_radius, 188);
    CHECK_EQ_INT(m->tach.x, 364);
    CHECK_EQ_INT(m->tach.y, 368);
    CHECK_EQ_INT(m->speedo.x, 280);
    CHECK_EQ_INT(m->speedo.y, 368);

    Od1Dash *d = made_up_dash();
    d->wheel_w = d->wheel_h = 172;
    memset(d->wheel, 0, sizeof d->wheel);
    for (int i = 0; i < 172 * 172; i++) {       /* a rim 11 pixels wide, as the disc's is */
        const double dx = i % 172 - 85.5, dy = i / 172 - 85.5, r = dx * dx + dy * dy;
        if (r <= 86.0 * 86.0 && r >= 75.0 * 75.0) d->wheel[i] = 0x83E0;
    }
    size_t donor_size = 0;
    uint8_t *donor = donor_bank(&donor_size);
    Od1Cockpit c;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(od1_cockpit(d, m, donor, donor_size, 0, &c, &err), 1);
    ShpiDescEntry e[64];
    size_t n = 0;
    CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 64, &n, &err), 1);
    const ShpiDescEntry *wheel = named(e, n, "wstr");
    CHECK(wheel != NULL);
    if (wheel != NULL) CHECK_EQ_INT(wheel->misc[3], 482 - 188);      /* the frame's top */
    for (int g = 0; g < 2; g++) {
        const ShpiDescEntry *cover = named(e, n, g == 0 ? "tstr" : "sstr");
        CHECK(cover != NULL);
        if (cover == NULL) continue;
        size_t covered = 0;
        const Od1Dial *dial = g == 0 ? &m->tach : &m->speedo;
        for (int i = 0; i < cover->width * cover->height; i++) {     /* a corner of the box may lie under the rim, the dial's circle not */
            const int dx = cover->misc[2] + i % cover->width - dial->x, dy = cover->misc[3] + i / cover->width - dial->y;
            covered += dx * dx + dy * dy <= dial->radius * dial->radius && cover->data[i] != 0xFF;
        }
        CHECK_EQ_INT((int)covered, 0);
    }
    od1_cockpit_free(&c);
    free(donor);
    free(d);
}

static void the_wheel_stays_before_the_dials(void)
{
    size_t donor_size = 0;
    uint8_t *donor = donor_bank(&donor_size);
    Od1Dash *d = made_up_dash();
    d->wheel_w = d->wheel_h = 172;
    memset(d->wheel, 0, sizeof d->wheel);
    for (int i = 0; i < 172 * 100; i++) d->wheel[i] = i % 172 < 86 ? 0x83E0 : 0x801F;
    ExchangeError err = { { 0 } };
    Od1Cockpit c = { 0 };
    CHECK_EQ_INT(od1_cockpit(d, od1_measures("BCNR"), donor, donor_size, 0, &c, &err), 1);
    static const char *const frames[] = { "str", "l06", "l45", "r06", "r45" };
    ShpiDescEntry e[64];
    size_t n = 0;
    if (c.fsh != NULL) CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 64, &n, &err), 1);
    for (size_t g = 0; g < 2; g++) {
        const ShpiDescEntry *dial = named(e, n, g == 0 ? "tach" : "sped");
        for (size_t f = 0; dial != NULL && f < sizeof frames / sizeof frames[0]; f++) {
            char cover_name[5], wheel_name[5];
            snprintf(cover_name, sizeof cover_name, "%c%s", g == 0 ? 't' : 's', frames[f]);
            snprintf(wheel_name, sizeof wheel_name, "w%s", frames[f]);
            const ShpiDescEntry *cover = named(e, n, cover_name), *wheel = named(e, n, wheel_name);
            CHECK(cover != NULL && wheel != NULL);
            if (cover == NULL || wheel == NULL) continue;
            CHECK(cover->misc[2] == dial->misc[2] && cover->misc[3] == dial->misc[3] && cover->width == dial->width && cover->height == dial->height);
            long wrong = 0, covered = 0;
            for (int y = 0; y < cover->height; y++)
                for (int x = 0; x < cover->width; x++) {
                    const int wx = cover->misc[2] + x - wheel->misc[2], wy = cover->misc[3] + y - wheel->misc[3];
                    const int inside = wx >= 0 && wy >= 0 && wx < wheel->width && wy < wheel->height;
                    const uint8_t want = inside ? wheel->data[wy * wheel->width + wx] : 0xFF;
                    wrong += cover->data[y * cover->width + x] != want;
                    covered += want != 0xFF;
                }
            CHECK_EQ_INT(wrong, 0);
            CHECK(covered > 0);
        }
        CHECK(dial != NULL);
    }
    od1_cockpit_free(&c);
    free(d);
    free(donor);
}

static void fill(Od1Part *p, int w, int h, int x, int y, uint16_t colour)
{
    p->w = w, p->h = h, p->x = x, p->y = y;
    for (int i = 0; i < w * h; i++) p->pixels[i] = colour;
}

/* the roof across the top, the pillar at its place and the mirror's frame on the left, its glass see-through; the game's mirror goes in the glass */
static void the_windscreen_has_its_roof_pillar_and_mirror(void)
{
    size_t donor_size = 0;
    uint8_t *donor = donor_bank(&donor_size);
    Od1Dash *d = made_up_dash();
    fill(&d->roof, 32, 32, 0, 0, 0x8421);
    fill(&d->pillar, 72, 96, 265, 32, 0x8421);
    fill(&d->mirror, 80, 42, -8, 31, 0);
    for (int x = 0; x < 80; x++) d->mirror.pixels[13 * 80 + x] = d->mirror.pixels[41 * 80 + x] = 0x8421;
    ExchangeError err = { { 0 } };
    Od1Cockpit c = { 0 };
    CHECK_EQ_INT(od1_cockpit(d, od1_measures("BCNR"), donor, donor_size, 0, &c, &err), 1);
    ShpiDescEntry e[64];
    size_t n = 0;
    if (c.fsh != NULL) CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 64, &n, &err), 1);
    const ShpiDescEntry *dash = named(e, n, "dash");
    CHECK(dash != NULL);
    if (dash != NULL) {
        const uint8_t *at = dash->data;
        CHECK(at[0] < 48 && at[SCREEN_W - 1] < 48 && at[63 * SCREEN_W + 300] < 48);   /* the roof, two times 32 rows, all across */
        CHECK_EQ_INT(at[64 * SCREEN_W + 300], 0xFF);                                  /* and the road below it */
        CHECK(at[100 * SCREEN_W + 560] < 48);                                        /* the pillar, at 265,32 doubled */
        CHECK_EQ_INT(at[100 * SCREEN_W + 520], 0xFF);
        CHECK(at[(31 + 13) * 2 * SCREEN_W + 20] < 48);                               /* the frame's upper edge */
        CHECK_EQ_INT(at[110 * SCREEN_W + 20], 0xFF);                                 /* the glass */
        CHECK(dash->tail != NULL && dash->tail_len >= 24);
        if (dash->tail != NULL) {
            const Od1Measures *m = od1_measures("BCNR");
            for (int i = 0; i < 4; i++) CHECK_EQ_INT(dash->tail[8 + 4 * i] | dash->tail[9 + 4 * i] << 8, m->mirror[i]);
            CHECK(m->mirror[0] + m->mirror[2] < SCREEN_W);                            /* on the left: these are driven from the right */
        }
    }
    od1_cockpit_free(&c);
    free(d);
    free(donor);
}

static void refuses_a_donor_that_is_not_one(void)
{
    Od1Dash *d = made_up_dash();
    ExchangeError err = { { 0 } };
    Od1Cockpit c = { 0 };
    const uint8_t junk[64] = { 'S', 'H', 'P', 'I' };
    CHECK_EQ_INT(od1_cockpit(d, od1_measures("BCNR"), junk, sizeof junk, 0, &c, &err), 0);
    CHECK(err.message[0] != 0);
    CHECK(od1_measures("NONE") == NULL);
    free(d);
}

int main(void)
{
    makes_files_the_game_takes();
    the_mask_is_where_the_road_shows();
    every_car_of_the_disc_has_its_measures();
    the_dials_are_in_sight_over_the_wheels_rim();
    the_wheel_stays_before_the_dials();
    the_windscreen_has_its_roof_pillar_and_mirror();
    refuses_a_donor_that_is_not_one();
    return TEST_REPORT();
}
