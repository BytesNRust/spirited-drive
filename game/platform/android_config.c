#include "game/platform/android_config.h"

#include <stdio.h>
#include <string.h>

bool android_classic_controller(bool enabled, uint16_t vendor, uint16_t product)
{
    return enabled && vendor == 0x045e && product == 0x0b13;
}

int android_pause_scancode(bool classic) { return classic ? 0x01 : 0x19; }

bool android_engine_path(const char *internal, char *out, size_t size)
{
    if (size == 0) return false;
    out[0] = '\0';
    if (internal == NULL || internal[0] != '/') return false;
    const size_t len = strlen(internal);
    const int n = snprintf(out, size, "%s%sengine/", internal, internal[len - 1] == '/' ? "" : "/");
    if (n < 0 || (size_t)n >= size) {
        out[0] = '\0';
        return false;
    }
    return true;
}
