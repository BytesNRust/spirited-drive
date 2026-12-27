/* A mod's tournament card */
#include "fuzz/fuzz.h"
#include "formats/tournament_ini.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static TournamentIni t;
    char why[160];
    (void)tournament_ini_parse(data, size, &t, why, sizeof why);
    return 0;
}
