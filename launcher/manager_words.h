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
// the usage question as the Manager asks it: the first line, in the state colour (it is what the player answers), under a lead that makes it a step of the trip; the game's own detail follows
#define MANAGER_USAGE_ASK "Before we hit the road: want to help make it better?"
// the data folder that already holds game data: the question first on its line, as it was
#define MANAGER_USE_ASK "Use it from now on?"

// the titles of the sub-pages: the wizard's steps are numbered, the questions carry the name of what they ask about
#define MANAGER_TITLE_STEP_CD "1. COPY ORIGINAL CD"
#define MANAGER_TITLE_STEP_DATA "2. CHOOSE PLAYER DATA FOLDER"
#define MANAGER_TITLE_USAGE "UPDATES AND STATISTICS"
#define MANAGER_TITLE_USE "USE THIS FOLDER"
#define MANAGER_TITLE_MOVE "MOVE PLAYER DATA"
#define MANAGER_TITLE_CATALOGUE "CATALOGUE (BETA)"
#define MANAGER_CATALOGUE_NOTE "Beta: new and still changing."

// the detail under the question: the game's text after its own first sentence
static inline const char *manager_usage_detail(void)
{
    const char *const rest = strstr(FIRST_RUN_USAGE_TEXT, "\n\n");
    return rest != NULL ? rest + 2 : "";
}

#endif
