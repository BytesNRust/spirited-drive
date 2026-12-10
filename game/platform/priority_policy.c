#include "game/platform/priority_policy.h"

#include <string.h>

int priority_policy_wanted(const char *env)
{
    return env == NULL || strcmp(env, "0") != 0;
}
