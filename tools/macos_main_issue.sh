#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# macos-main.yml went red on a main commit: tools/red_issue.sh with KIND=macos (the same environment: SHA, RUN_URL, GH, REPO).
exec env KIND=macos sh "$(dirname "$0")/red_issue.sh"
