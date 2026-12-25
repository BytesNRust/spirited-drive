/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A Gran Turismo 2 car turned into car import's pieces, on a car made up here (nothing of a disc). */
#include "formats/car_mask_codec.h"
#include "formats/gt2_car_model.h"
#include "formats/png.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* the OBJ's vertex `n` (from 1) */
static int vertex_at(const char *obj, int n, double v[3])
{
    for (const char *line = obj; line != NULL; line = strchr(line, '\n'), line = line ? line + 1 : NULL)
        if (line[0] == 'v' && line[1] == ' ' && --n == 0) return sscanf(line + 2, "%lf %lf %lf", &v[0], &v[1], &v[2]) == 3;
    return 0;
}

static int count_of(const char *text, const char *what)
{
    int n = 0;
    for (const char *at = strstr(text, what); at != NULL; at = strstr(at + 1, what)) n++;
    return n;
}

/* the body's faces come before the first wheel; `which` (from 0) one's first corner */
static int body_corner(const char *obj, int which, double v[3])
{
    const char *line = obj;
    while (line != NULL && (line = strstr(line, "\nf ")) != NULL) {
        if (which-- == 0) { int n = 0, t = 0; return sscanf(line + 3, "%d/%d", &n, &t) == 2 && vertex_at(obj, n, v); }
        line++;
    }
    return 0;
}

