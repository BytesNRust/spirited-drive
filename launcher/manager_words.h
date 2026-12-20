// SPDX-License-Identifier: GPL-3.0-or-later
// The words of the Manager's first start that the tests read back (main.c prints them as the page draws them).
#ifndef TNFS_MANAGER_WORDS_H
#define TNFS_MANAGER_WORDS_H

#include "game/sys/dialog_text.h"

#include <stdio.h>
#include <string.h>

// the state the player is in, in a line of its own, drawn in the state colour (manager_draw.h STATE)
#define MANAGER_WELCOME_STATE "Your CD is copied and the game is ready."
// what comes after the state line: only what the next page is (the usage question), then Drive
#define MANAGER_WELCOME_NEXT \
    "Next comes one question about usage data. Then pick how you want to play, from the 1996 original to everything new, and press Drive."
// the usage question as the Manager asks it: the game's own text, under a lead that makes it a step of the trip
#define MANAGER_USAGE_LEAD "Before we hit the road: your game is installed. Want to help make it better?"

static inline void manager_usage_text(char *out, size_t cap)
{
    const char *const rest = strstr(FIRST_RUN_USAGE_TEXT, "\n\n");   // the game's own first sentence is replaced by the lead
    snprintf(out, cap, "%s%s", MANAGER_USAGE_LEAD, rest != NULL ? rest : "");
}

#endif
