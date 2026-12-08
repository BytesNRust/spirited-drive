/* port (online): see lobby_rules.h */
#include "game/race/lobby_rules.h"
#include "game/frontend/link_node.h"

#include <stddef.h>
#include <string.h>

static struct {
    uint8_t sent[SESSION_RULES_SIZE];
    int has_sent, has_taken;
    SessionRules taken;
} lobby;

int32_t lobby_rules_append(const uint8_t *settings, const SessionRules *rules, uint8_t out[LOBBY_SETTINGS_MAX])
{
    memcpy(out, settings, RACE_NET_SETTINGS);
    session_rules_put(rules, out + RACE_NET_SETTINGS);
    memcpy(lobby.sent, out + RACE_NET_SETTINGS, SESSION_RULES_SIZE);
    lobby.has_sent = 1;
    return LOBBY_SETTINGS_MAX;
}

int lobby_rules_due(const SessionRules *rules)
{
    uint8_t now[SESSION_RULES_SIZE];
    session_rules_put(rules, now);
    return !lobby.has_sent || memcmp(now, lobby.sent, sizeof now) != 0;
}

void lobby_rules_take(const uint8_t *data, int32_t size)
{
    lobby.has_taken = size > RACE_NET_SETTINGS && session_rules_get(data + RACE_NET_SETTINGS, (size_t)(size - RACE_NET_SETTINGS), &lobby.taken);
}

const SessionRules *lobby_rules_get(void) { return lobby.has_taken ? &lobby.taken : NULL; }

void lobby_rules_forget(void) { lobby.has_sent = 0, lobby.has_taken = 0; }

/* port: this file's share of a machine's state, for the sim (link_node.h) */
LINK_NODE_PARTS(lobby_rules_parts, LINK_NODE_PART(lobby));
