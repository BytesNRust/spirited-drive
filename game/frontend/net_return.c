#include "game/frontend/net_return.h"
#include "game/frontend/link_node.h"

#include "game/net/net_server.h"

static int guest, quit, lost, closing, left;
static NetReturn pending;

void net_return_forget(void) { guest = quit = lost = left = 0, pending = NET_RETURN_NONE; }

void net_return_guest(void)
{
    net_return_forget();
    guest = 1;
}

void net_return_quit(void) { quit |= guest; }

void net_return_lost(void)
{
    if (!closing) lost |= guest;
}

void net_return_left(void) { left = 1; }

void net_return_leaving(int now) { closing = now; }

static NetReturn reason(int32_t host_said)
{
    if (left) return NET_RETURN_EXIT;   /* port: the host's too */
    if (!guest) return NET_RETURN_NONE;
    if (quit) return NET_RETURN_LEFT;
    if (host_said == NET_BYE) return NET_RETURN_HOST_CLOSED;
    if (host_said == NET_KILL) return NET_RETURN_KICKED;   /* put out of the lobby: the original's way was Game Mode */
    return lost ? NET_RETURN_HOST_LOST : NET_RETURN_NONE;
}

NetReturn net_return_decide(int32_t host_said)
{
    const NetReturn why = reason(host_said);
    if (why == NET_RETURN_NONE) return why;
    net_return_forget();
    return pending = why;
}

void net_return_drop_pending(void) { pending = NET_RETURN_NONE; }

NetReturn net_return_notice(void)
{
    const NetReturn why = pending;
    pending = NET_RETURN_NONE;
    return why;
}

NetText net_return_text(NetReturn why)
{
    if (why == NET_RETURN_LEFT) return NET_TEXT_YOU_LEFT;
    return why == NET_RETURN_HOST_CLOSED ? NET_TEXT_HOST_CLOSED : NET_TEXT_HOST_LOST;
}

int net_return_silent(NetReturn why) { return why == NET_RETURN_KICKED || why == NET_RETURN_EXIT; }

/* port: this file's share of a machine's state, for the sim (link_node.h) */
LINK_NODE_PARTS(net_return_parts, LINK_NODE_PART(guest), LINK_NODE_PART(quit), LINK_NODE_PART(lost), LINK_NODE_PART(closing), LINK_NODE_PART(left),
                LINK_NODE_PART(pending));
