/* Shared by the files of car_race.h (car_race*.c); nobody else's. */
#ifndef TNFS_TRACK_EDITOR_CAR_RACE_INTERNAL_H
#define TNFS_TRACK_EDITOR_CAR_RACE_INTERNAL_H

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

/* `why` made from the format, and 0: how a refusal is returned */
static inline int refuse(char *why, size_t cap, const char *format, ...) __attribute__((format(printf, 3, 4)));
static inline int refuse(char *why, size_t cap, const char *format, ...)
{
    if (why != NULL && cap > 0) {
        va_list args;
        va_start(args, format);
        vsnprintf(why, cap, format, args);
        va_end(args);
    }
    return 0;
}

#endif
