/* port: see exe_builds.h. */
#include "game/sys/exe_builds.h"

#include <string.h>

const ExeBuild EXE_BUILDS[] = {
    /* the European English/German release of 1996-07-08 (issue #7): the same layout and tables; the menu's constants in the code are 0x10 earlier */
    { "European En/De 1996-07-08", 1069056, "baa1c631b23ac867a84074c1f7694d2d32e352188de2e995b33e0f000bf5bcf3", -0x10 },
};
const int EXE_BUILD_COUNT = (int)(sizeof EXE_BUILDS / sizeof EXE_BUILDS[0]);

const ExeBuild *exe_build_find(long size, const char *sha256)
{
    for (int i = 0; i < EXE_BUILD_COUNT; i++)
        if (EXE_BUILDS[i].size == size && strcmp(EXE_BUILDS[i].sha256, sha256) == 0) return &EXE_BUILDS[i];
    return NULL;
}
