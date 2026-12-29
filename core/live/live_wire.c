#include "live/live_wire.h"

#include <stdlib.h>
#include <string.h>

enum { HEADER = 4, ANY = -1 };

/* the payload each type takes, by LiveType */
static const int payload_of[] = { 0, 24, 8, ANY, 0, ANY, 4, 8, 4, 12, 0, 12 };

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int live_stream_feed(LiveStream *s, const void *bytes, size_t n)
{
    if (s->broken) return 0;
    if (s->at != 0) {   /* what was taken goes */
        memmove(s->buf, s->buf + s->at, s->len - s->at);
        s->len -= s->at, s->at = 0;
    }
    if (n > s->cap - s->len) {
        size_t cap = s->cap != 0 ? s->cap : 4096;
        while (n > cap - s->len) {
            if (cap > SIZE_MAX / 2) return 0;
            cap *= 2;
        }
        uint8_t *const grown = realloc(s->buf, cap);
        if (grown == NULL) return 0;
        s->buf = grown, s->cap = cap;
    }
    if (n != 0) memcpy(s->buf + s->len, bytes, n);
    s->len += n;
    return 1;
}

/* a whole TRI among the frames from `from` on */
static int newer_track(const LiveStream *s, size_t from)
{
    while (s->len - from > HEADER) {
        const uint32_t n = get32(s->buf + from);
        if (n == 0 || n > LIVE_WIRE_MAX || s->len - from - HEADER < n) return 0;
        if (s->buf[from + HEADER] == LIVE_TRI) return 1;
        from += HEADER + n;
    }
    return 0;
}

int live_stream_next(LiveStream *s, LiveCommand *out)
{
    for (;;) {
        if (s->broken) return -1;
        const size_t have = s->len - s->at;
        if (have < HEADER) return 0;
        const uint8_t *const p = s->buf + s->at;
        const uint32_t n = get32(p);
        if (n == 0 || n > LIVE_WIRE_MAX) return s->broken = 1, -1;
        if (have == HEADER) return 0;
        const uint8_t type = p[HEADER];
        const size_t size = n - 1;
        if (type < LIVE_CAM || type > LIVE_CAR || (payload_of[type] != ANY && size != (size_t)payload_of[type])) return s->broken = 1, -1;
        if (have - HEADER < n) return 0;
        s->at += HEADER + n;
        if (type == LIVE_TRI && newer_track(s, s->at)) continue;
        *out = (LiveCommand){ .type = (LiveType)type };
        if (payload_of[type] == ANY) out->data = p + HEADER + 1, out->size = size;
        else for (size_t i = 0; i < size / 4; i++) out->v[i] = (int32_t)get32(p + HEADER + 1 + 4 * i);
        return 1;
    }
}

void live_stream_free(LiveStream *s)
{
    free(s->buf);
    *s = (LiveStream){ 0 };
}
