#include "game/viewer/helicopter_draw.h"

#include "core/raster/flat.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { BLUE, WHITE, GLASS, DARK, STEEL, LAMP, PAINTS, LEVELS = 4 };
enum {
    RING = 8, STATIONS = 8,        /* the body: rings of points from the nose to the tail */
    MAX_FACES = 96,
    CLEAR = 255,                   /* not a colour to draw with */
    NEAR_Z = 64,
    FAR_OUT = 8192,                /* a corner this far off the screen: too near to draw */
    BLINK_TICKS = 60, FLASH_TICKS = 10
};

#define METRE 65536.0f
#define TAU 6.2831853f
#define ROTOR 4.6f
#define TAIL_ROTOR 0.75f
#define LEAN_AT 60.0f              /* metres a second: flying this fast its nose is down by LEAN */
#define LEAN 0.22f                 /* radians, some 13 degrees */

typedef struct { float x, y, z; } Point;   /* metres: right, up, towards the nose */

static const uint8_t PAINT[PAINTS][3] = { { 25, 50, 130 }, { 225, 225, 230 }, { 60, 80, 100 }, { 35, 35, 40 }, { 120, 120, 125 }, { 255, 30, 20 } };

/* where along the body, half its width, its belly and its roof */
static const struct { float z, half, low, high; } STATION[STATIONS] = {
    { 2.3f, 0.12f, -0.35f, -0.15f }, { 1.9f, 0.55f, -0.7f, 0.15f }, { 1.0f, 0.8f, -0.85f, 0.75f }, { -0.4f, 0.82f, -0.85f, 0.9f },
    { -1.5f, 0.6f, -0.55f, 0.85f }, { -2.4f, 0.22f, 0.1f, 0.6f }, { -5.6f, 0.1f, 0.35f, 0.55f }, { -6.0f, 0.04f, 0.4f, 0.5f }
};

typedef struct {
    int32_t corner[8];
    float depth;
    uint8_t colour;
} Face;

static struct {
    const HelicopterHost *host;
    float side[3], up[3], nose[3];   /* the model's axes in the world */
    const int32_t *place;
    uint8_t colours[PAINTS][LEVELS];
    Face faces[MAX_FACES];
    int count, spoilt;               /* spoilt: a corner is not before the camera */
} d;

static uint8_t nearest(const uint8_t *palette, const float rgb[3])
{
    int best = 0;
    float best_d = -1;
    for (int i = 0; i < CLEAR; i++) {
        float far = 0;
        for (int c = 0; c < 3; c++) {
            const float e = (float)palette[i * 3 + c] - rgb[c];
            far += e * e;
        }
        if (best_d < 0 || far < best_d) best = i, best_d = far;
    }
    return (uint8_t)best;
}

static void make_colours(int lit)
{
    for (int p = 0; p < PAINTS; p++)
        for (int l = 0; l < LEVELS; l++) {
            const float share = p == LAMP ? 1.0f : (0.55f + 0.15f * (float)l) * (d.host->dark ? 0.3f : 1.0f);
            float rgb[3];
            for (int c = 0; c < 3; c++) rgb[c] = (float)PAINT[p == LAMP && !lit ? DARK : p][c] * share;
            d.colours[p][l] = nearest(d.host->palette, rgb);
        }
}

static void set_axes(const Helicopter *h)
{
    const float turn = (float)h->heading * TAU / 65536.0f, s = sinf(turn), c = cosf(turn);
    const float ahead = ((float)h->velocity[0] * s + (float)h->velocity[2] * c) / METRE / LEAN_AT;
    const float lean = LEAN * (ahead > 1 ? 1 : ahead < -1 ? -1 : ahead), down = sinf(lean), level = cosf(lean);
    memcpy(d.side, (float[3]){ c, 0, -s }, sizeof d.side);
    memcpy(d.up, (float[3]){ s * down, level, c * down }, sizeof d.up);
    memcpy(d.nose, (float[3]){ s * level, -down, c * level }, sizeof d.nose);
}

/* one flat polygon of four corners, its light by how much it looks up (0 to 1) */
static void face(const Point at[4], int paint, float upward)
{
    if (d.count == MAX_FACES || d.spoilt) return;
    Face *const f = &d.faces[d.count];
    f->depth = 0;
    for (int k = 0; k < 4; k++) {
        int32_t place[3], camera[3], screen[2];
        for (int a = 0; a < 3; a++) place[a] = d.place[a] + (int32_t)((at[k].x * d.side[a] + at[k].y * d.up[a] + at[k].z * d.nose[a]) * METRE);
        if (!d.host->world_screen(place, camera, screen) || camera[2] < NEAR_Z || abs(screen[0]) > FAR_OUT || abs(screen[1]) > FAR_OUT) {
            d.spoilt = 1;
            return;
        }
        f->corner[2 * k] = screen[0], f->corner[2 * k + 1] = screen[1];
        f->depth += (float)camera[2];
    }
    const int level = (int)(upward * LEVELS);
    f->colour = d.colours[paint][level < 0 ? 0 : level >= LEVELS ? LEVELS - 1 : level];
    d.count++;
}

