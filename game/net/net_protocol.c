/* port: the network protocol number (net_protocol.h) */
#include "game/net/net_protocol.h"

#include <stdlib.h>

void net_protocol_put(uint8_t tag[NET_PROTOCOL_TAG], int number)
{
    tag[0] = 'N', tag[1] = 'P';
    tag[2] = (uint8_t)number, tag[3] = (uint8_t)(number >> 8);
}

int net_protocol_get(const uint8_t tag[NET_PROTOCOL_TAG])
{
    const int number = tag[0] == 'N' && tag[1] == 'P' ? tag[2] | tag[3] << 8 : 0;
    return number != 0 ? number : NET_PROTOCOL_UNMARKED;
}

int net_protocol_matches(const uint8_t tag[NET_PROTOCOL_TAG], int ours)
{
    return net_protocol_get(tag) == ours;
}

int net_protocol_ours(const char *harness)
{
    if (harness == NULL) return NET_PROTOCOL;
    char *end;
    const long number = strtol(harness, &end, 10);
    return end != harness && *end == '\0' && number >= 1 && number <= 0xffff ? (int)number : NET_PROTOCOL;
}
