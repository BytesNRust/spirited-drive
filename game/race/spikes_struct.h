/* port (pursuit): a spike strip a patrol leaves in a lane, a part of the race's state. */
#ifndef TNFS_SPIKES_STRUCT_H
#define TNFS_SPIKES_STRUCT_H

#include <stdint.h>

typedef struct {
    int32_t node;
    int32_t lateral, half;   /* its middle across the road and half its length, 16.16 metres */
    uint8_t arming;          /* the steps it still blinks; it bites at 0 */
    uint8_t laid;            /* 0: no strip */
} SpikeStrip;

#endif
