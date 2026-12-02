/* port: the other players who left a link race, for the machines still in it to say once it is over (notes/net-quit-stage2-texts-for-owner-2026-12-02.md).
 * The link's code notes each one as it is stood in for; the screens after the race ask. Nothing is said while the race runs. */
#ifndef TNFS_NET_OTHERS_H
#define TNFS_NET_OTHERS_H

#include <stddef.h>

typedef enum { NET_OTHER_LEFT, NET_OTHER_LOST } NetOtherWhy;   /* said goodbye, or the link went quiet */
enum { NET_OTHERS_MOST = 8, NET_OTHERS_TEXT = 64, NET_OTHERS_NAME = 24 };

void net_others_forget(void);                               /* a new game, or all told */
void net_others_note(const char *name, NetOtherWhy why);    /* the same name twice is one; no name, nothing */
int net_others_count(void);
/* The words for the i-th. `alone`: this machine is the host and has no guest left, its game open again (one who left: "Others can join.") */
void net_others_text(int i, int german, int alone, char *out, size_t size);
void net_others_drop(int i);                                /* told */

#endif
