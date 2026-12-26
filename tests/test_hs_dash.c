/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/hs_dash.h"
#include "hs_dash_build.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>

static const char *const NAMES[HS_PARTS] = { ":F :L dash", ":F_W wheel", ":F_RPM (0.0 to 0.5)", ":F_MPH (0.0 to 0.75)" };

static const HsDials MPH_180 = { .speed = { .end = 180 }, .rpm = { .end = 8000 } };

static int read_cabin(const char *const names[HS_PARTS], Nfs3Dash *d)
{
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(names, &size), *picture = hs_picture(&picture_size);
    ExchangeError err = { { 0 } };
    const int ok = hs_dash_read(mesh, size, picture, picture_size, MPH_180, NULL, d, &err);
    free(mesh), free(picture);
    return ok;
}

static const uint8_t *at(const uint8_t *rgba, int w, int x, int y) { return rgba + 4 * ((size_t)y * w + x); }

static void the_cabin_is_drawn_without_wheel_and_needles(void)
{
    Nfs3Dash d;
    CHECK(read_cabin(NAMES, &d));
    if (d.board == NULL) return;
    CHECK_EQ_INT(at(d.board, 640, 320, 100)[3], 0);                /* the windscreen */
    CHECK_EQ_INT(at(d.board, 640, 320, 276)[3], 0);
    CHECK_EQ_INT(at(d.board, 640, 320, 284)[3], 255);
    CHECK_EQ_INT(at(d.board, 640, 320, 400)[0], 200);              /* the dashboard behind the wheel, not the wheel */
    CHECK_EQ_INT(at(d.board, 640, 320, 400)[1], 0);
    CHECK_EQ_INT(at(d.board, 640, 240, 330)[1], 0);                /* no needle on it */
    nfs3_dash_free(&d);
}

static void the_wheel_is_cut_out_about_its_hub(void)
{
    Nfs3Dash d;
    CHECK(read_cabin(NAMES, &d));
    if (d.wheel == NULL) return;
    CHECK_EQ_INT(d.at_x, 320);
    CHECK_EQ_INT(d.at_y, 400);
    CHECK(abs(d.wheel_w - 160) <= 2 && abs(d.wheel_h - 160) <= 2);
    CHECK(abs(d.pivot_x - 80) <= 1 && abs(d.pivot_y - 80) <= 1);
    CHECK_EQ_INT(at(d.wheel, d.wheel_w, d.pivot_x, d.pivot_y)[1], 220);
    nfs3_dash_free(&d);
}

static void the_dials_come_from_the_needles(void)
{
    Nfs3Dash d;
    CHECK(read_cabin(NAMES, &d));
    if (d.board == NULL) return;
    CHECK_EQ_INT(d.kmh, 0);
    CHECK_EQ_INT(d.mirror_frame, 1);   /* High Stakes' cabins are drawn with no mirror */
    CHECK_EQ_INT(d.speedo.x, 250);
    CHECK_EQ_INT(d.speedo.y, 320);
    CHECK_EQ_INT(d.speedo.radius, 30);
    CHECK(fabs(d.speedo.zero - 135) < 0.5);
    CHECK(fabs(d.speedo.sweep - 270) < 0.5);
    CHECK(fabs(d.speedo.per_100 - 270.0 / 180 * 100 / 1.609344) < 0.5);   /* degrees per 100 km/h, the dial in mph */
    CHECK_EQ_INT(d.tach.x, 390);
    CHECK(fabs(d.tach.zero - 135) < 0.5);
    CHECK(fabs(d.tach.sweep - 180) < 0.5);
    CHECK(fabs(d.tach.per_100 - 180.0 / 8) < 0.2);                        /* degrees per 1000 rpm */
    nfs3_dash_free(&d);
}

/* a painted scale may not read 0 where the mesh's needle rests, nor stop where its turn does */
static void a_painted_scale_of_its_own_moves_the_zero_and_the_end(void)
{
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(NAMES, &size), *picture = hs_picture(&picture_size);
    const HsDials own = { .speed = { .rest = -20, .end = 160, .max = 200 }, .rpm = { .end = 8000, .max = 6000 } };
    Nfs3Dash d;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(hs_dash_read(mesh, size, picture, picture_size, own, NULL, &d, &err), 1);
    if (d.board != NULL) {
        CHECK(fabs(d.speedo.per_100 - 270.0 / 180 * 100 / 1.609344) < 0.5);
        CHECK(fabs(d.speedo.zero - 165) < 0.5);                  /* the painted 0 is 20 mph past the rest */
        CHECK(fabs(d.speedo.sweep - 300) < 0.5);                 /* up to the painted 200 */
        CHECK(fabs(d.tach.zero - 135) < 0.5);
        CHECK(fabs(d.tach.sweep - 135) < 0.5);                   /* the scale stops at 6000 */
    }
    free(mesh), free(picture);
    nfs3_dash_free(&d);
}

