/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a car of Over Drivin' Skyline Memorial (PlayStation, 1997) as the player's own disc carries it: Z<CODE>.VSM in the root (the other vehicles' are BIGF archives, not cars to import), an archive that starts
 * C0 FB, then where the header ends counted from byte 4 (be16), the member count (be16) and for each member its offset (3 bytes, from the file's start) and size (3 bytes)
 * big-endian and its name ended by a 0. Read only; nothing of the disc is in the repo, and the tests build their own bytes. */
#ifndef TNFS_OD1_H
#define TNFS_OD1_H

#include <stddef.h>
#include <stdint.h>

enum { OD1_NAME = 32, OD1_MEMBERS_MOST = 64 };

typedef struct {
    char name[OD1_NAME];
    uint32_t offset, size;
} Od1Member;

/* The members of an archive: up to `cap` into `out` (NULL with cap 0 just counts); returns how many it has, 0 when the bytes are not one (no C0FB,
 * a header or a name that runs out, a member past the end). */
int od1_members(const uint8_t *file, size_t size, Od1Member *out, int cap);

/* The member `name` (without regard to case): its bytes within `file`. 0 when the archive does not parse or has none. */
int od1_member(const uint8_t *file, size_t size, const char *name, const uint8_t **data, size_t *length);

#endif
