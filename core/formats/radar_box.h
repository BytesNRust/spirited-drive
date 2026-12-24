/* port: where an added car's radar detector sits, the key `radar_detector=` of its mod.ini: `off` (no lights drawn) or `X,Y`, the centre of the
 * lights on the 640 x 480 dash. Without the key the dash's own place. */
#ifndef TNFS_RADAR_BOX_H
#define TNFS_RADAR_BOX_H

enum { RADAR_TEXT_MAX = 16, RADAR_SCREEN_W = 640, RADAR_SCREEN_H = 480 };
typedef enum { RADAR_DASH, RADAR_OFF, RADAR_AT } RadarKind;

typedef struct {
    RadarKind kind;
    int x, y;   /* RADAR_AT only */
} RadarBox;

/* 1 and *out when `value` is a value; 0 and *out untouched when not */
int radar_box_parse(const char *value, RadarBox *out);

#endif