/* a needle that is only a pointer at its dial's rim says nothing of the hub: the painted dial does */
static void a_painted_hub_takes_the_needles_place(void)
{
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(NAMES, &size), *picture = hs_picture(&picture_size);
    const HsDials own = { .speed = { .end = 200, .max = 220, .hub = { .x = 263, .y = 325, .radius = 43, .zero = 180, .sweep = 160 } },
                          .rpm = { .end = 8000 } };
    Nfs3Dash d;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(hs_dash_read(mesh, size, picture, picture_size, own, NULL, &d, &err), 1);
    if (d.board != NULL) {
        CHECK_EQ_INT(d.speedo.x, 263);
        CHECK_EQ_INT(d.speedo.y, 325);
        CHECK_EQ_INT(d.speedo.radius, 43);
        CHECK(fabs(d.speedo.zero - 180) < 0.01);
        CHECK(fabs(d.speedo.per_100 - 160.0 / 200 * 100 / 1.609344) < 0.01);
        CHECK(fabs(d.speedo.sweep - 176) < 0.01);                /* on to the painted 220 */
        CHECK_EQ_INT(d.tach.x, 390);                             /* the other dial still from its needle */
    }
    free(mesh), free(picture);
    nfs3_dash_free(&d);
}

/* a digital speedometer: no needle in the cabin, the figures are said by the caller; the rev counter is still its needle */
static void a_digital_speedometer_takes_figures(void)
{
    static const char *const names[HS_PARTS] = { ":F :L dash", ":F_W wheel", ":F_RPM (0.0 to 0.5)", ":F plate" };
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(names, &size), *picture = hs_picture(&picture_size);
    const HsDials own = { .rpm = { .end = 8000 }, .figures = { .x = 236, .y = 360, .step = 13, .w = 12, .h = 18 } };
    Nfs3Dash d;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(hs_dash_read(mesh, size, picture, picture_size, own, NULL, &d, &err), 1);
    if (d.board != NULL) {
        CHECK_EQ_INT(d.figures.x, 236);
        CHECK_EQ_INT(d.figures.w, 12);
        CHECK_EQ_INT(d.tach.x, 390);
        CHECK(d.speedo.radius > 0);                                  /* the donor's needle shape still has a place */
    }
    free(mesh), free(picture);
    nfs3_dash_free(&d);
}

/* a hole in the cabin under row 320, shut off from the windows, would show the road where the car is: it is shaded */
static void under_the_road_nothing_is_see_through(void)
{
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(NAMES, &size), *picture = hs_picture(&picture_size);
    hs_putf(mesh + HS_HEAD + 12 * 2 + 4, -0.45f), hs_putf(mesh + HS_HEAD + 12 * 3 + 4, -0.45f);   /* the dashboard ends at row 344 */
    Nfs3Dash d;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(hs_dash_read(mesh, size, picture, picture_size, MPH_180, NULL, &d, &err), 1);
    if (d.board != NULL) {
        CHECK_EQ_INT(at(d.board, 640, 10, 319)[0], 200);        /* the dashboard */
        CHECK_EQ_INT(at(d.board, 640, 10, 470)[3], 255);
        CHECK(at(d.board, 640, 10, 470)[0] < 40);
        CHECK_EQ_INT(at(d.board, 640, 320, 100)[3], 0);
        CHECK_EQ_INT(at(d.wide, NFS3_ART_W, 10, NFS3_ART_H - 1)[3], 255);
    }
    free(mesh), free(picture);
    nfs3_dash_free(&d);
}

/* a side window goes down past row 320 to the door: the road shows all the way down to it */
static void a_window_that_goes_on_down_stays_see_through(void)
{
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(NAMES, &size), *picture = hs_picture(&picture_size);
    hs_putf(mesh + HS_HEAD + 4, -1.0f);                          /* the dashboard's top slopes down to the left, to row 439 at x 10 */
    Nfs3Dash d;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(hs_dash_read(mesh, size, picture, picture_size, MPH_180, NULL, &d, &err), 1);
    if (d.board != NULL) {
        CHECK_EQ_INT(at(d.board, 640, 10, 400)[3], 0);
        CHECK_EQ_INT(at(d.wide, NFS3_ART_W, NFS3_ART_X + 10, NFS3_ART_Y + 400)[3], 0);
        CHECK_EQ_INT(at(d.board, 640, 10, 470)[0], 200);         /* the door */
        CHECK_EQ_INT(at(d.board, 640, 10, 470)[3], 255);
    }
    free(mesh), free(picture);
    nfs3_dash_free(&d);
}

/* the wide art is the same view, the cabin going on at both sides */
static void the_wide_art_shows_more_of_the_cabin(void)
{
    Nfs3Dash d;
    CHECK(read_cabin(NAMES, &d));
    uint8_t *art = d.board != NULL ? nfs3_dash_template(&d) : NULL;
    CHECK(art != NULL);
    if (art != NULL) {
        CHECK_EQ_INT(at(art, NFS3_ART_W, 10, 400)[3], 255);
        CHECK_EQ_INT(at(art, NFS3_ART_W, NFS3_ART_W - 10, 400)[3], 255);
        CHECK_EQ_INT(at(art, NFS3_ART_W, NFS3_ART_X + 320, NFS3_ART_Y + 276)[3], 0);
        CHECK_EQ_INT(at(art, NFS3_ART_W, NFS3_ART_X + 320, NFS3_ART_Y + 284)[3], 255);
    }
    free(art);
    nfs3_dash_free(&d);
}

