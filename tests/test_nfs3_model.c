/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up Need for Speed III car turned into what car import takes (formats/nfs3_model.h). */
#include "formats/car_mask_codec.h"
#include "formats/nfs3_model.h"
#include "formats/obj_read.h"
#include "formats/car_texture.h"
#include "formats/png.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* a body of two triangles (one of them double-sided), a medium body of one, four wheels of a square each; wheelbase 2 m in the mesh */
enum { PARTS = 6, EXTRA = 3, VERTS = 3 + 3 + 4 * 4 + 3 * EXTRA + 12, TRIS = 2 + 1 + 4 * 2 + EXTRA + 10 };   /* the rest: the High Stakes car's, with its ":OL" */
static float vertices[VERTS][3];
static Nfs3Triangle triangles[TRIS];
static Nfs3Car car;
static int nv, nt;

static void part(const char *name, float x, float y, float z, const float (*v)[3], int n_v, int n_t, uint32_t second_flags)
{
    Nfs3Part *p = &car.parts[car.n_parts++];
    snprintf(p->name, sizeof p->name, "%s", name);
    p->centre[0] = x, p->centre[1] = y, p->centre[2] = z;
    p->first_vertex = nv, p->vertices = n_v, p->first_triangle = nt, p->triangles = n_t;
    memcpy(vertices[nv], v, (size_t)n_v * sizeof *v);
    for (int k = 0; k < n_t; k++) {
        Nfs3Triangle *t = &triangles[nt + k];
        t->v[0] = 0, t->v[1] = k + 1, t->v[2] = k + 2 < n_v ? k + 2 : 0;
        t->u[0] = 0.25f, t->u[1] = 0.5f, t->u[2] = 0.75f;
        t->t[0] = 0.1f, t->t[1] = 0.2f, t->t[2] = 0.3f;
        t->flags = k == 1 ? second_flags : 0;
    }
    nv += n_v, nt += n_t;
}

static void make_car(void)
{
    static const float body[3][3] = { { -1, 0, 0 }, { 1, 0, 0 }, { 0, 0.5f, 1 } };
    static const float square[4][3] = { { 0, -0.3f, -0.3f }, { 0, 0.3f, -0.3f }, { 0, 0.3f, 0.3f }, { 0, -0.3f, 0.3f } };
    memset(&car, 0, sizeof car);
    nv = nt = 0;
    car.vertices = vertices, car.triangles = triangles;
    part("high body", 0, 0.5f, 0, body, 3, 2, 5);
    part("medium body", 0, 0.5f, 0, body, 3, 1, 0);
    part("left front wheel", -0.9f, 0.3f, 1, square, 4, 2, 0);
    part("right front wheel", 0.9f, 0.3f, 1, square, 4, 2, 0);
    part("left rear wheel", -0.9f, 0.3f, -1, square, 4, 2, 0);
    part("right rear wheel", 0.9f, 0.3f, -1, square, 4, 2, 0);
    car.n_vertices = nv, car.n_triangles = nt;
    car.n_colours = 1;
    car.primary[0] = (Nfs3Colour){ 0, 255, 255, 0 };   /* pure red */
}

/* 4 x 4, 32 bits, bottom-up: the bottom row is paint (alpha 117), the next clear, the rest a fixed blue */
static size_t make_tga(uint8_t *tga)
{
    memset(tga, 0, 18 + 64);
    tga[2] = 2, tga[12] = 4, tga[14] = 4, tga[16] = 32, tga[17] = 8;
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) {
            uint8_t *p = tga + 18 + (y * 4 + x) * 4;
            if (y == 0) p[0] = p[1] = p[2] = (uint8_t)(100 + 40 * x), p[3] = 117;
            else if (y == 1) p[3] = 0;
            else p[0] = 200, p[3] = 255;
        }
    return 18 + 64;
}

static int object_named(const ObjModel *m, const char *name)
{
    for (uint32_t i = 0; i < m->object_count; i++)
        if (strcmp(m->objects[i].name, name) == 0) return (int)i;
    return -1;
}

static int faces_of(const ObjModel *m, int object)
{
    int n = 0;
    for (uint32_t i = 0; i < m->face_count; i++) n += (int)m->faces[i].object == object;
    return n;
}

/* a High Stakes car: the body's second triangle and the far body's are windows (flags 0x28 and more), a slot over the rear is see-through
 * but no window (0x8), and the cabin, the driver, their head and the mirrors are parts of their own, a triangle each */
static void make_hs_car(void)
{
    static const float body[4][3] = { { -1, 0, 0 }, { 1, 0, 0 }, { 0, 0.5f, 1 }, { 0, 0.6f, -1 } };
    static const float one[3][3] = { { -0.2f, 0, 0 }, { 0.2f, 0, 0 }, { 0, 0.2f, 0 } };
    static const float square[4][3] = { { 0, -0.3f, -0.3f }, { 0, 0.3f, -0.3f }, { 0, 0.3f, 0.3f }, { 0, -0.3f, 0.3f } };
    static const char *const PIECE[5] = { ":OC", ":OD", ":OH", ":OLM", ":ORM" };
    memset(&car, 0, sizeof car);
    nv = nt = 0;
    car.vertices = vertices, car.triangles = triangles, car.high_stakes = 1;
    part("high body", 0, 0.5f, 0, body, 4, 3, 0x2a);
    triangles[2].flags = 0x8;
    part("medium body", 0, 0.5f, 0, body, 3, 1, 0);
    triangles[nt - 1].flags = 0x6a;
    for (int i = 0; i < 5; i++) part(PIECE[i], 0, 0.2f, 0, one, 3, 1, 0);
    part("wheel HLFW", -0.9f, 0.3f, 1, square, 4, 2, 0);
    part("wheel HRFW", 0.9f, 0.3f, 1, square, 4, 2, 0);
    part("wheel HLRW", -0.9f, 0.3f, -1, square, 4, 2, 0);
    part("wheel HRRW", 0.9f, 0.3f, -1, square, 4, 2, 0);
    car.n_vertices = nv, car.n_triangles = nt;
    car.n_colours = 1;
    car.primary[0] = (Nfs3Colour){ 0, 255, 255, 0 };
}

