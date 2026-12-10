/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: whether the game asks the system for a higher CPU priority (the render threads and the main loop). On unless
 * TNFS_PRIORITY is "0", so a run can be set beside one without it. */
#ifndef TNFS_PRIORITY_POLICY_H
#define TNFS_PRIORITY_POLICY_H

int priority_policy_wanted(const char *env);

#endif
