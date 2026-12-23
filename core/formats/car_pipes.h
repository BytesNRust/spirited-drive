/* port: where a car's exhaust pipes end, for the vapour a standing racer breathes (race/vapour_car.h). The value is `x,y,z[;x,y,z...]`, 1 to 4 pipes, in metres:
 * x to the side of the car's centre line (+ right), y above the rear wheels' ground points, z behind the rear axle. An original car's (the Warrior's too) is the line
 * `pipes=...` of car_pipes/<STEM>.txt (under data/, a mod's <mod>/car_pipes/<STEM>.txt first); an added car's is the key `pipes=` of its mod.ini. */
#ifndef TNFS_CAR_PIPES_H
#define TNFS_CAR_PIPES_H

#include <stddef.h>

enum { CAR_PIPES_MAX = 4, CAR_PIPES_TEXT_MAX = 128, CAR_PIPES_FILE_MAX = 2048 };

typedef struct {
    int count;
    float at[CAR_PIPES_MAX][3];   /* x, y, z */
} CarPipes;

/* the value's limits: x -1.5..1.5, y 0..1.5, z -1..3 */
#define CAR_PIPES_SIDE_MAX 1.5f
#define CAR_PIPES_UP_MAX 1.5f
#define CAR_PIPES_BACK_MIN (-1.0f)
#define CAR_PIPES_BACK_MAX 3.0f

/* a car that says nothing */
CarPipes car_pipes_default(void);

/* 1 and *out when `value` is a value; 0 and *out untouched when not */
int car_pipes_parse(const char *value, CarPipes *out);

/* the value's text (two decimals); 0 when it does not fit */
int car_pipes_format(const CarPipes *pipes, char *out, size_t size);

/* a car_pipes file's `size` bytes: its `pipes=` line ('#' starts a comment line); 0 when there is none or it is no value */
int car_pipes_file(const char *text, size_t size, CarPipes *out);

#endif
