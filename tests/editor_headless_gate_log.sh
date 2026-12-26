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
# with the failed run's log: the --steps word that gave up and a sanitizer's kind of error, never another line of it
out=$(sh -c '. "$1"; printf "%s\n" "status: /home/someone/secret.zip" "--steps ui-click:tweak_open: no such widget drawn (see the log)" "SUMMARY: AddressSanitizer: heap-use-after-free /x/y.c:1" >"$work/log"; fail "Open: it did not"' editor_x.sh "$here/editor_headless_common.sh" 2>/dev/null)
want="GATE-LOG: editor_x : Open
GATE-LOG: editor_x : --steps ui-click:tweak_open: no such widget drawn 
GATE-LOG: editor_x : SUMMARY: AddressSanitizer: heap-use-after-free"
[ "$out" = "$want" ] || { echo "FAIL: the GATE-LOG lines with a log are: $out" >&2; exit 1; }
# a leak (LeakSanitizer, only on the Linux job) is named by its counts alone; its stacks, with their paths, stay out. editor_clone.sh's own end of a run reads the same lines
out=$(sh -c '. "$1"; printf "%s\n" "Direct leak of 96 byte(s) in 2 object(s) allocated from:" "    #0 0x1 in malloc /home/someone/x.c:1" "SUMMARY: AddressSanitizer: 4864 byte(s) leaked in 12 allocation(s)." >"$work/log"; gate_reasons' editor_x.sh "$here/editor_headless_common.sh" 2>/dev/null)
want="SUMMARY: AddressSanitizer: 4864 byte(s) leaked in 12 allocation(s)"
[ "$out" = "$want" ] || { echo "FAIL: the reason of a leak is: $out" >&2; exit 1; }
