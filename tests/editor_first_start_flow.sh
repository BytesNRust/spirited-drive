#!/bin/sh
# The first start, end to end (notes/primer-uso-studio-2026-11-24.md, point 6), on empty preferences and a temp workspace (never ours): with the CD's files found nothing is asked, Edit tweak -> Car -> the Viper -> Open, a mask changed from outside, Check, Pack zip, the zip installed in the game and the race reads the changed mask. Needs the game's files.
# usage: editor_first_start_flow.sh EDITOR ORIGINAL_DIR REPO TNFS
. "$(dirname "$0")/editor_headless_common.sh"
orig=$2
repo=$3
tnfs=$4
here=$(dirname "$0")
# a failure also says which check it was and how the last run went, in GATE-LOG lines (tests/gate_note.sh): the log, and the race's messages once there are any
. "$here/gate_note.sh"
rc=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); gate_note editor_first_start_flow "$*" "$rc" "$work/log" ${race_err:+"$race_err"}; }
[ -r "$orig/SIMDATA/CARFAMS/DVIPER.CFM" ] && [ -d "$repo/data/car_masks/DVIPER" ] || { echo "skip: no game files in $orig"; exit 77; }   # 77: ctest reads it as skipped, not passed
mkdir -p "$work/ws" "$work/art" "$work/home" && cp -R "$repo/data" "$work/data" || { fail "the scratch folders"; exit 1; }
printf '#!/bin/sh\n' >"$work/none" && chmod +x "$work/none"
# empty preferences: a user folder nobody wrote in; the editor's own settings live there
run() { gate_start; "$editor" --user "$work/u" --cd "$orig" --art-dir "$work/art" --port-data "$work/data" --workspace "$work/ws" --window 1280x800 "$@" >"$work/log" 2>&1; rc=$?; return "$rc"; }
row='ui-click:door_tweak,ui-click:tweak_tab_car,ui-click:tweak_row_Dodge Viper RT/10,ui-click:tweak_open'

# 1. the CD files are found (--cd): nothing is asked on the main menu, not the game either (its first Drive asks)
run --game "$work/gone" --frames 4 --steps ui-rect:door_tweak,patience:60,ui-click:cd_not_now && fail "the CD was asked for with its files found"
grep -q "ui-click:cd_not_now: no such widget drawn" "$work/log" || fail "the click on the question not asked failed for another reason: $(tail -3 "$work/log")"

# 2. Edit tweak -> Car -> the Viper -> Open: the tweak is made in the workspace, the game is not changed
run --game "$work/none" --frames 4 --steps "$row,tweak-status" || fail "Open the Viper by the doors: $(tail -3 "$work/log")"
t=$work/ws/tweaks/dviper-tweak
[ -f "$t/mod.ini" ] && [ -d "$t/car_masks/DVIPER" ] || fail "no tweak for the Viper in the workspace: $(ls "$work/ws" "$work/ws/tweaks" 2>&1 | head -5)"
grep -q 'same as the game' "$work/log" || fail "a tweak not changed yet is not the game's: $(grep '^tweak' "$work/log")"
diff -rq "$repo/data" "$work/data" >/dev/null || fail "Open changed the game's data"

# 2b. with no workspace chosen, the same Retouch makes it in the documents
mkdir -p "$work/docs" "$work/prefs"
gate_start; TNFS_STUDIO_PREFS="$work/prefs" TNFS_STUDIO_DOCUMENTS="$work/docs" "$editor" --user "$work/u2" --cd "$orig" --art-dir "$work/art" --port-data "$work/data" --window 1280x800 --game "$work/none" --frames 4 --steps "$row" >"$work/log" 2>&1; rc=$?; [ "$rc" -eq 0 ] || fail "Retouch with no workspace: $(tail -3 "$work/log")"
[ -f "$work/docs/Spirited Drive Studio/tweaks/dviper-tweak/mod.ini" ] || fail "no tweak in the default workspace: $(ls -R "$work/docs" | head -5)"