/* the faces of the OBJ's body (both ways' object too) that take the material `name` */
static int faces_with(const char *obj, const char *name)
{
    ObjModel m;
    ExchangeError err = { { 0 } };
    static const char MTL[] = NFS3_MODEL_MTL NFS3_MODEL_GLASS_MTL;
    if (!obj_read((const uint8_t *)obj, strlen(obj), (const uint8_t *)MTL, strlen(MTL), &m, &err)) return -1;
    int n = 0;
    for (uint32_t i = 0; i < m.face_count; i++)
        n += strncmp(m.objects[m.faces[i].object].name, "wheel", 5) != 0 && m.faces[i].material >= 0 && strcmp(m.materials[m.faces[i].material].name, name) == 0;
    obj_free(&m);
    return n;
}

/* 1 when the OBJ's one glass face is in an object drawn over the body ("outside..."), its corners `b` and `c` vertices after its first one:
 * the order says which side of it is seen */
static int glass_over_body(const char *obj, int b, int c)
{
    ObjModel m;
    ExchangeError err = { { 0 } };
    static const char MTL[] = NFS3_MODEL_MTL NFS3_MODEL_GLASS_MTL;
    if (obj == NULL || !obj_read((const uint8_t *)obj, strlen(obj), (const uint8_t *)MTL, strlen(MTL), &m, &err)) return 0;
    int ok = 0;
    for (uint32_t i = 0; i < m.face_count; i++) {
        const ObjFace *f = &m.faces[i];
        if (f->material < 0 || strcmp(m.materials[f->material].name, "glas") != 0) continue;
        const int32_t first = m.corner_vertex[f->first];
        ok = strncmp(m.objects[f->object].name, "outside", 7) == 0 && f->corners == 3 && (int)(m.corner_vertex[f->first + 1] - first) == b &&
             (int)(m.corner_vertex[f->first + 2] - first) == c;
    }
    obj_free(&m);
    return ok;
}

/* the picture's first texel; `solid` 1 when every texel is that one, opaque */
static void glass_of(const uint8_t *png, size_t len, uint8_t first[3], int *solid, int *opaque)
{
    PngImage image;
    first[0] = first[1] = first[2] = 0, *solid = *opaque = 0;
    if (png == NULL || png_read(png, len, &image) != PNG_OK) return;
    memcpy(first, image.pixels, 3);
    *solid = *opaque = 1;
    for (size_t i = 0; i < (size_t)image.width * image.height; i++) {
        if (memcmp(image.pixels + 4 * i, first, 3) != 0) *solid = 0;
        if (image.pixels[4 * i + 3] != 255) *opaque = 0;
    }
    png_free(image.pixels);
}

/* dark, matte and near enough to neutral, as the game's own cars' windows are painted */
static int grey(const uint8_t c[3]) { return c[0] >= 36 && c[0] <= 140 && abs(c[1] - c[0]) < 8 && abs(c[2] - c[0]) < 16; }

/* the baked glass: opaque, a black frame and dark grey glass, and every window face of `obj` shows glass at its middle */
static int baked(const char *obj, const uint8_t *png, size_t len)
{
    PngImage image;
    ObjModel m;
    ExchangeError err = { { 0 } };
    static const char MTL[] = NFS3_MODEL_MTL NFS3_MODEL_GLASS_MTL;
    if (obj == NULL || png == NULL || png_read(png, len, &image) != PNG_OK) return 0;
    if (!obj_read((const uint8_t *)obj, strlen(obj), (const uint8_t *)MTL, strlen(MTL), &m, &err)) return png_free(image.pixels), 0;
    int black = 0, ok = image.width == 128 && image.height == 128, faces = 0;
    for (size_t i = 0; ok && i < (size_t)image.width * image.height; i++) {
        ok = image.pixels[4 * i + 3] == 255;
        black += image.pixels[4 * i] == 0;
    }
    for (uint32_t i = 0; ok && i < m.face_count; i++) {
        const ObjFace *f = &m.faces[i];
        if (f->material < 0 || strcmp(m.materials[f->material].name, "glas") != 0) continue;
        double u = 0, v = 0;
        for (uint32_t k = 0; k < f->corners; k++) {
            const int32_t at = m.corner_uv[f->first + k];
            if (at < 0) { ok = 0; break; }
            u += m.uvs[at].u / f->corners, v += m.uvs[at].v / f->corners;
        }
        const int x = (int)(u * 128), y = (int)((1 - v) * 128);
        ok = ok && x >= 0 && x < 128 && y >= 0 && y < 128 && grey(image.pixels + 4 * (y * 128 + x));
        faces++;
    }
    obj_free(&m);
    png_free(image.pixels);
    return ok && black > 0 && faces > 0;
}

