#include "formats/radar_box.h"

#include <string.h>

/* 1 to 3 digits below `limit`: the value, the pointer past it; -1 when not */
static int number(const char **p, int limit)
{
    int v = 0, n = 0;
    for (; **p >= '0' && **p <= '9' && n < 3; ++*p, n++) v = v * 10 + (**p - '0');
    return n != 0 && v < limit ? v : -1;
}

int radar_box_parse(const char *value, RadarBox *out)
{
    if (strcmp(value, "off") == 0) {
        *out = (RadarBox){ RADAR_OFF, 0, 0 };
        return 1;
    }
    if (strcmp(value, "visor") == 0) {
        *out = (RadarBox){ RADAR_VISOR, 0, 0 };
        return 1;
    }
    const int x = number(&value, RADAR_SCREEN_W);
    if (x < 0 || *value != ',') return 0;
    value++;
    const int y = number(&value, RADAR_SCREEN_H);
    if (y < 0 || *value != '\0') return 0;
    *out = (RadarBox){ RADAR_AT, x, y };
    return 1;
}

static int held(int v, int lo, int hi) { return v > hi ? (hi < lo ? lo : hi) : v < lo ? lo : v; }

void radar_box_move(RadarBox at, int left, int top, int w, int h, int *dx, int *dy)
{
    *dx = held(at.x - w / 2, RADAR_MARGIN, RADAR_SCREEN_W - RADAR_MARGIN - w) - left;
    *dy = held(at.y - h / 2, RADAR_MARGIN, RADAR_SCREEN_H - RADAR_MARGIN - h) - top;
}
