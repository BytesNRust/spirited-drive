#!/bin/sh
# Developer mode: a Settings checkbox, off until chosen (on at first load for whoever already has a repo kept, and for a run given --port-data). Off, the game repo's row in Settings and
# Deliver > Game repo are not drawn; on, they are. The choice is kept in workspace.txt. No game files needed beyond the fake data folders made here.
# usage: editor_developer_mode.sh EDITOR MAKE_FAKE_TRI
. "$(dirname "$0")/editor_headless_common.sh"
make_tri=$2
mkdir -p "$work/cd/SIMDATA/MISC" "$work/repo/data/track_light" "$work/repo/data/car_masks" "$work/ws" "$work/prefs"
printf '# tnfs track light 2\ntrack CL1\n' > "$work/repo/data/track_light/CL1.txt"
"$make_tri" "$work/cd/SIMDATA/MISC/CL1.TRI" 200 || fail "no fake TRI"
printf '#!/bin/sh\n' >"$work/fake_game" && chmod +x "$work/fake_game"
export TNFS_STUDIO_PREFS="$work/prefs/"
# a Studio of its own: no --port-data, as an installed app starts
bare() { "$editor" --game "$work/fake_game" --user "$work/u" --workspace "$work/ws" --port-data "" --light-dir "" --cd "$work/cd" --window 1280x800 --frames 12 "$@" >"$work/log" 2>&1; }

# 1. nothing chosen: the checkbox is there, the repo's row is not
bare --steps settings-open,ui-rect:settings_developer || fail "no Developer mode checkbox: $(tail -3 "$work/log")"
bare --steps settings-open,patience:30,ui-rect:settings_repo && fail "the game repo's row is drawn with developer mode off"
grep -q "settings_repo: no such widget drawn" "$work/log" || fail "the repo row check failed for another reason: $(tail -3 "$work/log")"
# 2. ticking it shows the row, and it is kept for the next run
bare --steps settings-open,ui-click:settings_developer,ui-rect:settings_repo || fail "the row did not appear once ticked: $(tail -3 "$work/log")"
grep -q '^developer	1$' "$work/prefs/workspace.txt" || fail "the choice is not kept in workspace.txt: $(cat "$work/prefs/workspace.txt" 2>&1)"
bare --steps settings-open,ui-rect:settings_repo || fail "the next run forgot developer mode: $(tail -3 "$work/log")"
# 3. unticked: kept as off
bare --steps settings-open,ui-click:settings_developer,patience:30,ui-rect:settings_repo && fail "the row is still drawn after unticking"
grep -q '^developer	0$' "$work/prefs/workspace.txt" || fail "off is not kept: $(cat "$work/prefs/workspace.txt")"
# 4. never chosen but a repo already kept: on at first load
rm -f "$work/prefs/workspace.txt"; printf 'repo data\t%s\n' "$work/repo/data" > "$work/prefs/workspace.txt"
bare --steps settings-open,ui-rect:settings_repo || fail "a kept repo did not turn developer mode on: $(tail -3 "$work/log")"
# 5. a run given --port-data (the team's scripts) has it on
rm -f "$work/prefs/workspace.txt"
"$editor" --game "$work/fake_game" --user "$work/u" --workspace "$work/ws" --port-data "$work/repo/data" --window 1280x800 --frames 12 --steps settings-open,ui-rect:settings_repo >"$work/log" 2>&1 || fail "--port-data did not turn developer mode on: $(tail -3 "$work/log")"
# 6. Deliver > Game repo of a tweak: not drawn off (even with a repo set for the run), drawn on
rm -f "$work/prefs/workspace.txt"
TNFS_STUDIO_PICK="$work/repo/data" bare --steps repo-choose,tweak-open-row:CL1,ui-click:deliver,ui-rect:tweak_pack,patience:30,ui-rect:tweak_apply && fail "Deliver > Game repo is drawn with developer mode off"
grep -q "tweak_apply: no such widget drawn" "$work/log" || fail "the Deliver check failed for another reason: $(tail -3 "$work/log")"
printf 'developer\t1\n' > "$work/prefs/workspace.txt"
TNFS_STUDIO_PICK="$work/repo/data" bare --steps repo-choose,tweak-open-row:CL1,ui-click:deliver,ui-rect:tweak_apply || fail "Deliver > Game repo is missing with developer mode on: $(tail -3 "$work/log")"
# 7. the list and its Apply come up on a step where the Tweak panel is not drawn
TNFS_STUDIO_PICK="$work/repo/data" bare --steps repo-choose,tweak-open-row:CL1,ui-click:step_Look,patience:30,ui-click:deliver,ui-click:tweak_apply,patience:60,ui-rect:tweak_confirm || fail "Deliver > Game repo does nothing away from the Card step: $(tail -3 "$work/log")"
[ "$failures" -eq 0 ] && echo "editor_developer_mode: ok"
exit "$failures"
