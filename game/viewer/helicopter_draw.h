/* port (pursuit): the police helicopter's picture: our own small model of flat polygons in the frame's palette, far faces first. */
#ifndef TNFS_HELICOPTER_DRAW_H
#define TNFS_HELICOPTER_DRAW_H

#include "core/raster/quad.h"
#include "game/race/helicopter_struct.h"

typedef struct {
    const QuadTarget *target;
    const uint8_t *palette;   /* 768 bytes */
    int (*world_screen)(const int32_t place[3], int32_t camera[3], int32_t screen[2]);
    int dark;                 /* night: its paint is dim, its lamps are not */
} HelicopterHost;

/* The tick turns the rotors and blinks the lamp. Nothing is drawn of one that does not fly or is not wholly before the camera. */
void helicopter_draw(const HelicopterHost *host, const Helicopter *h, uint32_t tick);

#endif
