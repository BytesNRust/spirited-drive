/* port (online): the host's rules in the lobby, so a guest's Control Central shows the host's: the whole record (session_rules.h, its mode with it) after the
 * lobby's settings message (RACE_NET_SETTINGS bytes). A guest that knows none copies the message's own bytes and no more; from a host that sends none, a guest
 * has no rules here and shows its own. The race's rules are still the setup's trailer. */
#ifndef TNFS_LOBBY_RULES_H
#define TNFS_LOBBY_RULES_H

#include "game/race/race_net_session.h"
#include "game/race/session_rules.h"

#include <stdint.h>

enum { LOBBY_SETTINGS_MAX = RACE_NET_SETTINGS + SESSION_RULES_SIZE };

/* A host's: `settings` (RACE_NET_SETTINGS bytes) and `rules` after them into `out`; the message's size. The rules are noted as sent */
int32_t lobby_rules_append(const uint8_t *settings, const SessionRules *rules, uint8_t out[LOBBY_SETTINGS_MAX]);

/* A host's: 1 when `rules` are not the ones last sent (or none were) */
int lobby_rules_due(const SessionRules *rules);

/* A guest's, from a settings message of `size` bytes: its rules are kept, or none when it carries none that can be read */
void lobby_rules_take(const uint8_t *data, int32_t size);

/* The host's rules as last taken; NULL: none */
const SessionRules *lobby_rules_get(void);

/* A game is left or begun: nothing sent, nothing taken */
void lobby_rules_forget(void);

#endif
