#include "game/frontend/net_others.h"
#include "game/frontend/link_node.h"
#include "game/frontend/net_texts.h"

#include <string.h>

static struct {
    char name[NET_OTHERS_NAME];
    NetOtherWhy why;
} gone[NET_OTHERS_MOST];
static int count;

void net_others_forget(void) { count = 0; }

void net_others_note(const char *name, NetOtherWhy why)
{
    if (name == NULL || name[0] == '\0') return;
    for (int i = 0; i < count; i++)
        if (strncmp(gone[i].name, name, NET_OTHERS_NAME - 1) == 0) return;
    if (count >= NET_OTHERS_MOST) return;
    strncpy(gone[count].name, name, NET_OTHERS_NAME - 1);
    gone[count].name[NET_OTHERS_NAME - 1] = '\0';
    gone[count].why = why;
    count++;
}

int net_others_count(void) { return count; }

void net_others_text(int i, int german, int alone, char *out, size_t size)
{
    if (i < 0 || i >= count) {
        if (size != 0) out[0] = '\0';
        return;
    }
    NetText id = NET_TEXT_OTHER_LOST;
    if (gone[i].why == NET_OTHER_LEFT) id = alone ? NET_TEXT_OTHER_LEFT_OPEN : NET_TEXT_OTHER_LEFT;
    net_text_named(id, german, gone[i].name, out, size);
}

void net_others_drop(int i)
{
    if (i < 0 || i >= count) return;
    memmove(&gone[i], &gone[i + 1], (size_t)(count - i - 1) * sizeof gone[0]);
    count--;
}

/* port: this file's share of a machine's state, for the sim (link_node.h) */
LINK_NODE_PARTS(net_others_parts, LINK_NODE_PART(gone), LINK_NODE_PART(count));
