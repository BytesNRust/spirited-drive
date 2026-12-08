/* port (online): link_mode.h */
#include "game/frontend/link_mode.h"
#include "game/frontend/link_node.h"

#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"

#include <stdio.h>

typedef enum { TELL_NOTHING, TELL_HOSTS, TELL_BACK } Tell;

static struct {
    int held;    /* the mode in use is forced by the link game */
    int told;    /* the player was shown the host's mode, so its end is told too */
    Tell due;
} link;

/* the own mode back, if the link game holds one */
static int release(void)
{
    if (!link.held) return 0;
    port_mode_force_end();
    link.held = 0;
    link.due = link.told ? TELL_BACK : TELL_NOTHING;
    link.told = 0;
    return 1;
}

/* mode `mode` in use for the link game; 1 when the mode in use changed */
static int take(int mode)
{
    if (mode == port_settings_profile()) return 0;
    if (mode == port_settings_own_profile()) return release();
    port_mode_force(mode, "the host");
    link.held = 1;
    return 1;
}

int link_mode_follow(int guest, const SessionRules *host)
{
    if (!guest || host == NULL || host->mode >= PROFILE_COUNT) return release();
    if (!take(host->mode)) return 0;
    if (link.held) link.due = TELL_HOSTS;
    return 1;
}

int link_mode_race(const SessionRules *host)
{
    return host != NULL && host->mode < PROFILE_COUNT && take(host->mode);
}

int link_mode_leave(void) { return release(); }

int link_mode_notice(int german, char *out, size_t size)
{
    const Tell due = link.due;
    link.due = TELL_NOTHING;
    if (due == TELL_NOTHING) return 0;
    const char *const name = port_profile_title((Profile)port_settings_profile());
    if (due == TELL_HOSTS) {
        link.told = 1;
        snprintf(out, size, "Host's mode: %s.\nYours returns when you leave.", name);   /* two lines: the message box is as tall as its lines */
    } else {
        snprintf(out, size, german ? "Zur\x81" "ck in %s." : "Back in %s.", name);
    }
    return 1;
}

/* port: this file's share of a machine's state, for the sim (link_node.h) */
LINK_NODE_PARTS(link_mode_parts, LINK_NODE_PART(link));
