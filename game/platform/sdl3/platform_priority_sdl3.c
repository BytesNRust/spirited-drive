/* The SDL3 platform's CPU priority (platform_sdl3.c split by responsibility): the game asks the system to schedule the
 * main loop and the render threads ahead of background work, so a busy machine stalls a frame less. TNFS_PRIORITY=0
 * turns it off. macOS: quality of service "user interactive". Windows: the process above normal and a 1 ms timer.
 * Elsewhere nothing. */
#include "platform/sdl3/platform_sdl3_private.h"

#include "game/platform/priority_policy.h"
#include "game/sys/port_log.h"

#include <stdlib.h>

#if defined(__APPLE__)
#include <pthread/qos.h>
#elif defined(_WIN32)
#include <windows.h>
#include <mmsystem.h>
#endif

static int priority_on = -1;   /* -1: not read yet */

static int wanted(void)
{
    if (priority_on < 0) priority_on = priority_policy_wanted(getenv("TNFS_PRIORITY"));
    return priority_on;
}

void sdl3_priority_thread(void)
{
#if defined(__APPLE__)
    if (wanted()) pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
}

void sdl3_priority_start(void)
{
    if (!wanted()) {
        port_log("platform: CPU priority off (TNFS_PRIORITY=0)\n");
        return;
    }
#if defined(__APPLE__)
    sdl3_priority_thread();
    port_log("platform: CPU priority: user interactive\n");
#elif defined(_WIN32)
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    timeBeginPeriod(1);
    port_log("platform: CPU priority: above normal, 1 ms timer\n");
#endif
}

void sdl3_priority_stop(void)
{
#if defined(_WIN32)
    if (priority_on == 1) timeEndPeriod(1);
#endif
}
