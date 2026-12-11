#include "game/sys/analog_steer.h"

/* 004baff0: wheel or stick steering by distance from the centre. */
static const int32_t STEPS[ANALOG_STEER_STEPS] = {
    0x3333, 0x6666, 0xb333, 0x10000, 0x16666, 0x1cccc, 0x24ccc, 0x2cccc, 0x36666, 0x40000, 0x4cccc,
    0x5b333, 0x69999, 0x78000, 0x88000, 0x98000, 0xa8000, 0xb8000, 0xc8000, 0xd8000, 0xe8000, 0xf8000,
    0x108000, 0x118000, 0x128000, 0x138000, 0x14b333, 0x15e666, 0x173333, 0x184ccc, 0x199999, 0x1ae666,
    0x1c8000
};

int32_t analog_steer_target(int32_t pos)
{
    const int32_t far = pos < 0 ? -pos : pos;
    const int32_t lock = far < ANALOG_STEER_STEPS ? STEPS[far] : ANALOG_STEER_FULL;
    return pos < 0 ? -lock : lock;
}
