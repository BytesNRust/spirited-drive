/* See wiper_points.h. */
#include "formats/wiper_points.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { KEY = 6, LINE_MOST = 96 };   /* "wiper="; a line is six numbers */

static int is_wiper(const char *text, size_t size, size_t at) { return size - at >= KEY && memcmp(text + at, "wiper=", KEY) == 0; }

int wiper_points_read(const char *text, size_t size, WiperPoints out[WIPER_LINES])
{
    int count = 0;
    for (size_t at = 0; at < size && count < WIPER_LINES; at++) {
        if ((at > 0 && text[at - 1] != '\n') || !is_wiper(text, size, at)) continue;
        char line[LINE_MOST];
        const size_t left = size - at - KEY;
        snprintf(line, sizeof line, "%.*s", (int)(left < sizeof line - 1 ? left : sizeof line - 1), text + at + KEY);
        line[strcspn(line, "\n")] = '\0';
        WiperPoints *const p = &out[count];
        if (sscanf(line, "%f %f %f %f %f %f", &p->px, &p->py, &p->rx, &p->ry, &p->tx, &p->ty) == 6) count++;
    }
    return count;
}

char *wiper_points_write(const char *text, size_t size, const WiperPoints *points, int count, size_t *out_size)
{
    const size_t cap = size + 1 + WIPER_LINES * LINE_MOST;
    char *const out = malloc(cap);
    if (out == NULL) return NULL;
    size_t n = 0;
    for (size_t at = 0; at < size;) {
        const char *const end = memchr(text + at, '\n', size - at);
        const size_t len = end != NULL ? (size_t)(end - text) + 1 - at : size - at;
        if (!is_wiper(text, size, at)) memcpy(out + n, text + at, len), n += len;
        at += len;
    }
    if (count > 0 && n > 0 && out[n - 1] != '\n') out[n++] = '\n';
    for (int i = 0; i < count && i < WIPER_LINES; i++) {
        const WiperPoints *const p = &points[i];
        const int put = snprintf(out + n, cap - n, "wiper=%.0f %.0f %.0f %.0f %.0f %.0f\n", (double)p->px, (double)p->py, (double)p->rx, (double)p->ry, (double)p->tx, (double)p->ty);
        if (put < 0 || (size_t)put >= cap - n) break;
        n += (size_t)put;
    }
    *out_size = n;
    return out;
}
