/* port: where an added car's radar detector sits, the key `radar_detector=` of its mod.ini: `off` (no lights drawn), `X,Y`, the centre of the
 * lights on the 640 x 480 dash, or `visor` (no lights on the dash: our own radar panel on the sun visor, drive_bumper.h). Without the key the dash's own place. */
#ifndef TNFS_RADAR_BOX_H
#define TNFS_RADAR_BOX_H

enum { RADAR_TEXT_MAX = 16, RADAR_SCREEN_W = 640, RADAR_SCREEN_H = 480, RADAR_MARGIN = 4 };   /* the margin: the box round moved lights */
typedef enum { RADAR_DASH, RADAR_OFF, RADAR_AT, RADAR_VISOR } RadarKind;

typedef struct {
    RadarKind kind;
    int x, y;   /* RADAR_AT only */
} RadarBox;

/* 1 and *out when `value` is a value; 0 and *out untouched when not */
int radar_box_parse(const char *value, RadarBox *out);
/* how far lights of w x h at left, top move so that their middle is at `at`'s X,Y, the box round them kept on the screen */
void radar_box_move(RadarBox at, int left, int top, int w, int h, int *dx, int *dy);

#endif
