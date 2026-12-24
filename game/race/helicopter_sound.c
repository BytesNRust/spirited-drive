#include "game/race/helicopter_sound.h"

enum { METRE = 32, WHOLE = 40, FADES = 300, NONE = 400, PAN_MIDDLE = 0x40, PAN_REACH = 0x30 };

static int64_t root(int64_t v)
{
    int64_t r = 0;
    for (int64_t bit = (int64_t)1 << 31; bit != 0; bit >>= 1)
        if ((r + bit) * (r + bit) <= v) r += bit;
    return r;
}

static int64_t length(int64_t x, int64_t y, int64_t z)
{
    return root(x * x + y * y + z * z);
}

int helicopter_sound_volume(const int32_t camera[3], int cockpit)
{
    const int64_t far = length(camera[0] / METRE, camera[1] / METRE, camera[2] / METRE);
    int64_t percent = far <= WHOLE ? 100 : 100 * WHOLE / far;
    if (far >= NONE) percent = 0;
    else if (far > FADES) percent = percent * (NONE - far) / (NONE - FADES);
    return (int)(cockpit ? percent / 2 : percent);
}

int helicopter_sound_pan(const int32_t camera[3])
{
    const int64_t far = length(camera[0], 0, camera[2]);
    return far < METRE ? PAN_MIDDLE : PAN_MIDDLE + (int)(camera[0] * (int64_t)PAN_REACH / far);
}
