/* port: the wait for room in a link's send window (net_room_wait.h) */
#include "game/net/net_room_wait.h"

NetRoomResult net_room_wait(const NetRoomWaitOps *ops, int *busy, int *given_up, uint32_t limit_ms, uint32_t *waited_ms)
{
    *waited_ms = 0;
    int room = ops->room(ops->ctx);
    if (room > 0) *given_up = 0;
    if (room != 0) return room > 0 ? NET_ROOM_FREE : NET_ROOM_GONE;
    if (*given_up != 0) return NET_ROOM_TIMED_OUT;
    if (*busy != 0) return NET_ROOM_NESTED;
    const uint32_t start = ops->now_ms(ops->ctx);
    *busy = 1;
    NetRoomResult r = NET_ROOM_TIMED_OUT;
    for (;;) {
        ops->service(ops->ctx);
        room = ops->room(ops->ctx);
        if (room != 0) {
            r = room > 0 ? NET_ROOM_FREE : NET_ROOM_GONE;
            break;
        }
        if (ops->now_ms(ops->ctx) - start >= limit_ms) break;
        ops->sleep_ms(ops->ctx, 1);
    }
    *busy = 0;
    *given_up = r == NET_ROOM_TIMED_OUT;
    *waited_ms = ops->now_ms(ops->ctx) - start;
    return r;
}
