#!/bin/sh
# The project bar under the menu bar, headless: on an open track it has Undo and Redo (greyed with their reason while there is nothing to take back, live after an edit), and the
# Deliver menu holds Zip and Install for testing (Install says why it is greyed before a Build). Nothing is drawn on the start screen.
# usage: editor_project_bar.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

"$editor" "$work/p" --user "$work/u0" --frames 2 --save >"$work/log" 2>&1 || fail "New project: $(cat "$work/log")"
"$editor" "$work/p" --user "$work/u1" --window 1280x800 --frames 2 --steps ui-rect:undo,ui-rect:redo,ui-rect:save,ui-rect:drive,ui-rect:check_count,ui-rect:deliver,ui-tip:undo,ui-tip:redo,ui-tip:save >"$work/log" 2>&1 \
    || fail "the bar is not on the track project: $(cat "$work/log")"
grep -q "^ui tip: undo: Nothing to undo" "$work/log" || fail "Undo greyed with no reason: $(grep '^ui tip' "$work/log")"
grep -q "^ui tip: redo: Nothing to redo" "$work/log" || fail "Redo greyed with no reason: $(grep '^ui tip' "$work/log")"

grep -q "^ui tip: save: Nothing to save" "$work/log" || fail "Save greyed with no reason: $(grep '^ui tip' "$work/log")"

"$editor" "$work/p" --user "$work/u2" --window 1280x800 --frames 2 --steps ui-click:deliver,ui-rect:track_build,ui-tip:track_install >"$work/log" 2>&1 \
    || fail "Deliver does not open with Zip and Install for testing: $(cat "$work/log")"
grep -q "^ui tip: track_install: Zip first" "$work/log" || fail "Install for testing greyed with no reason: $(grep '^ui tip' "$work/log")"

# Zip is recorded for the Library (Packed)
"$editor" "$work/p" --user "$work/u3" --window 1280x800 --frames 4 --steps ui-click:deliver,ui-click:track_build >"$work/log" 2>&1 || fail "Deliver > Zip: $(cat "$work/log")"
grep -q '^packed=p\.zip$' "$work/p/studio/check.ini" || fail "Zip is not recorded for the Library: $(cat "$work/p/studio/check.ini" 2>&1) $(cat "$work/log")"

# opened again, the project still has that package: Install for testing is live without another Zip
"$editor" "$work/p" --user "$work/u4" --window 1280x800 --frames 4 --steps ui-click:deliver,ui-tip:track_install >"$work/log" 2>&1 || fail "reopen: $(cat "$work/log")"
grep -q "^ui tip: track_install: none" "$work/log" || fail "a project with a zip reopened: Install for testing is greyed: $(grep '^ui tip' "$work/log")"

# after Zip, a button shows the package in its folder
"$editor" "$work/p" --user "$work/u5" --window 1280x800 --frames 4 --steps ui-click:deliver,ui-click:track_build,patience:10,ui-click:show_zip >"$work/log" 2>&1 || fail "no Show folder after Zip: $(cat "$work/log")"
grep -q '^reveal: .*/p/build/p\.zip$' "$work/log" || fail "Show folder does not point at the package: $(grep '^reveal' "$work/log")"

