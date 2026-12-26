/* port: where an added car's speed is shown in figures, the key `speed_digits=X,Y,STEP` of its mod.ini: the top left of the hundreds' figure on the
 * 640 x 480 dash and how far each next figure stands to the right. The car's own dashboard bank brings the pictures, 'num0'..'num9' and 'numb' (blank). */
#ifndef TNFS_SPEED_DIGITS_H
#define TNFS_SPEED_DIGITS_H

enum { SPEED_DIGITS_TEXT_MAX = 16, SPEED_DIGITS_SCREEN_W = 640, SPEED_DIGITS_SCREEN_H = 480, SPEED_DIGITS_STEP_MAX = 64 };

typedef struct {
    int step;   /* 0: none, the dashboard's own speedometer */
    int x, y;
} SpeedDigits;

/* 1 and *out when `value` is a value; 0 and *out untouched when not */
int speed_digits_parse(const char *value, SpeedDigits *out);

/* port: where an added car's rev counter is a bar, the key `rpm_bar=X,Y` of its mod.ini: the bar's top left on the 640 x 480 dash. The car's own
 * dashboard bank brings it, three pictures of one size: 'rpmd' (the bar at rest), 'rpml' (all of it lit) and 'rpmr' (all of it in the red). */
typedef struct {
    int on;   /* 0: none, the dashboard's own needle */
    int x, y;
} RpmBar;

/* 1 and *out when `value` is a value; 0 and *out untouched when not */
int rpm_bar_parse(const char *value, RpmBar *out);

#endif