/* NFS III has no window flag of its own: its glass is the body's shiny triangles (0x2) that show a black patch of the picture */
static void nfs3_windows(const uint8_t *plain, size_t len)
{
    uint8_t tga[18 + 64];
    memcpy(tga, plain, len);
    for (int x = 0; x < 4; x++) {   /* the second row from the bottom: black, opaque */
        uint8_t *p = tga + 18 + (4 + x) * 4;
        p[0] = p[1] = p[2] = 0, p[3] = 255;
    }
    Nfs3Model m;
    ExchangeError err = { { 0 } };
    uint8_t c[3];
    int solid, opaque;
    make_car();
    for (int k = 0; k < 3; k++) triangles[1].t[k] = 0.3f + 0.05f * (float)k;
    triangles[1].flags = 0x2, triangles[1].v[2] = 1;   /* a triangle with an area, to look inside */
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(m.high != NULL && faces_with(m.high, "glas") == 1 && faces_with(m.high, "body") == 1 && !m.discarded);
    glass_of(m.glass, m.glass_len, c, &solid, &opaque);
    CHECK(baked(m.high, m.glass, m.glass_len) && m.glass_mask != NULL);
    nfs3_model_free(&m);

    triangles[1].flags = 0x6;   /* double-sided on the disc: the glass is still drawn once */
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(m.high != NULL && faces_with(m.high, "glas") == 1 && glass_over_body(m.high, 2, 1));
    nfs3_model_free(&m);
    triangles[1].flags = 0x2;

    triangles[1].t[0] = triangles[1].t[1] = triangles[1].t[2] = 0.9f;   /* shiny but not black: chrome, the body's */
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(m.high != NULL && faces_with(m.high, "glas") == 0 && m.glass == NULL);
    nfs3_model_free(&m);
    make_car();
}

/* the FCE's light points: the headlights (H...) and tail lights (T...) get their mask classes on the body's texture where each point
 * is (the sirens: police_lamps) */
static void light_points(const uint8_t *tga, size_t len)
{
    make_car();
    triangles[0].u[0] = 0, triangles[0].t[0] = 0, triangles[0].u[1] = 1, triangles[0].t[1] = 0, triangles[0].u[2] = 0.5f, triangles[0].t[2] = 1;
    static const struct { const char *name; float x; } POINTS[] = { { "HFLO", -0.75f }, { "TRLN", 0.75f } };
    for (int i = 0; i < 2; i++) {
        Nfs3Dummy *d = &car.dummies[car.n_dummies++];
        snprintf(d->name, sizeof d->name, "%s", POINTS[i].name);
        d->at[0] = POINTS[i].x, d->at[1] = 0.5625f, d->at[2] = 0.125f;
    }
    Nfs3Model m;
    ExchangeError err = { { 0 } };
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    PngImage mask;
    CHECK(m.mask != NULL && png_read(m.mask, m.mask_len, &mask) == PNG_OK);
    if (m.mask != NULL) {
        const uint8_t *top = mask.pixels, *bottom = mask.pixels + 3 * 16;
        CHECK(bottom[0] == CAR_MASK_HEADLIGHT && bottom[3] == 255);
        CHECK(bottom[12] == CAR_MASK_BRAKE && bottom[15] == 255);
        CHECK(top[0] == CAR_MASK_BODY && top[3] == 255);   /* one colour: nothing is repainted, the rest shines as body */
        png_free(mask.pixels);
    }
    nfs3_model_free(&m);
    make_car();
}

/* a police car's light bar: the coloured lenses at its siren points (S...; on one NFS III car points without a name, up on the roof)
 * flash, the left ones as the left lamp and the right ones as the right; the white, black and painted texels there do not */
static void police_lamps(void)
{
    static const struct { uint8_t r, g, b, a; const char *left, *right; int lit; } BARS[] = {
        { 200, 20, 20, 255, "SMLN", "SMRN", 1 }, { 30, 40, 210, 255, "SBNN", "SRNN", 1 }, { 200, 20, 20, 255, "", "", 1 },
        { 230, 230, 235, 255, "SMLN", "SMRN", 0 }, { 25, 25, 30, 255, "SMLN", "SMRN", 0 }, { 200, 20, 20, 117, "SMLN", "SMRN", 0 } };
    for (int c = 0; c < (int)(sizeof BARS / sizeof *BARS); c++) {
        uint8_t tga[18 + 64];
        ExchangeError err = { { 0 } };
        Nfs3Model m;
        PngImage mask;
        make_tga(tga);
        for (int i = 0; i < 16; i++) {
            uint8_t *p = tga + 18 + i * 4;
            p[0] = BARS[c].b, p[1] = BARS[c].g, p[2] = BARS[c].r, p[3] = BARS[c].a;
        }
        make_car();
        triangles[0].u[0] = 0, triangles[0].t[0] = 0, triangles[0].u[1] = 1, triangles[0].t[1] = 0, triangles[0].u[2] = 0.5f, triangles[0].t[2] = 1;
        for (int i = 0; i < 2; i++) {
            Nfs3Dummy *d = &car.dummies[car.n_dummies++];
            snprintf(d->name, sizeof d->name, "%s", i == 0 ? BARS[c].left : BARS[c].right);
            d->at[0] = i == 0 ? -0.75f : 0.75f, d->at[1] = 0.5625f, d->at[2] = 0.125f;
        }
        CHECK(nfs3_model_make(&car, tga, sizeof tga, 1.9, NULL, &m, &err));
        CHECK(m.mask != NULL && png_read(m.mask, m.mask_len, &mask) == PNG_OK);
        if (m.mask != NULL) {
            const uint8_t *bottom = mask.pixels + 3 * 16;
            CHECK((bottom[0] == CAR_MASK_POLICE_LEFT) == BARS[c].lit);
            CHECK((bottom[12] == CAR_MASK_POLICE_RIGHT) == BARS[c].lit);
            png_free(mask.pixels);
        }
        nfs3_model_free(&m);
    }
    make_car();
}

