#include "formats/engine_wav.h"

#include <stdlib.h>
#include <string.h>

const char *engine_wav_read(const uint8_t *data, size_t len, WavInfo *info, uint8_t **pcm)
{
    uint8_t *samples = NULL;
    const WavResult read = wav_read(data, len, info, &samples);
    if (read != WAV_OK) return wav_result_str(read);
    const char *why = NULL;
    if (info->rate < ENGINE_WAV_RATE_MIN || info->rate > ENGINE_WAV_RATE_MAX) why = "its rate is not 8000 to 48000 Hz";
    else if (info->frames < info->rate / ENGINE_WAV_PER_SECOND) why = "it is shorter than a twentieth of a second";
    else if (info->frames > (size_t)info->rate * ENGINE_WAV_SECONDS_MAX) why = "it is longer than 10 seconds";
    if (why == NULL) {
        const size_t bytes = info->frames * (size_t)info->bits / 8 * (size_t)info->channels;
        uint8_t *padded = realloc(samples, bytes + ENGINE_WAV_PAD);
        if (padded != NULL) {
            memset(padded + bytes, 0, ENGINE_WAV_PAD);
            *pcm = padded;
            return NULL;
        }
        why = wav_result_str(WAV_ERR_MEMORY);
    }
    free(samples);
    return why;
}
