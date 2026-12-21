/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see od1.h. */
#include "formats/od1.h"

#include <string.h>
#include <strings.h>

enum { HEAD = 6, ENTRY = 6 };

static uint32_t be24(const uint8_t *p) { return (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]; }

int od1_members(const uint8_t *file, size_t size, Od1Member *out, int cap)
{
    if (file == NULL || size < HEAD || file[0] != 0xC0 || file[1] != 0xFB) return 0;
    const unsigned head = ((unsigned)file[2] << 8 | file[3]) + 4, count = (unsigned)file[4] << 8 | file[5];
    if (count == 0 || count > OD1_MEMBERS_MOST || head > size || head < HEAD + count * (ENTRY + 2)) return 0;
    size_t at = HEAD;
    for (unsigned i = 0; i < count; i++) {
        if (at + ENTRY >= head) return 0;
        Od1Member m;
        m.offset = be24(file + at), m.size = be24(file + at + 3);
        const uint8_t *name = file + at + ENTRY;
        size_t len = 0;
        while (at + ENTRY + len < head && name[len] != 0) len++;
        if (at + ENTRY + len >= head || len == 0 || len >= OD1_NAME) return 0;
        memcpy(m.name, name, len), m.name[len] = '\0';
        if (m.offset < head || m.offset > size || m.size > size - m.offset) return 0;
        if (out != NULL && (int)i < cap) out[i] = m;
        at += ENTRY + len + 1;
    }
    return (int)count;
}

int od1_member(const uint8_t *file, size_t size, const char *name, const uint8_t **data, size_t *length)
{
    Od1Member list[OD1_MEMBERS_MOST];
    const int n = od1_members(file, size, list, OD1_MEMBERS_MOST);
    for (int i = 0; i < n; i++) {
        if (strcasecmp(list[i].name, name) != 0) continue;
        *data = file + list[i].offset, *length = list[i].size;
        return 1;
    }
    return 0;
}