static void what_is_not_a_cabin_is_refused(void)
{
    Nfs3Dash d;
    static const char *const no_wheel[HS_PARTS] = { "dash", "roof", ":F_RPM (0.0 to 0.5)", ":F_MPH (0.0 to 0.75)" };
    static const char *const no_speedo[HS_PARTS] = { "dash", ":F_W wheel", ":F_RPM (0.0 to 0.5)", "roof" };
    CHECK(!read_cabin(no_wheel, &d));
    CHECK(d.board == NULL && d.wheel == NULL && d.wide == NULL);
    CHECK(!read_cabin(no_speedo, &d));
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(NAMES, &size), *picture = hs_picture(&picture_size);
    ExchangeError err = { { 0 } };
    CHECK(!hs_dash_read(mesh, size, picture, 10, MPH_180, NULL, &d, &err));
    hs_put32(mesh + 0x58, 0);                                   /* no eye */
    CHECK(!hs_dash_read(mesh, size, picture, picture_size, MPH_180, NULL, &d, &err));
    free(mesh), free(picture);
}

/* other cars name the eye "Omni01" and the wheel a "steering wheel", and some paint their speedometer in km/h */
static void the_other_cars_cabins_are_read_too(void)
{
    static const char *const steering[HS_PARTS] = { "dash", ":F_W Steering_wheel", ":F_RPM (0.0 to 0.5)", ":F_MPH (0.0 to 0.75)" };
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(steering, &size), *picture = hs_picture(&picture_size);
    memcpy(mesh + 0xA28, "Omni01", 7);
    Nfs3Dash d;
    ExchangeError err = { { 0 } };
    CHECK_EQ_INT(hs_dash_read(mesh, size, picture, picture_size, (HsDials){ .speed = { .end = 260 }, .rpm = { .end = 8000 }, .kmh = 1 }, NULL, &d, &err), 1);
    if (d.board != NULL) {
        CHECK_EQ_INT(d.at_y, 400);
        CHECK_EQ_INT(d.kmh, 1);
        CHECK(fabs(d.speedo.per_100 - 270.0 / 260 * 100) < 0.5);
    }
    free(mesh), free(picture);
    nfs3_dash_free(&d);
}

/* the mirrors' shine lies flat on the glass under it: drawn too, the two fight for every pixel, striping the mirror */
static void a_shine_over_a_mirror_is_not_painted(void)
{
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(NAMES, &size), *picture = hs_picture(&picture_size);
    hs_put32(mesh + HS_HEAD + HS_VERTS * 12 + 28, 0xa);            /* the dashboard's upper half is a shine */
    HsDials dials = { .speed = { .end = 180 }, .rpm = { .end = 8000 } };
    Nfs3Dash d;
    ExchangeError err = { { 0 } };
    CHECK(hs_dash_read(mesh, size, picture, picture_size, dials, NULL, &d, &err));
    free(mesh), free(picture);
    if (d.board == NULL) return;
    CHECK_EQ_INT(at(d.board, 640, 320, 284)[3], 0);
    nfs3_dash_free(&d);
}

/* the parts of the car's body seen from inside (a mirror's shell) are paint: grey in the picture, the car's colour on the screen */
static void the_body_seen_from_inside_takes_the_cars_colour(void)
{
    size_t size = 0, picture_size = 0;
    uint8_t *mesh = hs_mesh(NAMES, &size), *picture = hs_picture(&picture_size);
    for (int row = 0; row < 4; row++) memcpy(picture + 18 + 16 * row, (const uint8_t[]){ 128, 128, 128, 224 }, 4);
    const HsDials dials = { .speed = { .end = 180 }, .rpm = { .end = 8000 } };
    const Nfs3Colour green = { 85, 255, 200, 127 };
    Nfs3Dash d;
    ExchangeError err = { { 0 } };
    CHECK(hs_dash_read(mesh, size, picture, picture_size, dials, &green, &d, &err));
    free(mesh), free(picture);
    if (d.board == NULL) return;
    const uint8_t *body = at(d.board, 640, 320, 400);
    CHECK(body[0] <= 1 && body[1] == 200 && body[2] <= 1);
    CHECK_EQ_INT(body[3], 255);
    nfs3_dash_free(&d);
}

int main(void)
{
    a_digital_speedometer_takes_figures();
    the_cabin_is_drawn_without_wheel_and_needles();
    a_shine_over_a_mirror_is_not_painted();
    the_body_seen_from_inside_takes_the_cars_colour();
    the_wheel_is_cut_out_about_its_hub();
    the_dials_come_from_the_needles();
    a_painted_scale_of_its_own_moves_the_zero_and_the_end();
    a_painted_hub_takes_the_needles_place();
    under_the_road_nothing_is_see_through();
    a_window_that_goes_on_down_stays_see_through();
    the_wide_art_shows_more_of_the_cabin();
    what_is_not_a_cabin_is_refused();
    the_other_cars_cabins_are_read_too();
    return TEST_REPORT();
}
