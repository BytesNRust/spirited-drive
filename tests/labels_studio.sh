#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The label `studio` (CMakeLists.txt): the tests of what only Studio has, which the downloads never contain, so that a red one can be told apart from one of
# the game's or the Manager's. No test of the Manager, none of the game-and-Studio parity checks and none that drives the game carries it, and the Studio's own do. Reads this build's
# labels (ctest -N), so it needs a configured build. EDITOR and LAUNCHER say (1 or 0) which parts this build has: a test of an absent part is not registered.
# usage: labels_studio.sh CTEST BUILD_DIR EDITOR LAUNCHER
set -u
ctest=${1:?usage: labels_studio.sh CTEST BUILD_DIR EDITOR LAUNCHER}
build=${2:?usage: labels_studio.sh CTEST BUILD_DIR EDITOR LAUNCHER}
list() { "$ctest" --test-dir "$build" -N "$@" | sed -n 's/^ *Test *#[0-9]*: *\([A-Za-z0-9_.-]*\) *$/\1/p'; }
studio=$(list -L '^studio$')
all=$(list)
[ -n "$studio" ] || { echo "labels_studio: no test is labelled studio"; exit 1; }
editor=${3:?usage: labels_studio.sh CTEST BUILD_DIR EDITOR LAUNCHER}
launcher=${4:?usage: labels_studio.sh CTEST BUILD_DIR EDITOR LAUNCHER}
has() { printf '%s\n' "$1" | grep -qFx -- "$2"; }
bad=""
for t in $(printf '%s\n' "$studio" | grep '^manager_'); do bad="$bad $t:of-the-Manager"; done
must=""
[ "$launcher" = 1 ] && must=manager_gauge
[ "$editor" = 1 ] && must="$must track_light_parity race_look_table editor_game_find"
for t in $must; do
    has "$all" "$t" || bad="$bad $t:no-such-test"
    ! has "$studio" "$t" || bad="$bad $t:must-block"
done
for t in editor_mask_reload editor_light_track editor_headless_gate_log; do
    ! has "$all" "$t" || has "$studio" "$t" || bad="$bad $t:not-labelled"
done
# a test that links the game's own code, or starts it, keeps blocking a release whatever else it links
for t in $(list -L '^studio$' -L '^(game|both)$'); do bad="$bad $t:drives-the-game"; done   # two -L: the tests that carry both
[ -z "$bad" ] || { echo "labels_studio:" $bad; exit 1; }
echo "labels_studio: $(printf '%s\n' "$studio" | grep -c .) Studio tests of $(printf '%s\n' "$all" | grep -c .)"
