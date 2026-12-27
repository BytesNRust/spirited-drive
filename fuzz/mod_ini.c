/* mod.ini: a mod's card (dep59) */
#include "fuzz/fuzz.h"
#include "formats/mod_ini.h"

#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    ModInfo info;
    char why[160];
    if (mod_ini_parse(data, size, &info, why, sizeof why)) fuzz_touch((const uint8_t *)info.id, strlen(info.id));
    static char others[4096];
    size_t len = 0;
    if (mod_ini_others(data, size, others, sizeof others, &len)) fuzz_touch(others, len);
    return 0;
}