/* a white lens: at a tail light it is the reverse lamp's (NFS III has no point for it); a car with reverse points (R..., High
 * Stakes and the Corvettes) has it only there. Red and amber lenses stay the tail light's */
static void reverse_lamps(void)
{
    static const struct { uint8_t r, g, b; int want; } LENS[] = { { 220, 220, 225, CAR_MASK_REVERSE }, { 222, 193, 151, CAR_MASK_REVERSE },
        { 170, 20, 20, CAR_MASK_BRAKE }, { 230, 140, 30, CAR_MASK_BRAKE }, { 60, 60, 60, CAR_MASK_BRAKE } };
    uint8_t tga[18 + 64];
    ExchangeError err = { { 0 } };
    Nfs3Model m;
    PngImage mask;
    for (int c = 0; c < (int)(sizeof LENS / sizeof *LENS) + 1; c++) {
        const int pointed = c == (int)(sizeof LENS / sizeof *LENS);   /* the last: a car with its own reverse point */
        const int lens = pointed ? 0 : c;
        make_tga(tga);
        for (int i = 0; i < 16; i++) {
            uint8_t *p = tga + 18 + i * 4;
            p[0] = LENS[lens].b, p[1] = LENS[lens].g, p[2] = LENS[lens].r, p[3] = 255;
        }
        make_car();
        triangles[0].u[0] = 0, triangles[0].t[0] = 0, triangles[0].u[1] = 1, triangles[0].t[1] = 0, triangles[0].u[2] = 0.5f, triangles[0].t[2] = 1;
        for (int i = 0; i < 1 + pointed; i++) {
            Nfs3Dummy *d = &car.dummies[car.n_dummies++];
            snprintf(d->name, sizeof d->name, "%s", i == 0 ? "TRLN" : "RWYN");
            d->at[0] = i == 0 ? 0.75f : -0.75f, d->at[1] = 0.5625f, d->at[2] = 0.125f;
        }
        CHECK(nfs3_model_make(&car, tga, sizeof tga, 1.9, NULL, &m, &err));
        CHECK(m.mask != NULL && png_read(m.mask, m.mask_len, &mask) == PNG_OK);
        if (m.mask != NULL) {
            const uint8_t *bottom = mask.pixels + 3 * 16;
            CHECK(bottom[12] == (pointed ? CAR_MASK_BRAKE : LENS[c].want));
            if (pointed) CHECK(bottom[0] == CAR_MASK_REVERSE);
            png_free(mask.pixels);
        }
        nfs3_model_free(&m);
    }
    /* the Corvettes' lamps are beside the plate, away from the tail lights: the import gives them their points */
    static const struct { const char *code; int added; } CARS[] = { { "CORV", 2 }, { "VCOP", 2 }, { "F355", 0 } };
    for (int i = 0; i < 3; i++) {
        make_car();
        nfs3_reverse_points(&car, CARS[i].code);
        CHECK(car.n_dummies == CARS[i].added);
        if (CARS[i].added) CHECK(car.dummies[0].name[0] == 'R' && car.dummies[0].at[0] < 0 && car.dummies[1].at[0] > 0 && car.dummies[1].at[2] < -2);
        nfs3_reverse_points(&car, CARS[i].code);
        CHECK(car.n_dummies == CARS[i].added);   /* a car that has them keeps its own */
    }
    make_car();
}

