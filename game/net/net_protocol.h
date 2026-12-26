/* port: the network protocol number. Two games play together only with the same number. It is raised when, and only when, a change
 * breaks that: a message's layout or meaning, or anything the race computes from the players' inputs (the machines run in step).
 *
 * It travels in four bytes the releases before it send as zeros and never read: in a game's announcement (the session's params, the
 * same offset in a client's list entry) and in a join request (the end of the record's first text). Zeros, or anything else without
 * the mark, count as NET_PROTOCOL_UNMARKED. */
#ifndef TNFS_NET_PROTOCOL_H
#define TNFS_NET_PROTOCOL_H

#include <stdint.h>

enum {
    NET_PROTOCOL = 6,            /* this build's: 6 since the host's rules record (version 6) says the single race's traffic; 5 since Restomod's computer rivals lose grip in rain and on snow; 4 since a wheel's fine steering travels with its input words; 3 from the build whose lunar crash falls at the moon's pace; 2 from 0.14.0 to 0.14.1 (the host's rules record, version 5, carries the Warrior the whole session plays with) */
    NET_PROTOCOL_UNMARKED = 1,   /* 0.9.0 to 0.11.0's */
    NET_PROTOCOL_TAG = 4,        /* "NP" and the number, little endian */
    NET_PROTOCOL_IN_GAME = 0x3c,    /* in the params of a new game and in a games list entry */
    NET_PROTOCOL_IN_TEXT = 0x30,    /* in the session's first text (net_runtime.h's text_3c) */
    NET_PROTOCOL_IN_RECORD = 0x44   /* the same bytes in the join record the host is handed */
};

void net_protocol_put(uint8_t tag[NET_PROTOCOL_TAG], int number);
int net_protocol_get(const uint8_t tag[NET_PROTOCOL_TAG]);
int net_protocol_matches(const uint8_t tag[NET_PROTOCOL_TAG], int ours);
/* NET_PROTOCOL; or the number in `harness` (the test harness's TNFS_FAKE_NET_PROTOCOL, NULL when unset) when it is one from 1 to 0xffff */
int net_protocol_ours(const char *harness);

#endif
