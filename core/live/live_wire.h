/* port (live view): the commands Studio writes to `tnfs --live`'s stdin. A frame is a 32-bit length (of the type and the payload), one type byte and
 * the payload, numbers little-endian. */
#ifndef TNFS_LIVE_WIRE_H
#define TNFS_LIVE_WIRE_H

#include <stddef.h>
#include <stdint.h>

#define LIVE_WIRE_MAX (16u << 20)   /* a frame's length at most: well over a whole TRI */

typedef enum {
    LIVE_CAM = 1,   /* v: x, y, z (16.16 world), yaw, pitch (24-bit angles, 0x1000000 a turn), fov (reserved: the view's own is used) */
    LIVE_CHASE,     /* v: node, lane offset (16.16 metres across the road from its middle, right positive) */
    LIVE_TRI,       /* data: the whole TRI */
    LIVE_SETTLE,
    LIVE_LIGHT,     /* data: the track_light text */
    LIVE_TOD,       /* v: the time of day */
    LIVE_PICK,      /* v: x, y in the frame's pixels */
    LIVE_AT,        /* v: node; answered "live:at <node> <x> <y> <z> <heading>" (16.16 metres, the road's 0x4000 a turn), nothing drawn */
    LIVE_LOOK,      /* v: view (0 the race's own, then others of the game's camera kinds), 1 when the car shows, 1 when its headlights are turned off */
    LIVE_QUIT,
    LIVE_CAR        /* v: node, lane offset as LIVE_CHASE's, turn from the road's heading (24-bit angle): where the car stands, the camera as it is */
} LiveType;

enum { LIVE_VIEWS = 6 };   /* LIVE_LOOK's views */

typedef struct {
    LiveType type;
    const uint8_t *data;   /* LIVE_TRI, LIVE_LIGHT: the payload, good until the next feed or next */
    size_t size;
    int32_t v[6];
} LiveCommand;

typedef struct {
    uint8_t *buf;
    size_t len, cap, at;
    int broken;
} LiveStream;

/* appends the bytes read; 0 without memory or once the stream is broken */
int live_stream_feed(LiveStream *s, const void *bytes, size_t n);
/* the next whole command: 1; 0 when more bytes are wanted; -1 when the stream is broken (a length, type or payload size that cannot be). A TRI with
 * a later whole TRI already in the buffer is passed over: only the newest track is worth building. */
int live_stream_next(LiveStream *s, LiveCommand *out);
void live_stream_free(LiveStream *s);

#endif
