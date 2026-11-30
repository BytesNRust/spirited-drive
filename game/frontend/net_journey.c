/* The Multiplayer screen's journeys (net_journey.h). */
#include "game/frontend/net_journey.h"

#include "game/race/race_net_links.h"

NetEntry net_entry(int watching, int racers, int viewers)
{
    const int no_seat = racers >= RACE_NET_MAX_PLAYERS, no_stand = viewers >= RACE_NET_MAX_VIEWERS;
    if (watching) return no_stand ? NET_ENTRY_NO_ROOM : NET_ENTRY_GO;
    if (!no_seat) return NET_ENTRY_GO;
    return no_stand ? NET_ENTRY_NO_ROOM : NET_ENTRY_ASK_TO_WATCH;
}

/* the box until a race is joined or it is left */
static int from_the_box(int watching, const NetJourneyOps *o)
{
    for (;;) {
        NetPick pick;
        if (!o->pick(o->ctx, watching, &pick)) return 0;
        int racers = 0, viewers = 0;
        o->players(o->ctx, &pick, &racers, &viewers);
        const NetEntry entry = net_entry(watching, racers, viewers);
        if (entry == NET_ENTRY_GO) return o->join(o->ctx, &pick, watching) != 0;
        if (entry == NET_ENTRY_NO_ROOM) o->banner(o->ctx, NET_SAY_NO_ROOM);
        else if (o->ask(o->ctx, NET_ASK_FULL)) return o->join(o->ctx, &pick, 1) != 0;
    }
}

int net_journey_run(NetTile tile, const NetJourneyOps *ops)
{
    if (tile == NET_TILE_HOST) return ops->host(ops->ctx) != 0;
    return from_the_box(tile == NET_TILE_WATCH, ops);
}
