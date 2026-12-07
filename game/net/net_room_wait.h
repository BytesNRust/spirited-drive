/* port: a send that finds its link's window full waits for room instead of failing. The window (64, half of it spare: 31 packets) holds
 * about a second of the race's sends (one a step, 30 a second), and a buffer comes back only when the peer acks it. The original ran its
 * transport on a thread of its own, so the peer's acks kept coming while its game loop stalled; the port services the transport from the
 * game loop, and a stall of about a second on one machine (a window dragged, a slow disk, a Wi-Fi scan) filled the other's window and
 * dropped the player. The wait services the transport until room comes back, the link goes, or a limit passes. */
#ifndef TNFS_NET_ROOM_WAIT_H
#define TNFS_NET_ROOM_WAIT_H

#include <stdint.h>

typedef enum {
    NET_ROOM_FREE,       /* room to send */
    NET_ROOM_GONE,       /* the link closed or was lost */
    NET_ROOM_TIMED_OUT,  /* still full after the limit */
    NET_ROOM_NESTED      /* full, and asked from inside a delivery or another wait: servicing there moves no acks */
} NetRoomResult;

typedef struct {
    void *ctx;
    int (*room)(void *ctx);            /* 1 room, 0 the window full, -1 the link closed or lost */
    void (*service)(void *ctx);        /* the transport serviced once: receives, delivers, acks */
    void (*sleep_ms)(void *ctx, uint32_t ms);
    uint32_t (*now_ms)(void *ctx);
} NetRoomWaitOps;

/* 5 s: room for the stalls the wait is for (one to three seconds), and well under the ~30 s after which the transport reports a silent link
 * lost. A peer that is gone (killed, unplugged) fills the window just like a stalled one; past the limit its send fails and the player is
 * dropped as before the wait, a few seconds later. A 40 s limit kept the loss inside the wait, heard in the middle of a send, and a link race
 * that lost a guest that way never ended */
enum { NET_ROOM_WAIT_LIMIT_MS = 5000, NET_ROOM_WAIT_LOG_MS = 100 };

/* Waits while the window is full: service, 1 ms sleep, look again. `busy` is nonzero inside a delivery or a wait already going: then a full
 * window is NET_ROOM_NESTED at once (the wait sets it while it services). `given_up` is the link's own: set when its wait ran out, and while
 * it is set a full window is NET_ROOM_TIMED_OUT at once, as a send failed before the wait (a gone peer would cost the limit at every send);
 * room clears it. `waited_ms` gets the time spent waiting (0 when there was room). */
NetRoomResult net_room_wait(const NetRoomWaitOps *ops, int *busy, int *given_up, uint32_t limit_ms, uint32_t *waited_ms);

#endif
