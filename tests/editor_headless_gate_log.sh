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
# a script that runs one car after another names the car in front of each message (editor_real_workspace.sh): the note keeps the car and the check, not the car alone,
# and takes the reason from that car's own logs
out=$(sh -c '. "$1"; low=ldiabl; printf "%s\n" "SUMMARY: AddressSanitizer: heap-use-after-free /x/y.c:1" >"$work/ldiabl.after"; printf "a\0--steps of a picture\n" >"$work/ldiabl.before.png"; fail "ldiabl: the painted mask did not reach the list: status: /home/someone/secret.zip"' editor_real_workspace.sh "$here/editor_headless_common.sh" 2>/dev/null)
want="GATE-LOG: editor_real_workspace : ldiabl: the painted mask did not reach the list
GATE-LOG: editor_real_workspace : SUMMARY: AddressSanitizer: heap-use-after-free"
[ "$out" = "$want" ] || { echo "FAIL: the GATE-LOG lines of a car's check are: $out" >&2; exit 1; }
! grep -q '^fail()' "$here/editor_real_workspace.sh" || { echo "FAIL: editor_real_workspace.sh has its own fail(): the common one is the tested one" >&2; exit 1; }
# the first start flow (flaky once on CI with nothing to say why): a failed run says its check, its exit status, its time and what the program said last, as tests/gate_note.sh does.
# Run whole with a stand-in editor that exits 3, over stand-in folders: no game files, no window
d=$(mktemp -d)
trap 'rm -rf "${d:?}"' EXIT
mkdir -p "$d/orig/SIMDATA/CARFAMS" "$d/repo/data/car_masks/DVIPER" && : >"$d/orig/SIMDATA/CARFAMS/DVIPER.CFM" || exit 1
printf '#!/bin/sh\necho "--steps ui-click:cd_not_now: the frames ran out" >&2\nexit 3\n' >"$d/editor" && chmod +x "$d/editor" || exit 1
out=$(sh "$here/editor_first_start_flow.sh" "$d/editor" "$d/orig" "$d/repo" "" 2>/dev/null)
for want in '^GATE-LOG: editor_first_start_flow: the click on the question not asked failed for another reason, status 3 after [0-9]* s$' \
    '^GATE-LOG: editor_first_start_flow: step said ui-click:cd_not_now: the frames ran out$'; do
    printf '%s\n' "$out" | grep -q "$want" || { echo "FAIL: the first start flow's note lacks: $want"; printf '%s\n' "$out" | head -8; exit 1; } >&2
done
