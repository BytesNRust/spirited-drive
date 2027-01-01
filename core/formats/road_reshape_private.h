/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What road_reshape.c (the reshaped stretch) and road_reshape_splice.c (cut and repeated segments) share: the TRI's rows and angles. */
#ifndef TNFS_ROAD_RESHAPE_PRIVATE_H
#define TNFS_ROAD_RESHAPE_PRIVATE_H

#include <math.h>
#include <stdint.h>

enum { ROW_BASE = 0x18, ROW_SIZE = 66, ROW_POINTS = 11, SIDE_POINTS = 5, ROAD_POINTS = 2 };   /* a row: middle, 5 right, 5 left; of a side, edge and shoulder */
enum { ANGLE_TURN = 0x4000 };
#define PI 3.14159265358979323846

static inline int get_i16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static inline void put_i16(uint8_t *p, int v)
{
    const int c = v < -32768 ? -32768 : v > 32767 ? 32767 : v;
    p[0] = (uint8_t)c;
    p[1] = (uint8_t)((uint16_t)c >> 8);
}
static inline int32_t get_i32(const uint8_t *p) { return (int32_t)(p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24); }
static inline void put_i32(uint8_t *p, int32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)((uint32_t)v >> (8 * i)); }
static inline double radians(int angle) { return (double)angle / ANGLE_TURN * 2 * PI; }
static inline int wrapped(int angle)
{
    angle &= ANGLE_TURN - 1;
    return angle > ANGLE_TURN / 2 ? angle - ANGLE_TURN : angle;
}
static inline void rotate(uint8_t *x, uint8_t *z, int angle)
{
    const double c = cos(radians(angle)), s = sin(radians(angle));
    const int vx = get_i16(x), vz = get_i16(z);
    put_i16(x, (int)lround(vx * c + vz * s));
    put_i16(z, (int)lround(vz * c - vx * s));
}

#endif
