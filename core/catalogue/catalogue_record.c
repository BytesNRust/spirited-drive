/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "catalogue_record.h"

#include <string.h>

static int hex_value(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }

/* "version sha256", the rest of a line after its id, `n` long */
static int record_parse(const char *rest, size_t n, CatalogueRecord *out)
{
    const char *const space = memchr(rest, ' ', n);
    if (space == NULL || (size_t)(space - rest) > MOD_INI_VERSION_MAX || n - (size_t)(space - rest) - 1 != 64) return 0;
    for (int i = 0; i < 32; i++) {
        const int hi = hex_value(space[1 + 2 * i]), lo = hex_value(space[2 + 2 * i]);
        if (hi < 0 || lo < 0) return 0;
        out->sha256[i] = (uint8_t)(hi << 4 | lo);
    }
    memcpy(out->version, rest, (size_t)(space - rest));
    out->version[space - rest] = '\0';
    return 1;
}

int catalogue_record_find(const char *text, const char *id, CatalogueRecord *out)
{
    const size_t n = strlen(id);
    for (const char *line = text; *line != '\0';) {
        const size_t len = strcspn(line, "\r\n");
        if (len > n && strncmp(line, id, n) == 0 && line[n] == ' ' && record_parse(line + n + 1, len - n - 1, out)) return 1;
        line += len;
        line += strspn(line, "\r\n");
    }
    return 0;
}
