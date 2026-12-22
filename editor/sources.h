/* Settings > Sources: the folders of the player's own copies of games, and what Studio can say of each. The TNFS CD (PC SE) is judged by the game's own check
 * (game/sys/data_check.h): the game's verdict. An Action Ware 6 folder is judged by its tracks (aw6_scan.h). An NFS II SE or NFS III disc is only looked for here; Import reads it. */
#ifndef TNFS_EDITOR_SOURCES_H
#define TNFS_EDITOR_SOURCES_H

#include "game/sys/data_check.h"
#include "source_keys.h"

/* NONE: no folder given; OK: every checked file matches; USABLE: the game's own exe is there, other files are not as the CD has them; WRONG: not that copy;
 * UNCHECKED: the folder is there and Studio has nothing to check it with */
enum { SOURCE_NONE, SOURCE_OK, SOURCE_USABLE, SOURCE_WRONG, SOURCE_UNCHECKED };

typedef struct {
    int state;
    char text[256];    /* what to tell the player, naming the file that is missing */
    char root[1024];   /* the folder that holds the files (the given one or one under it), "" when none */
} SourceCheck;

const char *source_title(int which);
/* Hashes the files: not for every frame. */
void source_check(int which, const char *dir, SourceCheck *out);
/* the TNFS CD against `files` (the tests' own) */
void source_check_tnfs_against(const char *dir, const DataFile *files, int count, SourceCheck *out);

#endif