int main(void)
{
    /* a car whose front is at +z in the file: a panel in the back plane (z -2), and over it, with the same corners, a decal */
    static float vertices[4][3] = { { -0.5f, 0.5f, -2 }, { 0.5f, 0.5f, -2 }, { 0.5f, 0, -2 }, { -0.5f, 0, -2 } };
    static Gt2Face faces[3];
    for (int f = 0; f < 2; f++) {
        faces[f] = (Gt2Face){ .v = { 0, 1, 2, 3 }, .corners = 4, .textured = 1, .palette = f };
        const uint8_t u[4] = { 0, 9, 9, 0 }, t[4] = { 0, 0, 9, 9 };
        memcpy(faces[f].u, u, 4), memcpy(faces[f].t, t, 4);
        for (int i = 0; i < 4; i++) faces[f].t[i] = (uint8_t)(t[i] + 20 * f);
    }
    faces[2] = (Gt2Face){ .v = { 0, 1, 2 }, .corners = 3 };   /* no picture: left out */

    Gt2Mesh mesh = { .n_lods = 1 };
    mesh.lods[0] = (Gt2Lod){ .vertices = vertices, .n_vertices = 4, .faces = faces, .n_faces = 3 };
    for (int w = 0; w < GT2_WHEELS; w++) {
        mesh.wheels[w][0] = w & 1 ? 0.75f : -0.75f;
        mesh.wheels[w][1] = 0.25f;
        mesh.wheels[w][2] = w < 2 ? 1.25f : -1.25f;
    }
    static Gt2Picture picture;
    picture.n_paints = 1;
    picture.palettes[0][0][1] = 0x001F;   /* red, everywhere on the panel */
    picture.palettes[0][1][2] = 0x7C00;   /* blue, on the decal's left half; its right half is colour 0, clear */
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 10; x++) picture.sheet[y][x] = 1, picture.sheet[y + 20][x] = x < 5 ? 2 : 0;

    ExchangeError err = { { 0 } };
    Nfs3Model m;
    CHECK(gt2_car_model_make(&mesh, &picture, 0.25f, &m, &err));
    if (failures) return printf("%s\n", err.message), 1;

    PngImage image;
    CHECK(png_read(m.png, m.png_len, &image) == PNG_OK);
    if (image.pixels != NULL && image.width == 256 && image.height == 256) {
        const uint8_t *red = image.pixels + 4 * (256 * 4 + 4), *blue = image.pixels + 4 * (256 * 24 + 2), *clear = image.pixels + 4 * (256 * 24 + 7);
        CHECK(red[0] == 248 && red[1] == 0 && red[3] == 255);
        CHECK(blue[2] == 248 && blue[0] == 0 && blue[3] == 255);
        CHECK(clear[3] == 0);
    } else CHECK(!"a 256 x 256 picture");
    png_free(image.pixels);

    /* two faces of the body and one a wheel; the textureless one is gone */
    CHECK(count_of(m.high, "\nf ") == 6);
    CHECK(count_of(m.high, "o wheel_fl") == 1 && count_of(m.high, "o wheel_rr") == 1);
    double panel[3], decal[3];
    CHECK(body_corner(m.high, 0, panel) && body_corner(m.high, 1, decal));
    /* turned: the back is at +z; the wheels' bottom (0.25 - 0.25) on y 0; the decal 15 mm further out than the panel */
    CHECK(fabs(panel[2] - 2) < 1e-5 && fabs(panel[1] - 0.5) < 1e-5);
    CHECK(fabs(decal[2] - 2.015) < 1e-5 && fabs(decal[0] - panel[0]) < 1e-5);
    const char *front_left = strstr(m.high, "o wheel_fl");
    double corner[3] = { 0 };
    CHECK(front_left != NULL && sscanf(strstr(front_left, "\nv ") + 3, "%lf %lf %lf", &corner[0], &corner[1], &corner[2]) == 3);
    CHECK(fabs(corner[0] + 0.75) < 1e-5 && fabs(corner[1]) < 1e-5 && fabs(corner[2] + 1.0) < 1e-5);

    CHECK(m.low != NULL && count_of(m.low, "\nf ") == 6);
    CHECK(m.scale == 128 && m.wheel != NULL && m.wheel_len > 8 && m.paints[0] == '\0' && m.mask == NULL);
    CHECK(m.ramp[0] >= m.ramp[3 * (NFS3_RAMP - 1)] && m.ramp[0] > 0);
    nfs3_model_free(&m);

    /* a second paint turns the panel green and leaves the decal: both are the card's colours, and the mask paints the panel only */
    picture.n_paints = 2;
    memcpy(picture.palettes[1], picture.palettes[0], sizeof picture.palettes[0]);
    picture.palettes[1][0][1] = 0x03E0;
    CHECK(gt2_car_model_make(&mesh, &picture, 0.25f, &m, &err));
    CHECK(strcmp(m.paints, "Red:f80000,Green:00f800") == 0);
    PngImage mask = { 0 };
    CHECK(m.mask != NULL && png_read(m.mask, m.mask_len, &mask) == PNG_OK);
    if (mask.pixels != NULL && mask.width == 256 && mask.height == 256) {
        CHECK(mask.pixels[4 * (256 * 4 + 4) + 3] == 0);        /* the panel: paint */
        CHECK(mask.pixels[4 * (256 * 24 + 2)] == 192 && mask.pixels[4 * (256 * 24 + 2) + 3] == 255);   /* the decal: kept, shining as the body */
    } else CHECK(!"a 256 x 256 mask");
    png_free(mask.pixels);
    nfs3_model_free(&m);
    picture.n_paints = 1;

    /* the lamps: the night file's marked entries. In the back red is a brake light, amber a position light and white a reversing light; in
     * the front any is a headlight. One colour of paint, so no choices */
    static float lamps[8][3] = { { -0.5f, 0.5f, -2 }, { 0.5f, 0.5f, -2 }, { 0.5f, 0, -2 }, { -0.5f, 0, -2 },
                                 { -0.5f, 0.5f, 2 }, { 0.5f, 0.5f, 2 }, { 0.5f, 0, 2 }, { -0.5f, 0, 2 } };
    static Gt2Face lamp[4];
    for (int f = 0; f < 4; f++) {
        lamp[f] = (Gt2Face){ .v = { 0, 1, 2, 3 }, .corners = 4, .textured = 1, .palette = 2 };
        const uint8_t u[4] = { 0, 9, 9, 0 }, t[4] = { 0, 0, 9, 9 };
        memcpy(lamp[f].u, u, 4);
        for (int i = 0; i < 4; i++) lamp[f].t[i] = (uint8_t)(t[i] + 40 + 20 * f);
    }
    for (int i = 0; i < 4; i++) lamp[3].v[i] = (uint16_t)(4 + i);   /* in the front */
    picture.palettes[0][2][1] = 0x001F, picture.palettes[0][2][2] = 0x02DF, picture.palettes[0][2][3] = 0x7FFF;   /* red, amber, white */
    picture.palettes[0][2][4] = 0x4210;                                                                          /* grey, not marked */
    picture.lights[2] = 1 << 1 | 1 << 2 | 1 << 3;
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 10; x++) {
            picture.sheet[y + 40][x] = 1, picture.sheet[y + 60][x] = 2, picture.sheet[y + 80][x] = x < 5 ? 3 : 4, picture.sheet[y + 100][x] = 1;
        }
    mesh.lods[0].vertices = lamps, mesh.lods[0].n_vertices = 8, mesh.lods[0].faces = lamp, mesh.lods[0].n_faces = 4;
    CHECK(gt2_car_model_make(&mesh, &picture, 0.25f, &m, &err));
    PngImage lit = { 0 };
    CHECK(m.paints[0] == '\0' && m.mask != NULL && png_read(m.mask, m.mask_len, &lit) == PNG_OK);
    if (lit.pixels != NULL && lit.width == 256 && lit.height == 256) {
        CHECK(lit.pixels[4 * (256 * 44 + 4)] == CAR_MASK_BRAKE);
        CHECK(lit.pixels[4 * (256 * 64 + 4)] == CAR_MASK_POSITION);
        CHECK(lit.pixels[4 * (256 * 84 + 2)] == CAR_MASK_REVERSE);
        CHECK(lit.pixels[4 * (256 * 84 + 7)] == CAR_MASK_BODY);
        CHECK(lit.pixels[4 * (256 * 104 + 4)] == CAR_MASK_HEADLIGHT);
    } else CHECK(!"a 256 x 256 mask of the lamps");
    png_free(lit.pixels);
    nfs3_model_free(&m);
    memset(picture.lights, 0, sizeof picture.lights);
    mesh.lods[0].vertices = vertices, mesh.lods[0].n_vertices = 4;

    mesh.lods[0].faces = &faces[2], mesh.lods[0].n_faces = 1;
    CHECK(!gt2_car_model_make(&mesh, &picture, 0, &m, &err));
    CHECK(m.high == NULL && m.png == NULL && err.message[0] != '\0');

    printf("gt2_car_model: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
