/* A Library Duplicate: a track, or a car kit, copied beside itself as "<id>-copy" with its own id and name (a car with its own stem too: two cars of one stem are one car to the
 * game). What the build made (build/) and what a Check or a test drive recorded stay behind. Refused for what replaces an original, and for a car that is not a kit (its files
 * carry the stem in their names). */
#ifndef TNFS_EDITOR_DUPLICATE_H
#define TNFS_EDITOR_DUPLICATE_H

#include <stddef.h>

/* 1 with the new folder in `made`; 0 with `why` saying why not, and then nothing is left behind. */
int project_duplicate(const char *dir, char *made, size_t made_cap, char *why, size_t why_cap);

/* Clone from My projects: the same copy under the `name` and `id` chosen (the id made from the name when NULL or ""), and <copy>/studio/origin.ini saying it is a clone of the source
 * (cloned_from=<its id>; base= stays what it was, the CD car a kit's files come from, and is the source's id when it had none). Same returns and refusals as project_duplicate. */
int project_clone(const char *dir, const char *id, const char *name, char *made, size_t made_cap, char *why, size_t why_cap);

#endif
