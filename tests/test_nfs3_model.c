/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up Need for Speed III car turned into what car import takes (formats/nfs3_model.h). */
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
enum { PARTS = 6, EXTRA = 3, VERTS = 3 + 3 + 4 * 4 + 3 * EXTRA, TRIS = 2 + 1 + 4 * 2 + EXTRA };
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

int main(void)
{
    make_car();
    uint8_t tga[18 + 64];
    const size_t len = make_tga(tga);
    Nfs3Model m;
    ExchangeError err = { { 0 } };
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &m, &err));
    if (!m.high) { printf("%s\n%d checks, %d failures\n", err.message, checks, failures); return 1; }
    CHECK(fabs(m.scale - 130.0 * 1.9 / 2.0) < 0.01);

    ObjModel high, low;
    CHECK(obj_read((const uint8_t *)m.high, strlen(m.high), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &high, &err));
    CHECK(obj_read((const uint8_t *)m.low, strlen(m.low), (const uint8_t *)NFS3_MODEL_MTL, strlen(NFS3_MODEL_MTL), &low, &err));
    /* a colour out of range in the file (a damaged or edited disc) is clamped, not read outside the hue table */
    car.primary[0] = (Nfs3Colour){ -100, -5, 900, 0 };
    Nfs3Model wild;
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &wild, &err));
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
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &m, &err));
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
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &m, &err));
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
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &m, &err));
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
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &m, &err));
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
    CHECK(nfs3_model_make(&car, tga, len, 1.9, &m, &err));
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
        CHECK(nfs3_model_make(&car, tga, len, 1.9, &m, &err));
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
    CHECK(!nfs3_model_make(&car, tga, len, 0, &m, &err) && m.high == NULL && strstr(err.message, "wheel"));
    car.n_parts = PARTS;
    CHECK(!nfs3_model_make(&car, tga, 40, 0, &m, &err) && m.png == NULL);
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
