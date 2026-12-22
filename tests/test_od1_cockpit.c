/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game's cockpit files made of a PS1 dashboard and a donor's (core/formats/od1_cockpit.c), on made-up pictures. */
#include "formats/cockpit_bank.h"
#include "formats/fmm.h"
#include "formats/od1_cockpit.h"
#include "formats/shpi_build.h"
#include "test.h"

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
        ShpiDescEntry e[32];
        size_t n = 0;
        CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 32, &n, &err), 1);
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
        ShpiDescEntry e[32];
        size_t n = 0;
        CHECK_EQ_INT(shpi_describe(c.fsh, c.fsh_size, e, 32, &n, &err), 1);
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
    refuses_a_donor_that_is_not_one();
    return TEST_REPORT();
}
