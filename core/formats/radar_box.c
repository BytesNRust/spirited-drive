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
    const int x = number(&value, RADAR_SCREEN_W);
    if (x < 0 || *value != ',') return 0;
    value++;
    const int y = number(&value, RADAR_SCREEN_H);
    if (y < 0 || *value != '\0') return 0;
    *out = (RadarBox){ RADAR_AT, x, y };
    return 1;
}
