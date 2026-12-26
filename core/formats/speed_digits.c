/* speed_digits.h */
#include "formats/speed_digits.h"

/* the decimal at *p below `limit`, *p past it; -1 when there is none or it is too big */
static int number(const char **p, int limit)
{
    int n = 0;
    if (**p < '0' || **p > '9') return -1;
    for (; **p >= '0' && **p <= '9'; ++*p)
        if ((n = n * 10 + (**p - '0')) >= limit) return -1;
    return n;
}

int speed_digits_parse(const char *value, SpeedDigits *out)
{
    const int x = number(&value, SPEED_DIGITS_SCREEN_W);
    if (x < 0 || *value++ != ',') return 0;
    const int y = number(&value, SPEED_DIGITS_SCREEN_H);
    if (y < 0 || *value++ != ',') return 0;
    const int step = number(&value, SPEED_DIGITS_STEP_MAX + 1);
    if (step < 1 || *value != '\0') return 0;
    *out = (SpeedDigits){ step, x, y };
    return 1;
}

int rpm_bar_parse(const char *value, RpmBar *out)
{
    const int x = number(&value, SPEED_DIGITS_SCREEN_W);
    if (x < 0 || *value++ != ',') return 0;
    const int y = number(&value, SPEED_DIGITS_SCREEN_H);
    if (y < 0 || *value != '\0') return 0;
    *out = (RpmBar){ 1, x, y };
    return 1;
}
