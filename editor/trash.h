/* A project the Library deletes, or a file of a car that is replaced or removed, goes to the user's trash, from where the system's file manager can bring it back: ~/.Trash on macOS, the freedesktop.org trash on Linux, the Recycle Bin on Windows. Nothing is
 * ever removed: where there is no trash (or the folder is on another disk) the move is refused. */
#ifndef TNFS_EDITOR_TRASH_H
#define TNFS_EDITOR_TRASH_H

#include <stddef.h>

/* Moves the folder (or file) `dir` to the trash. 1 when moved; 0 with `why` saying why not, and then nothing changed. */
int trash_move(const char *dir, char *why, size_t why_cap);

#endif