static void high_stakes_interior(const uint8_t *tga, size_t len)
{
    make_hs_car();
    Nfs3Model m;
    ExchangeError err = { { 0 } };
    uint8_t c[3];
    int solid, opaque;

    /* by default the cabin, the driver and the head are left out, and the windows of both models take dark grey glass with a black frame, as the
     * game's own cars' windows are painted */
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(m.high != NULL && faces_with(m.high, "body") == 4 && faces_with(m.high, "glas") == 1);   /* body, slot, two mirrors; a window */
    CHECK(m.low != NULL && faces_with(m.low, "body") == 0 && faces_with(m.low, "glas") == 1);
    CHECK(baked(m.high, m.glass, m.glass_len));
    CHECK(baked(m.low, m.glass, m.glass_len));
    PngImage mask;
    CHECK(m.glass_mask != NULL && png_read(m.glass_mask, m.glass_mask_len, &mask) == PNG_OK);
    if (m.glass_mask != NULL) {
        CHECK(mask.pixels[0] == 128 && mask.pixels[1] == 128 && mask.pixels[2] == 128 && mask.pixels[3] == 255);   /* the glass's shine */
        png_free(mask.pixels);
    }
    nfs3_model_free(&m);

    /* a window the disc has double-sided is drawn once: the glass is opaque, and its back face showed through the near door (the car is drawn
     * far to near, no depth buffer) */
    make_hs_car();
    triangles[1].flags |= 0x4;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(m.high != NULL && faces_with(m.high, "glas") == 1 && glass_over_body(m.high, 2, 3));
    nfs3_model_free(&m);
    make_hs_car();

    /* with the glass opaque nothing sees the inside of the car's flanks: a double-sided triangle there is drawn from its front only (the far
     * flank's back was drawn through the near door); however it slants; one in the middle, or a fin behind the rear wheels, keeps both */
    make_hs_car();
    triangles[0].flags = 0x4;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(m.high != NULL && faces_with(m.high, "body") == 5);
    nfs3_model_free(&m);
    static const float FLANK[3][3] = { { -0.8f, 0, 0 }, { -0.8f, 0.3f, 0 }, { -0.8f, 0, 0.3f } };
    memcpy(vertices[0], FLANK, sizeof FLANK);
    const Nfs3Interior discard = { .choice = NFS3_INTERIOR_DISCARD };   /* moved, the triangle no longer roofs the driver */
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &discard, &m, &err));
    CHECK(m.high != NULL && m.glass != NULL && faces_with(m.high, "body") == 4);
    nfs3_model_free(&m);
    for (int k = 0; k < 3; k++) vertices[k][2] -= 1.7f;   /* wholly behind the rear wheels: a spoiler's fin, seen from both sides */
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &discard, &m, &err));
    CHECK(m.high != NULL && faces_with(m.high, "body") == 5);
    nfs3_model_free(&m);
    static const float STALK[3][3] = { { -0.8f, 0, -1.2f }, { -0.6f, 0.05f, -1.2f }, { -0.8f, 0, -0.9f } };   /* slanting, over the rear wheel */
    memcpy(vertices[0], STALK, sizeof STALK);
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &discard, &m, &err));
    CHECK(m.high != NULL && faces_with(m.high, "body") == 4);
    nfs3_model_free(&m);
    make_hs_car();

    /* kept: everything as the disc has it */
    Nfs3Interior interior;
    nfs3_interior_default(&interior);
    interior.choice = NFS3_INTERIOR_KEEP;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &interior, &m, &err));
    CHECK(m.high != NULL && faces_with(m.high, "body") == 8 && faces_with(m.high, "glas") == 0);
    CHECK(m.low != NULL && faces_with(m.low, "body") == 1 && m.glass == NULL && m.glass_mask == NULL);
    nfs3_model_free(&m);

    /* a colour of one's own */
    nfs3_interior_default(&interior);
    interior.texture = 0;
    interior.colour[0] = 10, interior.colour[1] = 200, interior.colour[2] = 30;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &interior, &m, &err));
    glass_of(m.glass, m.glass_len, c, &solid, &opaque);
    CHECK(solid && opaque && c[0] == 10 && c[1] == 200 && c[2] == 30);
    nfs3_model_free(&m);

    /* the modder's picture, made opaque; one that is no PNG is refused */
    const uint8_t texel[4] = { 90, 60, 30, 10 };
    uint8_t *own = NULL;
    size_t own_len = 0;
    CHECK(png_write_rgba(texel, 1, 1, &own, &own_len) == PNG_OK);
    nfs3_interior_default(&interior);
    interior.png = own, interior.png_len = own_len;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &interior, &m, &err));
    glass_of(m.glass, m.glass_len, c, &solid, &opaque);
    CHECK(solid && opaque && c[0] == 90 && c[1] == 60 && c[2] == 30);
    nfs3_model_free(&m);
    png_free(own);
    interior.png = (const uint8_t *)"no", interior.png_len = 2;
    CHECK(!nfs3_model_make(&car, tga, len, 1.9, &interior, &m, &err) && strstr(err.message, "glass") != NULL && m.high == NULL);

    /* an open car has no roof over the driver's head: without its cabin it would be a hole, so it is kept unless asked for */
    make_hs_car();
    car.parts[4].centre[1] = 1.4f;   /* :OH, above the body */
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(m.open_car && !m.discarded && m.glass == NULL && m.high != NULL && faces_with(m.high, "body") == 8);
    nfs3_model_free(&m);
    nfs3_interior_default(&interior);
    interior.choice = NFS3_INTERIOR_DISCARD;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &interior, &m, &err));
    CHECK(m.open_car && m.discarded && m.glass != NULL && faces_with(m.high, "body") == 4);
    nfs3_model_free(&m);
    make_hs_car();
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(!m.open_car && m.discarded);
    nfs3_model_free(&m);

    /* NFS III has no window marks and its cabin in the body: the car is as it is */
    car.high_stakes = 0;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(m.glass == NULL && m.high != NULL && faces_with(m.high, "glas") == 0 && faces_with(m.high, "body") == 3);
    nfs3_model_free(&m);
}

