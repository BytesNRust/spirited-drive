/* port: see net_random.h. getentropy on macOS and Linux (at most 256 bytes a call), BCryptGenRandom on Windows. */
#include "game/net/net_random.h"

#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
#include <sys/random.h>
#include <unistd.h>
#endif

int net_random_fill(uint8_t *out, size_t n)
{
    size_t done = 0;
    while (done < n) {
        size_t part = n - done;
#ifdef _WIN32
        if (part > 0x10000) part = 0x10000;
        if (BCryptGenRandom(NULL, out + done, (ULONG)part, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) break;
#else
        if (part > 256) part = 256;
        if (getentropy(out + done, part) != 0) break;
#endif
        done += part;
    }
    if (done != n) {
        memset(out, 0, n);
        return 0;
    }
    return 1;
}
