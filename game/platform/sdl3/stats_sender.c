// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/platform/stats_sender.h"

#include "game/platform/update.h"
#include "game/sys/port_log.h"
#include "game/sys/port_stats.h"

#include <stdlib.h>

/* port: the events go to our API; a development build (TNFS_SOURCE_DIR, never a release) with TNFS_STATS_DRYRUN=<version> counts them as that version and
 * only writes what it would send to the log, so the tests can run a "release" without a request */
#ifdef TNFS_SOURCE_DIR
static void stats_dry_sender(const char *event, const char *version) { port_log("stats: dry run, would send %s v=%s\n", event, version); }
#endif

/* port: a run that ends at once (Quit at the wizard, data that cannot be read) still starts the curl of what it posted */
static void flush_stats_at_exit(void) { platform_stats_flush(1000); }

void stats_sender_set(void)
{
#ifdef TNFS_SOURCE_DIR
    const char *const dry = getenv("TNFS_STATS_DRYRUN");
    if (dry != NULL && dry[0] != '\0') {
        port_stats_set_version(dry);
        port_stats_set_sender(stats_dry_sender);
        return;
    }
#endif
    port_stats_set_sender(platform_stats_post);
    (void)atexit(flush_stats_at_exit);
}
