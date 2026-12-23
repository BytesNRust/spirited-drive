#!/bin/sh
# Edit tweak, step 3: the main menu has three doors (Edit car mod, Edit track mod, Edit tweak); the first start asks only where the TNFS CD's files are, and only when none are found (Choose... or Not now,
# remembered); the game is not asked there (the first Drive asks); File > Settings holds the game, the workspace, the sources and, in developer mode, the game repo's folder. No game files needed.
# usage: editor_settings_first_run.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"
mkdir -p "$work/ws" "$work/repo/data/car_masks" "$work/repo/data/track_light" "$work/cd/SIMDATA/CARFAMS" "$work/aw6" "$work/prefs" "$work/nocd" || exit 1
printf '#!/bin/sh\n' >"$work/fake_game" && chmod +x "$work/fake_game"
printf 'not the exe\n' >"$work/cd/NFS_WIN.EXE"
run() { "$editor" --user "$work/u" --workspace "$work/ws" --window 1280x800 --frames 12 "$@" >"$work/log" 2>&1; }

# 1. no CD files: the question is on the main menu (and not the game's); Not now answers it, and it stays answered in the next session
run --game "$work/none" --cd "$work/nocd" --steps ui-click:cd_not_now || fail "no CD: the question is not there: $(tail -3 "$work/log")"
run --game "$work/none" --cd "$work/nocd" --steps ui-click:cd_not_now,patience:60,ui-click:cd_not_now && fail "the question was still there after Not now"
grep -q "cd_not_now: no such widget drawn" "$work/log" || fail "the second Not now failed for another reason: $(tail -3 "$work/log")"
run --game "$work/none" --cd "$work/nocd" --steps ui-rect:door_tweak,patience:60,ui-click:locate_not_now && fail "the game is still asked on the first screen"
keep() { TNFS_STUDIO_PREFS="$work/prefs" run --game "$work/none" --cd "$work/nocd" "$@"; }
keep --steps ui-click:cd_not_now || fail "no CD, own prefs: $(tail -3 "$work/log")"
keep --steps ui-rect:door_tweak,patience:60,ui-click:cd_not_now && fail "the next session asked again"
grep -q "cd_not_now: no such widget drawn" "$work/log" || fail "the next session failed for another reason: $(tail -3 "$work/log")"
# 1b. the first start is two numbered steps, the CD's folder and the workspace, and Import, made over the CD's files, is shaded until they are there
rm -rf "${work:?}/prefs" && mkdir "$work/prefs"
first() { TNFS_STUDIO_PREFS="$work/prefs" HOME="$work/home" TNFS_STUDIO_DOCUMENTS="$work/docs" "$editor" --user "$work/u1b" --window 1280x800 --frames 12 --game "$work/none" --cd "$work/nocd" "$@" >"$work/log" 2>&1; }
first --steps ui-rect:first_step_1,ui-rect:first_step_2 || fail "no steps on the first start: $(tail -3 "$work/log")"
first --steps ui-absent:recent_lists || fail "an empty Recent on the first start: $(tail -3 "$work/log")"
first --steps ui-click:origin_import,patience:10,ui-rect:import_close && fail "Import opens without the CD"
grep -q "ui-rect:import_close: no such widget drawn" "$work/log" || fail "Import without the CD failed for another reason: $(tail -3 "$work/log")"
first --steps ui-click:cd_not_now,patience:30,ui-rect:first_step_1 && fail "step 1 stays after Not now"
first --steps ui-rect:first_step_2 && fail "step 2 stays with nothing left to do"
grep -q "first_step_2: no such widget drawn" "$work/log" || fail "the look for step 2 failed for another reason: $(tail -3 "$work/log")"
# 2. CD files found: never asked
run --game "$work/fake_game" --cd "$work/cd" --steps ui-rect:door_tweak,patience:60,ui-click:cd_not_now && fail "the CD is found and it was asked"
grep -q "cd_not_now: no such widget drawn" "$work/log" || fail "the click on the question not asked failed for another reason: $(tail -3 "$work/log")"
# 2b. a source chosen in Settings is judged and kept; a TNFS folder judged not the CD is not read, whatever folders it has
rm -rf "${work:?}/prefs" && mkdir "$work/prefs"
exe=$(cd "$(dirname "$editor")" && pwd)/$(basename "$editor")
src() { (cd "$work" && TNFS_STUDIO_PREFS="$work/prefs" "$exe" --user "$work/u" --workspace "$work/ws" --window 1280x800 --frames 12 --game "$work/fake_game" "$@" >"$work/log" 2>&1); }   # short relative folders: a step is 47 characters
src --steps "source:tnfs:cd,source:aw6:aw6,source:nfs3:gone,sources" || fail "the sources: $(tail -3 "$work/log")"
grep -q "^source tnfs: cd | Not the PC SE CD: NFS_WIN.EXE is not one Studio knows" "$work/log" || fail "the TNFS verdict: $(grep '^source' "$work/log")"
grep -q "^source aw6: aw6 | Not Action Ware 6: " "$work/log" || fail "the AW6 verdict: $(grep '^source' "$work/log")"
grep -q "^source nfs3: gone | The folder is not there" "$work/log" || fail "the NFS3 verdict: $(grep '^source' "$work/log")"
src --steps sources || fail "the next session: $(tail -3 "$work/log")"
grep -q "^sources: tnfs=cd aw6=aw6 nfs3=gone od1= nfs2= cd=" "$work/log" || fail "the sources were not kept: $(grep '^sources' "$work/log")"
grep -q "^sources: .* cd=cd " "$work/log" && fail "a folder that is not the CD is read: $(grep '^sources' "$work/log")"
src --steps "settings-open,patience:60,ui-rect:source_tnfs,ui-rect:source_nfs3,ui-click:settings_close" || fail "Settings draws no Sources: $(tail -3 "$work/log")"
# 2b'. an Action Ware 6 folder is judged by its tracks
mkdir -p "$work/six/tracks1/t01" && printf 'art\n' >"$work/six/tracks1/t01/cy1.tri" || exit 1
src --steps "source:aw6:six,sources" || fail "the AW6 folder: $(tail -3 "$work/log")"
grep -q "^source aw6: six | Action Ware 6: 1 track found" "$work/log" || fail "the AW6 count: $(grep '^source' "$work/log")"
src --steps "settings-open,patience:60,ui-rect:source_aw6,ui-click:settings_close" || fail "Settings with Action Ware 6: $(tail -3 "$work/log")"
# 2c. a wrong folder is answered: under the first screen's question, and in Settings when another folder is the one in use
rm -rf "${work:?}/prefs" && mkdir "$work/prefs"
src --cd nocd --steps source:tnfs:aw6,patience:60,ui-rect:cd_why || fail "first run: a wrong CD folder got no answer: $(tail -3 "$work/log")"
src --cd cd --steps source:tnfs:aw6,settings-open,patience:60,ui-rect:source_why,ui-rect:source_instead,sources || fail "Settings: a wrong CD folder got no answer: $(tail -3 "$work/log")"
grep -q "^sources: tnfs=aw6 aw6= nfs3= od1= nfs2= cd=cd found=1\$" "$work/log" || fail "the folder in use changed: $(grep '^sources' "$work/log")"
# 2d. without --cd, Clear goes back to the CD folder Studio found by itself (here the user folder's gamedata)
rm -rf "${work:?}/prefs" && mkdir -p "$work/prefs" "$work/u2/gamedata/SIMDATA/CARFAMS"
src --user u2 --steps source:tnfs:cd,source:tnfs:,sources || fail "Clear without --cd: $(tail -3 "$work/log")"
grep -q "^sources: tnfs= aw6= nfs3= od1= nfs2= cd=u2/gamedata found=1\$" "$work/log" || fail "Clear lost the CD found by itself: $(grep '^sources' "$work/log")"
# 3. the three doors, each a button; Edit tweak opens the list
run --game "$work/fake_game" --steps ui-click:door_tweak,ui-click:tweak_tab_car,ui-click:tweak_main || fail "Edit tweak, Car, Main menu: $(tail -3 "$work/log")"
# 4. Settings: the game, the workspace and the game repo; Clear takes the repo away
run --game "$work/fake_game" --port-data "$work/repo/data" --steps settings-open,ui-click:settings_repo,ui-click:settings_close || fail "Settings: $(tail -3 "$work/log")"
run --game "$work/fake_game" --steps settings-open,ui-click:settings_game,ui-click:settings_workspace,ui-click:settings_developer,ui-click:settings_repo,ui-click:settings_close || fail "Settings buttons: $(tail -3 "$work/log")"
# 5. the File menu of every room has Settings and none of the old items; the hub has Workspace too
run --game "$work/fake_game" --steps print-menu
grep -q '^file: Workspace | Open car... | Open track... | Settings... | Quit$' "$work/log" || fail "the hub's File menu: $(grep '^file' "$work/log")"
for gone in "Game repo folder" "Export original car" "Open original track" "Copy to game repo"; do grep -q "$gone" "$work/log" && fail "the File menu still has $gone"; done
# 6. no workspace chosen: it is Spirited Drive Studio in the documents, not made until the first project is; a chosen one wins and "No workspace" goes back
rm -rf "${work:?}/prefs" && mkdir -p "$work/prefs" "$work/docs" "$work/other"
def="$work/docs/Spirited Drive Studio"
home() { TNFS_STUDIO_PREFS="$work/prefs" TNFS_STUDIO_DOCUMENTS="$work/docs" "$editor" --user "$work/u" --window 1280x800 --frames 12 --game "$work/fake_game" --cd "$work/cd" "$@" >"$work/log" 2>&1; }
home --steps print-workspace || fail "default workspace: $(tail -3 "$work/log")"
grep -qx "workspace: $def" "$work/log" || fail "the default: $(grep '^workspace' "$work/log")"
[ ! -e "$def" ] || fail "the default folder was made before any project"
home --steps new-track:3 || fail "a first track in the default workspace: $(tail -3 "$work/log")"
[ -f "$def/tracks/road-3/project.ini" ] && [ -d "$def/cars" ] || fail "the first project did not make the workspace: $(ls -R "$work/docs" | head)"
home --steps print-workspace || fail "the next session: $(tail -3 "$work/log")"
grep -qx "workspace: $def" "$work/log" && grep -qx "tracks: road-3" "$work/log" || fail "the next session: $(grep -E '^(workspace|tracks)' "$work/log")"
grep -q "Spirited Drive Studio" "$work/prefs/workspace.txt" 2>/dev/null && fail "the default was written as a choice: $(cat "$work/prefs/workspace.txt")"
home --workspace "$work/other" --steps print-workspace,no-workspace,print-workspace || fail "a chosen workspace: $(tail -3 "$work/log")"
[ "$(grep '^workspace:' "$work/log" | tr '\n' '|')" = "workspace: $work/other|workspace: $def|" ] || fail "chosen, then back to the default: $(grep '^workspace' "$work/log")"
home --workspace "$work/other" --steps print-workspace || fail "choose again: $(tail -3 "$work/log")"
rm -rf "${work:?}/other"
home --steps print-workspace,status || fail "a kept workspace that is gone: $(tail -3 "$work/log")"
grep -qx "workspace: $def" "$work/log" && grep -q "^status: workspace: .*other is not there" "$work/log" || fail "a gone folder: $(grep -E '^(workspace|status)' "$work/log")"
[ "$failures" -eq 0 ] && echo "editor_settings_first_run: ok"
exit "$failures"