/* the pop-up headlights a car keeps apart, raised ("high headlights"): the near model's object "popup", which car import folds down */
static void popup_headlights(const uint8_t *tga, size_t len)
{
    static const float square[4][3] = { { 0, -0.1f, -0.1f }, { 0, 0.1f, -0.1f }, { 0, 0.1f, 0.1f }, { 0, -0.1f, 0.1f } };
    make_car();
    part("high headlights", 0.6f, 0.5f, 1, square, 4, 2, 0);
    car.n_vertices = nv, car.n_triangles = nt;
    Nfs3Model m;
    ExchangeError err = { { 0 } };
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    ObjModel high, low;
    if (m.high != NULL && obj_read((const uint8_t *)m.high, strlen(m.high), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &high, &err)) {
        CHECK(object_named(&high, "popup") >= 0 && faces_of(&high, object_named(&high, "popup")) == 2);
        CHECK(faces_of(&high, object_named(&high, "body")) == 1);
        obj_free(&high);
    } else {
        CHECK(!"the near model reads");
    }
    if (m.low != NULL && obj_read((const uint8_t *)m.low, strlen(m.low), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &low, &err)) {
        CHECK(object_named(&low, "popup") < 0);
        obj_free(&low);
    }
    nfs3_model_free(&m);
    /* a light point on the lid: its texels are the pop-up headlight's class, which glows only with the lid up */
    Nfs3Dummy *d = &car.dummies[car.n_dummies++];
    memcpy(d->name, "HFLO", 5);
    Nfs3Triangle *first = &triangles[car.parts[car.n_parts - 1].first_triangle];   /* a face with an area in the picture */
    first->u[0] = 0, first->t[0] = 0, first->u[1] = 1, first->t[1] = 0, first->u[2] = 0.5f, first->t[2] = 1;
    d->at[0] = 0.6f, d->at[1] = 0.5f, d->at[2] = 1;
    /* a point over the body under the closed lid: with pop-ups the body keeps no headlight texels, they would glow with the lids down */
    d = &car.dummies[car.n_dummies++];
    memcpy(d->name, "HFRE", 5);
    d->at[0] = -0.25f, d->at[1] = 0.625f, d->at[2] = 0.25f;   /* at the hood's texel (0,0), which the lid's face does not cover */
    Nfs3Triangle *hood = &triangles[car.parts[0].first_triangle];
    hood->u[0] = 0, hood->t[0] = 1, hood->u[1] = 0.5f, hood->t[1] = 1, hood->u[2] = 0, hood->t[2] = 0.5f;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    PngImage mask;
    int popup = 0, headlight = 0;
    CHECK(m.mask != NULL && png_read(m.mask, m.mask_len, &mask) == PNG_OK);
    if (m.mask != NULL) {
        for (size_t i = 0; i < (size_t)mask.width * mask.height; i++) popup += mask.pixels[4 * i] == CAR_MASK_POPUP, headlight += mask.pixels[4 * i] == CAR_MASK_HEADLIGHT;
        CHECK(popup > 0 && headlight == 0);
        png_free(mask.pixels);
    }
    nfs3_model_free(&m);
    make_car();
}

/* High Stakes names them ":OL", one part with both raised lamps; only its cars' ":OL" is that */
static void high_stakes_popup_headlights(const uint8_t *tga, size_t len)
{
    static const float square[4][3] = { { 0, -0.1f, -0.1f }, { 0, 0.1f, -0.1f }, { 0, 0.1f, 0.1f }, { 0, -0.1f, 0.1f } };
    for (int hs = 1; hs >= 0; hs--) {
        if (hs) make_hs_car(); else make_car();
        part(":OL", 0.6f, 0.5f, 1, square, 4, 2, 0);
        car.n_vertices = nv, car.n_triangles = nt;
        Nfs3Model m;
        ExchangeError err = { { 0 } };
        CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
        ObjModel high;
        if (m.high != NULL && obj_read((const uint8_t *)m.high, strlen(m.high), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &high, &err)) {
            const int popup = object_named(&high, "popup");
            CHECK(hs ? popup >= 0 && faces_of(&high, popup) == 2 : popup < 0);
            obj_free(&high);
        } else {
            CHECK(!"the near model reads");
        }
        nfs3_model_free(&m);
    }
    make_car();
}

/* some of the disc's Need for Speed III cars are marked "top row first", yet their rows are stored as every other car's: that game
 * never reads the mark, and their picture must not come out upside down */
static void nfs3_rows_marked_top_first(const uint8_t *plain, size_t len)
{
    uint8_t tga[18 + 64];
    memcpy(tga, plain, len);
    make_car();
    car.tga_mark_wrong = 1;   /* as nfs3_fce_read sets for an FCE3 */
    Nfs3Model as_marked, unmarked;
    ExchangeError err = { { 0 } };
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &unmarked, &err));
    tga[17] |= 0x20;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &as_marked, &err));
    CHECK(as_marked.png_len == unmarked.png_len && memcmp(as_marked.png, unmarked.png, unmarked.png_len) == 0);
    nfs3_model_free(&as_marked);
    nfs3_model_free(&unmarked);
}