/* a box between two corners */
static void box(Point a, Point b, int paint)
{
    face((Point[4]){ { a.x, b.y, a.z }, { b.x, b.y, a.z }, { b.x, b.y, b.z }, { a.x, b.y, b.z } }, paint, 1);
    face((Point[4]){ { a.x, a.y, a.z }, { a.x, b.y, a.z }, { a.x, b.y, b.z }, { a.x, a.y, b.z } }, paint, 0.4f);
    face((Point[4]){ { b.x, a.y, a.z }, { b.x, b.y, a.z }, { b.x, b.y, b.z }, { b.x, a.y, b.z } }, paint, 0.4f);
}

static Point ring(int station, int k)
{
    const float turn = TAU * ((float)k + 0.5f) / RING, middle = (STATION[station].low + STATION[station].high) / 2;
    const float round = 1.08f;   /* the ring's points lie a little outside, its flats on the body's size */
    return (Point){ sinf(turn) * STATION[station].half * round, middle + cosf(turn) * (STATION[station].high - middle) * round, STATION[station].z };
}

static void body(void)
{
    for (int s = 0; s + 1 < STATIONS; s++)
        for (int k = 0; k < RING; k++) {
            const Point at[4] = { ring(s, k), ring(s, (k + 1) % RING), ring(s + 1, (k + 1) % RING), ring(s + 1, k) };
            const float upward = 0.5f + 0.5f * cosf(TAU * ((float)k + 1) / RING);
            const int top = upward > 0.6f, side = !top && upward > 0.4f;
            const int paint = s == 1 && (top || side) ? GLASS : s == 2 && side ? GLASS : side && s < 5 ? WHITE : BLUE;
            face(at, paint, upward);
        }
}

/* a blade from the hub: `along` and `across` the turning plane's axes */
static void blade(Point hub, Point along, Point across, float reach, float half, float turn)
{
    const float c = cosf(turn), s = sinf(turn);
    const Point way = { along.x * c + across.x * s, along.y * c + across.y * s, along.z * c + across.z * s };
    const Point wide = { across.x * c - along.x * s, across.y * c - along.y * s, across.z * c - along.z * s };
    Point at[4];
    for (int k = 0; k < 4; k++) {
        const float out = k == 1 || k == 2 ? reach : 0, off = k < 2 ? -half : half;
        at[k] = (Point){ hub.x + way.x * out + wide.x * off, hub.y + way.y * out + wide.y * off, hub.z + way.z * out + wide.z * off };
    }
    face(at, DARK, 0.6f);
}

static void rotors(uint32_t tick)
{
    const Point right = { 1, 0, 0 }, up = { 0, 1, 0 }, nose = { 0, 0, 1 };
    const float turn = (float)(tick % 1024) * 0.55f;
    for (int k = 0; k < 4; k++) blade((Point){ 0, 1.5f, -0.4f }, right, nose, ROTOR, 0.13f, turn + TAU * (float)k / 4);
    for (int k = 0; k < 2; k++) blade((Point){ 0.2f, 0.75f, -5.8f }, up, nose, TAIL_ROTOR, 0.08f, 1.7f * turn + TAU * (float)k / 2);
}

static void fittings(void)
{
    box((Point){ -0.12f, 0.8f, -0.55f }, (Point){ 0.12f, 1.5f, -0.25f }, STEEL);         /* the mast */
    face((Point[4]){ { 0, 0.45f, -5.2f }, { 0, 1.6f, -6.0f }, { 0, 1.6f, -6.4f }, { 0, 0.45f, -6.0f } }, WHITE, 0.6f);   /* the fin */
    face((Point[4]){ { 0, 0.45f, -5.4f }, { 0, -0.15f, -6.0f }, { 0, -0.15f, -6.2f }, { 0, 0.45f, -6.0f } }, BLUE, 0.4f);
    face((Point[4]){ { -0.9f, 0.45f, -4.7f }, { 0.9f, 0.45f, -4.7f }, { 0.9f, 0.45f, -5.1f }, { -0.9f, 0.45f, -5.1f } }, BLUE, 0.8f);
    for (int k = -1; k <= 1; k += 2) {
        const float x = 0.95f * (float)k;
        box((Point){ x - 0.05f, -1.4f, -1.6f }, (Point){ x + 0.05f, -1.3f, 1.6f }, STEEL);   /* the skid and its two legs */
        for (int leg = 0; leg < 2; leg++) {
            const float z = leg ? 0.8f : -0.8f;
            face((Point[4]){ { x, -1.3f, z - 0.05f }, { x * 0.6f, -0.7f, z - 0.05f }, { x * 0.6f, -0.7f, z + 0.05f }, { x, -1.3f, z + 0.05f } }, STEEL, 0.4f);
        }
    }
    box((Point){ -0.12f, -1.08f, -0.2f }, (Point){ 0.12f, -0.85f, 0.05f }, LAMP);
}

static int farther(const void *a, const void *b)
{
    const float x = ((const Face *)a)->depth, y = ((const Face *)b)->depth;
    return x < y ? 1 : x > y ? -1 : 0;
}

void helicopter_draw(const HelicopterHost *host, const Helicopter *h, uint32_t tick)
{
    if (!h->flying) return;
    d.host = host, d.place = h->place, d.count = d.spoilt = 0;
    set_axes(h);
    make_colours(tick % BLINK_TICKS < FLASH_TICKS);
    body();
    fittings();
    rotors(tick);
    if (d.spoilt) return;
    qsort(d.faces, (size_t)d.count, sizeof d.faces[0], farther);
    for (int i = 0; i < d.count; i++) flat_polygon_merge(host->target, d.faces[i].colour, 4, d.faces[i].corner);
}