# the Check button says what Problems shows: a green new project; red for a road too short for a stage or one that cannot be made; amber for a note alone
check_is() {   # check_is PROJECT WANT
    "$editor" "$work/$1" --user "$work/u-$1" --window 1280x800 --frames 4 --steps print-check >"$work/log" 2>&1 || fail "$1: $(cat "$work/log")"
    grep -q "^check: $2\$" "$work/log" || fail "$1: the bar's Check is not '$2': $(grep '^check:' "$work/log")"
    n=${2%% *}
    [ "$n" = No ] && n=0
    grep -q "^problems=$n$" "$work/$1/studio/check.ini" || fail "$1: the Library's record is not the bar's $n: $(cat "$work/$1/studio/check.ini" 2>&1)"
}
trace() {   # trace PROJECT JSON
    mkdir "$work/$1" && printf '%s\n' "$2" >"$work/$1/trace.json"
}
check_is p "No problems | green"
trace short '{"version": 1, "width": 40.0, "points": [[0.0, 0.0], [0.0, 60.0], [0.0, 120.0], [0.0, 180.0]]}'
check_is short "1 problem | red"
trace stacked '{"version": 1, "width": 40.0, "points": [[0.0, 0.0], [0.0, 0.0]]}'   # no road: Problems shows why, the bar must not be without Check
check_is stacked "1 problem | red"
python3 -I - "$work/p/trace.json" "$work" <<'PY' || fail "no fixture with a Custom barrier"
import json, os, sys
p = json.load(open(sys.argv[1]))
p["version"] = max(p.get("version", 4), 4)
p["keys"] = [{"point": 2, "barrier_l_custom": True}]
os.mkdir(os.path.join(sys.argv[2], "custom"))
json.dump(p, open(os.path.join(sys.argv[2], "custom", "trace.json"), "w"))
PY
check_is custom "1 problem | amber"

# the bar says what is open: name, origin and state, as the Library's row does; the state follows Zip and Save
label_run() {   # label_run PROJECT STEPS
    "$editor" "$work/$1" --user "$work/l-$1" --window 1280x800 --frames 4 --steps "$2" >"$work/log" 2>&1 || fail "$1 $2: $(cat "$work/log")"
}
labels() { sed -n 's/^label: //p' "$work/log" | tr '\n' '/'; }
"$editor" "$work/q" --user "$work/q0" --frames 2 --save >"$work/log" 2>&1 || fail "New project q: $(cat "$work/log")"
label_run q print-label,ui-click:deliver,ui-click:track_build,patience:10,print-label
[ "$(labels)" = "q · New · Ready/q · New · Delivered/" ] || fail "label over Zip: $(labels)"
sleep 1   # file times are whole seconds: the Save must be later than the zip
label_run q print-label,width:1,50,save,patience:10,print-label
[ "$(labels)" = "q · New · Delivered/q · New · Ready/" ] || fail "label over Save: $(labels)"
mkdir -p "$work/q/studio" && printf 'origin=clone\nbase=CY1\n' >"$work/q/studio/origin.ini"
label_run q print-label
case $(labels) in "q · Clone · "*) ;; *) fail "a clone's label: $(labels)" ;; esac

# "< Library" closes the project, as File > Main menu does; with unsaved changes it asks first
label_run q ui-click:to_library,ui-click:library_settings
label_run q width:1,20,ui-click:to_library,patience:10,print-confirm,ui-rect:undo
grep -q "^confirm: other\$" "$work/log" || fail "unsaved changes: the button does not ask: $(grep '^confirm' "$work/log")"

# the narrowest laid-out window: a long name is cut, Deliver stays in the window
long=a-very-long-project-name-that-would-push-every-button-of-the-bar-off-a-narrow-window-if-it-were-not-cut
"$editor" "$work/$long" --user "$work/n0" --frames 2 --save >"$work/log" 2>&1 || fail "New long project: $(cat "$work/log")"
"$editor" "$work/$long" --user "$work/n1" --window 960x600 --frames 6 --steps ui-rect:deliver,ui-rect:project_label,ui-rect:step_Gameplay,ui-rect:to_library >"$work/log" 2>&1 || fail "narrow: $(cat "$work/log")"
awk '($3 == "deliver" || $3 == "step_Gameplay") && $4 + $6 > 960 { bad = 1 } END { exit bad }' "$work/log" || fail "narrow: Deliver or a step is out of the window: $(grep '^ui rect' "$work/log")"

"$editor" --user "$work/u3" --window 1280x800 --frames 3 --steps ui-rect:undo >"$work/log" 2>&1 && fail "the bar is drawn on the start screen"
[ "$failures" -eq 0 ] && echo "editor_project_bar: ok"
