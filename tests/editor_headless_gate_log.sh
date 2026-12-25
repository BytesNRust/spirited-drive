#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A failed check of the Studio's headless scripts (tests/editor_headless_common.sh) names itself in a GATE-LOG line, the only lines the Gate's public log prints
# (tools/ci_gate_notes.sh): the script, its part and our own words up to the first colon, never what the program said.
set -u
here=$(cd "$(dirname "$0")" && pwd)
out=$(sh -c '. "$1"; part=b; fail "no word that card.png was made: the log of the run
a second line of it"; fail "a paint did not change the Preview"' editor_headless_car.sh "$here/editor_headless_common.sh" 2>/dev/null)
want="GATE-LOG: editor_headless_car b: no word that card.png was made
GATE-LOG: editor_headless_car b: a paint did not change the Preview"
[ "$out" = "$want" ] || { echo "FAIL: the GATE-LOG lines are: $out" >&2; exit 1; }
