/* port: the link layer's own variables, file by file, for the tests that run several machines in one process (tests/support/link_sim.c). The sim keeps a
 * copy per machine and swaps them in and out at the same addresses, so a pointer into them stays good. The game itself never reads these tables.
 * A file that adds a variable of the link game's state lists it in its table, or two machines in the sim share it; tests/link_node_parts.sh checks
 * that each table and its object's mutable variables are the same. No file-scope compound literal in these files: that data has no name to list. */
#ifndef TNFS_LINK_NODE_H
#define TNFS_LINK_NODE_H

#include <stddef.h>

typedef struct {
    void *at;
    size_t size;
} LinkNodePart;

#define LINK_NODE_PART(v) { &(v), sizeof (v) }
#define LINK_NODE_PARTS(name, ...)                          \
    const LinkNodePart name[] = { __VA_ARGS__ };            \
    const size_t name##_count = sizeof name / sizeof name[0]

#define LINK_NODE_DECLARE(name)        \
    extern const LinkNodePart name[];  \
    extern const size_t name##_count

LINK_NODE_DECLARE(link_game_parts);
LINK_NODE_DECLARE(link_session_parts);
LINK_NODE_DECLARE(link_central_parts);
LINK_NODE_DECLARE(link_messages_parts);
LINK_NODE_DECLARE(link_race_parts);
LINK_NODE_DECLARE(link_banner_parts);
LINK_NODE_DECLARE(link_mode_parts);
LINK_NODE_DECLARE(net_return_parts);
LINK_NODE_DECLARE(net_others_parts);
LINK_NODE_DECLARE(lobby_rules_parts);
LINK_NODE_DECLARE(session_rules_parts);

#endif