# 2c. the real CD chosen as a source is the one read, in that session and in the next (a short relative link: a step is 47 characters)
ln -s "$orig" "$work/o" && mkdir -p "$work/prefs2" || { fail "the link to the CD files"; exit 1; }
exe=$(cd "$(dirname "$editor")" && pwd)/$(basename "$editor")
keep() { gate_start; (cd "$work" && TNFS_STUDIO_PREFS="$work/prefs2" "$exe" --user "$work/u3" --window 1280x800 --game "$work/none" --frames 4 "$@" >"$work/log" 2>&1); rc=$?; return "$rc"; }
keep --steps source:tnfs:o,sources || fail "the CD as a source: $(tail -3 "$work/log")"
grep -q "^sources: tnfs=o .* cd=o found=1\$" "$work/log" || fail "the real CD is not read: $(grep '^sources' "$work/log")"
keep --steps sources || fail "the next session with the CD: $(tail -3 "$work/log")"
grep -q "^sources: tnfs=o .* cd=o found=1\$" "$work/log" || fail "the kept CD is not read: $(grep '^sources' "$work/log")"

# 3. a mask changed from outside, as the picture editor would; Check, then Pack zip
kit=$(ls -d "$work"/ws/cars/* | head -n 1)
m=$(ls -S "$kit/art-generated/car_masks"/*_mask.png 2>/dev/null | head -n 1)
[ -n "$m" ] || fail "the Viper's kit has no mask"
chmod u+w "$m"   # Studio keeps art-generated read-only; this is a change from outside
python3 -I "$here/mask_poke.py" "$m" 30 30 20 20 255
run --game "$work/none" --frames 4 --steps "$row,ui-click:tweak_check,tweak-check" || fail "Check after the change: $(grep -E '^check|^tweak' "$work/log")"
grep -q '^check: ok' "$work/log" || fail "Check: $(grep '^check' "$work/log")"
cat "$work"/ws/tweaks/*/studio/check.ini 2>/dev/null | grep -q '^problems=0$' || fail "a clean tweak Check is not recorded for the Library"
grep -q 'car_masks/DVIPER/.*changed' "$work/log" || fail "the changed mask is not listed: $(grep -A5 '^tweak dviper' "$work/log")"
run --game "$work/none" --frames 4 --steps "$row,ui-click:tweak_check,ui-click:deliver,ui-click:tweak_pack,status" || fail "Pack zip: $(tail -3 "$work/log")"
grep -q '^status: pack zip: [0-9]* files\? packed' "$work/log" || fail "Pack zip did not say what went in: $(grep status "$work/log")"
zip=$t/build/dviper-tweak.zip
[ -f "$zip" ] || fail "no zip"
names=$(python3 -I -c "import sys, zipfile; print(' '.join(sorted(zipfile.ZipFile(sys.argv[1]).namelist())))" "$zip")
case "$names" in *car_masks/DVIPER/*_mask.png*mod.ini*|*mod.ini*car_masks/DVIPER/*) ;; *) fail "the zip holds: $names" ;; esac
case "$names" in *studio/*|*.psd*) fail "the zip carries what it must not: $names" ;; esac

# 4. the game installs the zip and the race reads the changed mask
if [ -n "$tnfs" ] && [ -x "$tnfs" ]; then
    export SDL_RENDER_DRIVER=software
    U=$work/user
    mkdir -p "$U/editions" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$U"
    id=$(sed -n 's/^id=//p' "$t/mod.ini")
    race_err=$work/err
    gate_start; "$tnfs" --user "$U" --install "$zip" >"$work/out" 2>"$work/err"; rc=$?; [ "$rc" -eq 0 ] || fail "--install of the zip: $(cat "$work/err")"
    printf 'name=Test\ncars=viper\ntracks=city\ntweaks=%s\n' "$id" > "$U/editions/first.ini"
    echo "edition=first" >> "$U/restomod.cfg"
    gate_start; timeout -k 5 120 "$tnfs" --data "$orig" --user "$U" --drive TR1 --node 200 --car 5 --screenshot "$work/f.ppm" >/dev/null 2>"$work/err"; rc=$?; [ "$rc" -eq 0 ] || fail "a race with the zip: $(tail -3 "$work/err")"
    grep -q "car mask: .*mods/$id/car_masks/DVIPER/" "$U/logs/spirited-drive.log" || fail "the race did not read the changed mask: $(grep 'car mask' "$U/logs/spirited-drive.log" | head -3)"
fi
[ "$failures" -eq 0 ] && echo "editor_first_start_flow: ok"
exit "$failures"
