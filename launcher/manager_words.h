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
// the usage question as the Manager asks it: a lead that makes it a step of the trip, the game's own detail, and the question itself last, in the state colour (it is what the player answers)
#define MANAGER_USAGE_LEAD "Before we hit the road: your game is installed."
#define MANAGER_USAGE_ASK "Want to help make it better?"
// the data folder that already holds game data: the question closes the message
#define MANAGER_USE_ASK "Use it from now on?"

// the lead and the detail (the game's text after its own first sentence), without the question
static inline void manager_usage_text(char *out, size_t cap)
{
    const char *const rest = strstr(FIRST_RUN_USAGE_TEXT, "\n\n");
    snprintf(out, cap, "%s%s", MANAGER_USAGE_LEAD, rest != NULL ? rest : "");
}

#endif
