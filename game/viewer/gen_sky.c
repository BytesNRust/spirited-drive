#include "viewer/gen_sky.h"

#include <stddef.h>
#include <string.h>

/* by the hour: the sky at the horizon and at the top, and its clouds */
static const uint8_t LOW[GEN_SKY_HOURS][3] = { { 236, 184, 160 }, { 180, 208, 236 }, { 250, 116, 40 }, { 30, 40, 70 } };
static const uint8_t TOP[GEN_SKY_HOURS][3] = { { 78, 104, 166 }, { 60, 105, 200 }, { 72, 52, 112 }, { 4, 6, 18 } };
static const uint8_t CLOUD[GEN_SKY_HOURS][3] = { { 250, 214, 204 }, { 246, 248, 252 }, { 252, 152, 112 }, { 44, 52, 74 } };

void gen_sky_colour(GenSkyHour hour, float t, uint8_t rgb[3])
{
    const float k = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    for (int c = 0; c < 3; c++) rgb[c] = (uint8_t)((float)LOW[hour][c] + (float)(TOP[hour][c] - LOW[hour][c]) * k + 0.5f);
}

void gen_sky_cloud_colour(GenSkyHour hour, uint8_t rgb[3]) { memcpy(rgb, CLOUD[hour], 3); }

enum { OCTAVES = 5, COARSE = 8, FINE = COARSE << (OCTAVES - 1) };

/* value noise in five octaves, each a whole number of cells across, so the picture tiles */
void gen_sky_clouds(GenSkyHour hour, uint8_t *cover)
{
    static float grid[OCTAVES][FINE * FINE];
    uint32_t n = 2463534242u + (uint32_t)hour * 2654435761u;
    for (int o = 0; o < OCTAVES; o++)
        for (int i = 0; i < FINE * FINE; i++) n ^= n << 13, n ^= n >> 17, n ^= n << 5, grid[o][i] = (float)(n & 0xFFFF) / 65535.0f;
    for (int y = 0; y < GEN_SKY_CLOUD_SIDE; y++)
        for (int x = 0; x < GEN_SKY_CLOUD_SIDE; x++) {
            float sum = 0.0f, amp = 0.5f;
            for (int o = 0; o < OCTAVES; o++, amp *= 0.55f) {
                const int cells = COARSE << o;
                const float fx = (float)x * (float)cells / GEN_SKY_CLOUD_SIDE, fy = (float)y * (float)cells / GEN_SKY_CLOUD_SIDE;
                const int ix = (int)fx, iy = (int)fy;
                float tx = fx - (float)ix, ty = fy - (float)iy;
                tx = tx * tx * (3 - 2 * tx), ty = ty * ty * (3 - 2 * ty);
                const float *const g = grid[o], *const up = g + (size_t)(iy % cells) * FINE, *const down = g + (size_t)((iy + 1) % cells) * FINE;
                const float a = up[ix % cells], b = up[(ix + 1) % cells], c = down[ix % cells], d = down[(ix + 1) % cells];
                sum += amp * ((a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty);
            }
            const float k = (sum - 0.56f) / 0.22f;
            cover[(size_t)y * GEN_SKY_CLOUD_SIDE + x] = (uint8_t)(k <= 0 ? 0 : k >= 1 ? 255 : 255 * k * k * (3 - 2 * k));
        }
}

int gen_sky_disc(int dx, int dy, int r)
{
    enum { SUB = 4 };   /* samples a side in the pixel, in eighths of it */
    const long radius = 2L * SUB * r;
    int inside = 0;
    for (int j = 0; j < SUB; j++)
        for (int i = 0; i < SUB; i++) {
            const long x = 2L * SUB * dx - SUB + 2 * i + 1, y = 2L * SUB * dy - SUB + 2 * j + 1;
            inside += x * x + y * y <= radius * radius;
        }
    return (inside * 255 + SUB * SUB / 2) / (SUB * SUB);
}
