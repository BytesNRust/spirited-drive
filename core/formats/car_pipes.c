/* Where a car's exhaust pipes end (car_pipes.h). */
#include "formats/car_pipes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

CarPipes car_pipes_default(void) { return (CarPipes){ 1, { { 0.45f, 0.22f, 0.55f } } }; }

int car_pipes_parse(const char *value, CarPipes *out)
{
    static const float LOW[3] = { -CAR_PIPES_SIDE_MAX, 0.0f, CAR_PIPES_BACK_MIN }, HIGH[3] = { CAR_PIPES_SIDE_MAX, CAR_PIPES_UP_MAX, CAR_PIPES_BACK_MAX };
    CarPipes p = { 0 };
    const char *at = value;
    for (;;) {
        if (p.count == CAR_PIPES_MAX) return 0;
        for (int k = 0; k < 3; k++) {
            char *end = NULL;
            const float n = strtof(at, &end);
            if (end == at || !(n >= LOW[k] && n <= HIGH[k])) return 0;
            p.at[p.count][k] = n;
            for (at = end; *at == ' '; at++) { }
            if (k < 2 && *at++ != ',') return 0;
        }
        p.count++;
        if (*at == '\0') break;
        if (*at++ != ';') return 0;
    }
    *out = p;
    return 1;
}

int car_pipes_format(const CarPipes *pipes, char *out, size_t size)
{
    size_t used = 0;
    for (int i = 0; i < pipes->count && i < CAR_PIPES_MAX; i++) {
        const int n = snprintf(out + used, size - used, "%s%.2f,%.2f,%.2f", i > 0 ? ";" : "", (double)pipes->at[i][0], (double)pipes->at[i][1], (double)pipes->at[i][2]);
        if (n < 0 || (size_t)n >= size - used) return 0;
        used += (size_t)n;
    }
    return used > 0;
}

int car_pipes_file(const char *text, size_t size, CarPipes *out)
{
    size_t from = 0;
    while (from < size) {
        size_t to = from;
        while (to < size && text[to] != '\n') to++;
        char line[CAR_PIPES_TEXT_MAX + 16];
        size_t n = to - from;
        if (n > 0 && text[from + n - 1] == '\r') n--;
        if (n < sizeof line) {
            memcpy(line, text + from, n);
            line[n] = '\0';
            const char *at = line + strspn(line, " ");
            if (strncmp(at, "pipes", 5) == 0) {
                at += 5;
                at += strspn(at, " ");
                if (*at == '=') return car_pipes_parse(at + 1, out);
            }
        }
        from = to + 1;
    }
    return 0;
}