int main(void)
{
    make_car();
    uint8_t tga[18 + 64];
    const size_t len = make_tga(tga);
    Nfs3Model m;
    ExchangeError err = { { 0 } };
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    if (!m.high) { printf("%s\n%d checks, %d failures\n", err.message, checks, failures); return 1; }
    CHECK(fabs(m.scale - 128.0 * 1.9 / 2.0) < 0.01);

    ObjModel high, low;
    CHECK(obj_read((const uint8_t *)m.high, strlen(m.high), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &high, &err));
    CHECK(obj_read((const uint8_t *)m.low, strlen(m.low), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &low, &err));
    /* a colour out of range in the file (a damaged or edited disc) is clamped, not read outside the hue table */
    car.primary[0] = (Nfs3Colour){ -100, -5, 900, 0 };
    Nfs3Model wild;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &wild, &err));
    CHECK(wild.ramp[0] <= 63 && wild.ramp[0] == wild.ramp[1] && wild.ramp[1] == wild.ramp[2]);   /* no saturation: grey */
    nfs3_model_free(&wild);
    car.primary[0] = (Nfs3Colour){ 0, 255, 255, 0 };
    static const char *const WHEELS[4] = { "wheel_fl", "wheel_fr", "wheel_rl", "wheel_rr" };
    for (int w = 0; w < 4; w++) {
        const int o = object_named(&high, WHEELS[w]);
        CHECK(o >= 0 && faces_of(&high, o) == 1 && object_named(&low, WHEELS[w]) >= 0);
        if (o < 0) continue;
        const ObjObject *ob = &high.objects[o];
        const ObjVec3 *a = &high.vertices[ob->first_vertex];
        const double x = w % 2 == 0 ? -0.9 : 0.9, z = w < 2 ? -1 : 1;   /* l is -x; the front is -z */
        double lowest = 1e9;
        for (uint32_t i = 0; i < ob->vertex_count; i++) {
            CHECK(fabs(a[i].x - x) < 1e-5 && fabs(a[i].z - z) < 0.31);
            lowest = a[i].y < lowest ? a[i].y : lowest;
        }
        CHECK(fabs(lowest) < 1e-5);   /* the wheels stand on y 0 */
        const ObjFace *f = &high.faces[0];
        for (uint32_t i = 0; i < high.face_count; i++) if ((int)high.faces[i].object == o) f = &high.faces[i];
        ObjVec3 p[3];
        for (int k = 0; k < 3; k++) p[k] = high.vertices[high.corner_vertex[f->first + (uint32_t)k]];
        const double nx = (p[1].y - p[0].y) * (p[2].z - p[0].z) - (p[1].z - p[0].z) * (p[2].y - p[0].y);
        CHECK(nx * x > 0);   /* counter-clockwise seen from outside */
    }
    const int body = object_named(&high, "body"), two = object_named(&high, "outside_two");
    CHECK(body >= 0 && faces_of(&high, body) == 1);
    CHECK(two >= 0 && faces_of(&high, two) == 2);   /* the double-sided one, both ways */
    CHECK(object_named(&low, "outside_two") < 0);
    obj_free(&high), obj_free(&low);

    PngImage image;
    CHECK(png_read(m.png, m.png_len, &image) == PNG_OK && image.width == 4 && image.height == 4 && !image.indexed);
    if (image.pixels) {
        const uint8_t *top = image.pixels, *third = image.pixels + 2 * 16, *bottom = image.pixels + 3 * 16;
        CHECK(top[0] == 0 && top[2] == 200 && top[3] == 255);                    /* the fixed blue, the TGA's top */
        CHECK(third[3] == 0);                                                     /* clear stays clear */
        CHECK(bottom[12] > bottom[0] && bottom[12] > 200 && bottom[13] == 0 && bottom[14] == 0 && bottom[15] == 255);   /* paint tinted red, its shading kept */
        png_free(image.pixels);
    }
    CHECK(m.ramp[0] >= 50 && m.ramp[1] == 0 && m.ramp[2] == 0);
    for (int i = 1; i < NFS3_RAMP; i++) CHECK(m.ramp[3 * i] <= m.ramp[3 * (i - 1)]);
    CHECK(m.paints[0] == '\0' && m.mask == NULL);   /* one colour: nothing to choose */
    nfs3_model_free(&m);

    /* the car's own wheel, pictured from outside: the left front wheel's texels, here the TGA's blue top */
    for (int k = car.parts[2].first_triangle; k < car.parts[2].first_triangle + 2; k++)
        for (int c = 0; c < 3; c++) triangles[k].t[c] = 0.8f + 0.05f * (float)c;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    PngImage pic;
    CHECK(m.wheel != NULL && png_read(m.wheel, m.wheel_len, &pic) == PNG_OK && pic.width == pic.height && pic.width >= 64);
    if (m.wheel != NULL) {
        const uint8_t *middle = pic.pixels + 4 * (pic.width * (pic.height / 2) + pic.width / 2);
        CHECK(middle[0] == 0 && middle[1] == 0 && middle[2] == 200 && middle[3] == 255);
        png_free(pic.pixels);
    }
    nfs3_model_free(&m);

    /* more colours: the Color choices, each once, and the mask that says which texels they paint */
    car.n_colours = 4;
    car.primary[1] = (Nfs3Colour){ 170, 255, 255, 0 };   /* blue */
    car.primary[2] = car.primary[0];                     /* red again */
    car.primary[3] = (Nfs3Colour){ 170, 255, 200, 0 };   /* another blue */
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(strcmp(m.paints, "Red:ff0000,Blue:0000ff,Blue 2:0000c8") == 0);
    PngImage mask;
    CHECK(m.mask != NULL && png_read(m.mask, m.mask_len, &mask) == PNG_OK && mask.width == 4 && mask.height == 4);
    if (m.mask != NULL) {
        const uint8_t *top = mask.pixels, *bottom = mask.pixels + 3 * 16;
        CHECK(top[3] == 255 && top[0] == 255 && top[1] == 255 && top[2] == 255);   /* white: left as it is */
        CHECK(bottom[3] == 0 && bottom[15] == 0);                                  /* transparent: paint */
        png_free(mask.pixels);
    }
    nfs3_model_free(&m);

    /* the disc's own names; a colour with none is named by its hue, a name said twice gets a number */
    snprintf(car.colour_name[0], sizeof car.colour_name[0], "Rosso Corsa");
    snprintf(car.colour_name[3], sizeof car.colour_name[3], "rosso corsa");
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    CHECK(strcmp(m.paints, "Rosso Corsa:ff0000,Blue:0000ff,rosso corsa 2:0000c8") == 0);
    nfs3_model_free(&m);
    memset(car.colour_name, 0, sizeof car.colour_name);
    car.n_colours = 1;
    /* the game reads a texture's mask only when the texture's name is letters and digits (car_mask.h) */
    char texture[4];
    car_texture_entry_name(NFS3_MODEL_MATERIAL, NULL, 0, texture);
    for (int i = 0; i < 4; i++) CHECK(isalnum((unsigned char)texture[i]));

    /* some of the disc's cars name their parts otherwise: the near body is then the first part, the far one a "Med ..." */
    static const char *const ODD[PARTS] = { "hi body", "Med Falcon", "medium l front wheel", "medium r front wheel", "medium l rear wheel",
                                            "medium r rear wheel" };
    for (int i = 0; i < PARTS; i++) snprintf(car.parts[i].name, sizeof car.parts[i].name, "%s", ODD[i]);
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    if (m.high != NULL) {
        CHECK(obj_read((const uint8_t *)m.high, strlen(m.high), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &high, &err));
        CHECK(obj_read((const uint8_t *)m.low, strlen(m.low), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &low, &err));
        CHECK(object_named(&high, "outside_two") >= 0 && object_named(&low, "outside_two") < 0);   /* near from part 0, far from "Med" */
        CHECK(object_named(&high, "wheel_fl") >= 0);
        obj_free(&high), obj_free(&low);
    }
    nfs3_model_free(&m);
    make_car();

    /* High Stakes marks its paint with alpha 223 or 224; its 164 is the cabin's own colour and stays as it is */
    make_car();
    car.high_stakes = 1;
    car.n_colours = 2;
    car.primary[1] = (Nfs3Colour){ 170, 255, 255, 0 };
    for (int x = 0; x < 4; x++) tga[18 + x * 4 + 3] = x < 2 ? 223 : 224, tga[18 + 2 * 16 + x * 4 + 3] = 164, tga[18 + 2 * 16 + x * 4] = 200;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, NULL, &m, &err));
    PngImage hs_image, hs_mask;
    CHECK(m.png != NULL && png_read(m.png, m.png_len, &hs_image) == PNG_OK);
    CHECK(m.mask != NULL && png_read(m.mask, m.mask_len, &hs_mask) == PNG_OK);
    if (m.png != NULL && m.mask != NULL) {
        const uint8_t *cabin = hs_image.pixels + 16, *painted = hs_image.pixels + 3 * 16;   /* the TGA's third and bottom rows */
        CHECK(painted[12] > 200 && painted[13] == 0 && painted[14] == 0 && painted[15] == 255);
        CHECK(cabin[0] == 0 && cabin[2] == 200 && cabin[3] == 255);
        CHECK(hs_mask.pixels[3 * 16 + 3] == 0 && hs_mask.pixels[3 * 16 + 15] == 0 && hs_mask.pixels[16 + 3] == 255);
        png_free(hs_image.pixels), png_free(hs_mask.pixels);
    }
    nfs3_model_free(&m);
    make_car();

    /* High Stakes keeps the cabin, the driver and the mirrors apart from the body; the convertible's top is left off */
    static const float piece[3][3] = { { 0, 0, 0 }, { 0.5f, 0, 0 }, { 0, 0.5f, 0 } };
    static const char *const PIECES[EXTRA] = { ":OC", ":OLM", ":OT" };
    for (int hs = 0; hs < 2; hs++) {
        make_car();
        car.high_stakes = hs;
        for (int i = 0; i < EXTRA; i++) part(PIECES[i], 0, 1.0f + (float)i, 0, piece, 3, 1, 0);
        car.n_vertices = nv, car.n_triangles = nt;
        Nfs3Interior kept;
        nfs3_interior_default(&kept);
        kept.choice = NFS3_INTERIOR_KEEP;
        CHECK(nfs3_model_make(&car, tga, len, 1.9, &kept, &m, &err));
        ObjModel near, away;
        if (m.high != NULL && obj_read((const uint8_t *)m.high, strlen(m.high), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &near, &err)) {
            CHECK(faces_of(&near, object_named(&near, "body")) == (hs ? 3 : 1));
            obj_free(&near);
        } else {
            CHECK(!"the near model reads");
        }
        if (m.low != NULL && obj_read((const uint8_t *)m.low, strlen(m.low), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &away, &err)) {
            CHECK(faces_of(&away, object_named(&away, "body")) == 1);
            obj_free(&away);
        } else {
            CHECK(!"the far model reads");
        }
        nfs3_model_free(&m);
    }
    make_car();

    car.n_parts = PARTS - 1;   /* a wheel missing */
    CHECK(!nfs3_model_make(&car, tga, len, 0, NULL, &m, &err) && m.high == NULL && strstr(err.message, "wheel"));
    car.n_parts = PARTS;
    CHECK(!nfs3_model_make(&car, tga, 40, 0, NULL, &m, &err) && m.png == NULL);
    high_stakes_interior(tga, len);
    police_lamps();
    reverse_lamps();
    make_tga(tga);   /* an earlier test rewrote its alphas */
    light_points(tga, len);
    nfs3_windows(tga, len);
    popup_headlights(tga, len);
    high_stakes_popup_headlights(tga, len);
    nfs3_rows_marked_top_first(tga, len);
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
