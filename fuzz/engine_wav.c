/* A car's engine loop (a mod's WAV) */
#include "fuzz/fuzz.h"
#include "formats/engine_wav.h"

#include <stdlib.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    WavInfo info;
    uint8_t *pcm = NULL;
    if (engine_wav_read(data, size, &info, &pcm) == NULL) free(pcm);
    return 0;
}
