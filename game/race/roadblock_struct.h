/* port (pursuit): what lies on the road before a roadblock, a part of the race's state. */
#ifndef TNFS_ROADBLOCK_STRUCT_H
#define TNFS_ROADBLOCK_STRUCT_H

#include <stdint.h>

enum { ROADBLOCKS = 4, ROADBLOCK_PIECES = 3 };

typedef struct {
    int32_t node;            /* its first patrol's */
    int32_t middle, apart;   /* the middle piece's place across the road and the gap to the next, 16.16 metres */
    uint16_t burn;           /* the steps left once the patrols are gone; 0 no roadblock */
    uint8_t standing;        /* a bit for each cone not knocked down */
} Roadblock;

#endif
