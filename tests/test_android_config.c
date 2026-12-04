#include "game/platform/android_config.h"

#include <assert.h>
#include <string.h>

int main(void)
{
    /* The unmodified Android build must leave a real Xbox controller alone. */
    assert(!android_classic_controller(false, 0x045e, 0x0b13));
    assert(android_classic_controller(true, 0x045e, 0x0b13));
    assert(!android_classic_controller(true, 0x045e, 0x028e));
    assert(!android_classic_controller(true, 0x054c, 0x0b13));
    assert(android_pause_scancode(false) == 0x19);
    assert(android_pause_scancode(true) == 0x01);
    char path[64];
    assert(android_engine_path("/data/user/0/game/files", path, sizeof path));
    assert(strcmp(path, "/data/user/0/game/files/engine/") == 0);
    assert(android_engine_path("/data/user/0/game/files/", path, sizeof path));
    assert(strcmp(path, "/data/user/0/game/files/engine/") == 0);
    assert(!android_engine_path(NULL, path, sizeof path) && path[0] == '\0');
    assert(!android_engine_path("relative", path, sizeof path) && path[0] == '\0');
    assert(!android_engine_path("/data", path, 8) && path[0] == '\0');
    assert(!android_engine_path("/data", path, 0));
    return 0;
}
