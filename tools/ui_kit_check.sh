#!/bin/sh
# tools/ui_kit_check.sh TNFS REPO ORIGINAL_DIR: the UI kit's measures (docs/ui-kit.md) against the real binary and the CD data. So far the
# pager (E4): the screens whose page indicator the kit draws are walked to a middle page and ui_kit_pager_check.py measures the picture; a
# triangle, a gap or the centring more than a pixel off the CD's fails. The labels (E2): RECORDS' DONE, ui_kit_label_check.py (height, mixed edges). It reads the CD's game data, so without one
# it is a skip (exit 77, ctest's SKIP_RETURN_CODE), which is what the CI jobs do. It needs nothing else but sh and python3 (standard library only; no ImageMagick, no Pillow): a missing tool fails, it is never a skip. Run by ctest as ui_kit_check; KEEP=1 keeps the pictures' folder.
set -u
abs() { case $1 in /* | [A-Za-z]:/*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }   # the walks run the game from a scratch folder
tnfs=$(abs "$1")
repo=$(abs "$2")
orig=$(abs "$3")
[ -f "$orig/SIMDATA/CARSPECS/DVIPER.PBS" ] || { echo "skip: no CD in $orig"; exit 77; }
work=$(mktemp -d)
# a walk that fails is kept, whole: its folder (the game's log and frames; menu_walk says "kept: ..." with KEEP_FAILED) and this one (the pictures and logs of
# the others), so a flake can be read afterwards: the failing walk's last marks say which step it stopped at
[ -n "${KEEP:-}" ] && echo "pictures in $work" || trap '[ -f "$work/keep" ] && echo "kept for a look: $work" || rm -r "$work"' EXIT
export KEEP_FAILED=1
# the walks' clicks wait for 0.5 s of a still screen, not menu_walk's 1.5 s (1 s for content), and the picture is looked for 1 s after the target's mark, not 3: the
# still-frame wait that follows (menu_walk's QUIET) still takes the screen only once its fade-in is over
export SETTLE=${SETTLE:-500} TAIL=${TAIL:-1}
fail=0
# Customize Game (Extras), its middle page (Controls Setup has no pager since its hub: its pages open from the hub's rows), in the mode that draws it
# an edition of the player's own, its name wide, for the selector's gaps (E2b)
printf 'name=MMMMMMMMMMMM\ncars=rx7,nsx,supra\ntracks=city,coastal\n' > "$work/wide.ini"
(DATA="$orig" PROFILE=restomod EDITION="$work/wide.ini" sh "$repo/tools/menu_walk.sh" "$tnfs" "$work/content" content >"$work/content.log" 2>&1 ||
    { echo "FAIL content: the walk did not reach the screen"; tail -40 "$work/content.log"; touch "$work/content.failed" "$work/keep"; }) &
for target in extras-p2 records; do   # side by side: each walk is a game session of its own
    (DATA="$orig" PROFILE=restomod sh "$repo/tools/menu_walk.sh" "$tnfs" "$work" "$target" >"$work/$target.log" 2>&1 ||
        { echo "FAIL $target: the walk did not reach the screen"; tail -40 "$work/$target.log"; touch "$work/$target.failed" "$work/keep"; }) &
done
wait
for target in extras-p2 records content; do [ -f "$work/$target.failed" ] && fail=1; done
for target in extras-p2; do
    [ -f "$work/$target.png" ] || continue
    python3 "$repo/tools/ui_kit_pager_check.py" "$work/$target.png" || fail=1
done
# the labels (E2): RECORDS' DONE is the CD's height and its edges are mixed with the page
[ -f "$work/content/content.png" ] && { python3 "$repo/tools/ui_kit_selector_check.py" "$work/content/content.png" || fail=1; }
[ -f "$work/content/content.png" ] && { python3 "$repo/tools/ui_kit_title_check.py" "$work/content/content.png" || fail=1; }
[ -f "$work/content/content.png" ] && { python3 "$repo/tools/ui_kit_foot_check.py" "$work/content/content.png" || fail=1; }
[ -f "$work/records.png" ] && { python3 "$repo/tools/ui_kit_label_check.py" "$work/records.png" || fail=1; }
exit $fail
