/* A PlayStation sound bank: the sounds listed and decoded, and the input decoded as one */
#include "fuzz/fuzz.h"
#include "formats/psx_vag.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static PsxVag sounds[64];
    static int16_t pcm[1 << 20];
    const int n = psx_vag_list(data, size, sounds, 64);
    for (int i = 0; i < n; i++) (void)psx_vag_decode(sounds[i].data, sounds[i].size, pcm, sizeof pcm / sizeof pcm[0]);
    const size_t got = psx_vag_decode(data, size, pcm, sizeof pcm / sizeof pcm[0]);
    (void)psx_vag_loop(pcm, got);
    return 0;
}
