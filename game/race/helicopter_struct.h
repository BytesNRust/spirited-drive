/* port (pursuit): the police helicopter, a part of the race's state. */
#ifndef TNFS_HELICOPTER_STRUCT_H
#define TNFS_HELICOPTER_STRUCT_H

#include <stdint.h>

typedef struct {
    int32_t place[3];        /* 16.16 metres, as the road's nodes */
    int32_t velocity[3];     /* 16.16 metres a second */
    uint16_t heading;        /* where the nose points, 0x10000 a turn, 0 towards +z, a quarter towards +x */
    uint16_t alone;          /* the steps since it last saw a chased racer */
    uint8_t flying;          /* 0: not there */
    int8_t racer;            /* the racer it follows as slot + 1, 0 none */
} Helicopter;

#endif
