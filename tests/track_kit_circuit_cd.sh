#!/bin/sh
# track kit and track build with the CD: each circuit, TR1..TR7, round-trips byte for byte under the new stem (its one ring, every art bank
# the CD has), with the port's light and masks, its card says circuit and the lap set, and a built circuit races.
# usage: track_kit_circuit_cd.sh STUDIO TNFS ORIGINAL_DIR PORT_DATA_DIR
set -u
studio=$1
tnfs=$2
orig=$3
port=$4
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0
[ -f "$orig/SIMDATA/MISC/TR3.TRI" ] || { echo "skip: no TR3.TRI in $orig"; exit 77; }

for pair in TR1:long TR2:short TR3:short TR4:long TR5:long TR6:short TR7:short; do
    base=${pair%:*}
    laps=${pair#*:}
    k="$work/$base"
    "$studio" track kit --from $base --id my-ring --stem MYRING --out "$k" --data "$orig" --port-data "$port" >"$work/log" 2>&1 || { fail "$base: track kit: $(cat "$work/log")"; continue; }
    grep -qx "kind=circuit" "$k/mod.ini" && grep -qx "laps=$laps" "$k/mod.ini" || fail "$base: the card: $(cat "$k/mod.ini")"
    "$studio" track build "$k" >"$work/log" 2>&1 || { fail "$base: track build: $(cat "$work/log")"; continue; }
    grep -q 'moved to the nearest palette colour' "$work/log" && fail "$base: an unedited kit moved pixels"
    b="$k/build/piece"
    for files in MISC/$base.TRI:MISC/MYRING1.TRI MISC/${base}INFO:MISC/MYRING1INFO ETRACKFM/${base}_001.FAM:ETRACKFM/MYRING1_001.FAM \
                 GTRACKFM/${base}_001.FAM:GTRACKFM/MYRING1_001.FAM NTRACKFM/${base}_T01.FAM:NTRACKFM/MYRING1_T01.FAM \
                 NTRACKFM/${base}_M01.FAM:NTRACKFM/MYRING1_M01.FAM NTRACKFM/${base}_R01.FAM:NTRACKFM/MYRING1_R01.FAM; do
        was="$orig/SIMDATA/${files%%:*}"
        made="$b/SIMDATA/${files#*:}"
        if [ -f "$was" ]; then
            cmp -s "$was" "$made" || fail "$base: ${files#*:} is not the CD's ${files%%:*}"
        else   # TR4 and TR5 have no traffic art
            [ ! -e "$made" ] || fail "$base: ${files#*:} is made from nothing"
        fi
    done
    # CR aside: a Windows checkout has CRLF and MSYS sed drops the CR
    [ ! -f "$port/track_light/$base.txt" ] || { { sed "s/^track $base\([[:space:]]\)*$/track MYRING1\1/" "$port/track_light/$base.txt" | tr -d '\r' >"$work/want"; } && tr -d '\r' <"$b/track_light/MYRING1.txt" | cmp -s "$work/want" -; } || fail "$base: the light"
    for m in "$port/track_masks/$base"/*.png; do
        [ -f "$m" ] || continue
        cmp -s "$m" "$b/track_masks/MYRING1/${m##*/}" || fail "$base: the mask ${m##*/}"
    done
done

# the built TR3 races, from its zip as the game installs it
mkdir -p "$work/mods/my-ring" "$work/user" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user"
( cd "$work/mods/my-ring" && unzip -q "$work/TR3/build/my-ring.zip" ) || fail "the zip does not unpack"
timeout -k 5 180 "$tnfs" --data "$orig" --mods "$work/mods/my-ring" --user "$work/user" --drive my-ring --car 5 --racers 1 --node 100 --screenshot "$work/a.ppm" >"$work/out" 2>"$work/err" ||
    fail "the built track did not race: $(tail -3 "$work/err")"
[ -s "$work/a.ppm" ] || fail "no frame from the built track"
grep -q "track piece: my-ring is track" "$work/user/logs/spirited-drive.log" || fail "the log does not say my-ring is a track piece"

# the built TR1's rally, from the menus' race with the player's Rally switch on, races its second road (TR5's)
mkdir -p "$work/mods/rally" "$work/user-rally" "$work/pref" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user-rally" && printf 'variant_rally=1\n' >> "$work/user-rally/port.cfg"
( cd "$work/mods/rally" && unzip -q "$work/TR1/build/my-ring.zip" ) || fail "TR1: the zip does not unpack"
TNFS_PREF_DIR="$work/pref" TNFS_VERBOSE=1 TNFS_TRACE_FAM=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT="0:WAIT:mark:race_keys:90,0:WAIT:mark:never:1" \
    timeout -k 5 180 "$tnfs" --data "$orig" --mods "$work/mods/rally" --user "$work/user-rally" --drive my-ring >"$work/out" 2>"$work/err"
rc=$?
[ "$rc" -eq 3 ] || fail "TR1: the rally drive ended $rc, not at the script's end: $(tail -3 "$work/err")"
grep -qi 'fam .*/MYRING2_001.FAM' "$work/user-rally/logs/spirited-drive.log" || fail "TR1: the rally did not read the second road's art: $(grep 'fam ' "$work/user-rally/logs/spirited-drive.log" | head -3)"

grep -q 'rally art, ' "$work/user-rally/logs/spirited-drive.log" && fail "TR1: the second road is the rally's own: its far road is as the CD has it"

# Studio's Drive on the rally road (TNFS_DRIVE_STAGE=2), with the player's Rally switch off: the second road is raced, as a rally
mkdir -p "$work/user-road2" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user-road2" && printf 'variant_rally=0\n' >> "$work/user-road2/port.cfg"
TNFS_DRIVE_STAGE=2 TNFS_PREF_DIR="$work/pref" TNFS_VERBOSE=1 TNFS_TRACE_FAM=1 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT="0:WAIT:mark:race_keys:90,0:WAIT:mark:never:1" \
    timeout -k 5 180 "$tnfs" --data "$orig" --mods "$work/mods/rally" --user "$work/user-road2" --drive my-ring >"$work/out" 2>"$work/err"
rc=$?
[ "$rc" -eq 3 ] || fail "TR1: the drive of the second road ended $rc: $(tail -3 "$work/err")"
grep -qi 'fam .*/MYRING2_001.FAM (m=0 r=1' "$work/user-road2/logs/spirited-drive.log" || fail "TR1: Drive on stage 2 did not race the second road as a rally: $(grep 'fam ' "$work/user-road2/logs/spirited-drive.log" | head -3)"

[ "$failures" -eq 0 ] && echo "track_kit_circuit_cd: ok"
exit $((failures != 0))
