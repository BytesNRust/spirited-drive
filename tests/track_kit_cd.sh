#!/bin/sh
# track kit and track build with the CD: each of AL, CL and CY round-trips byte for byte under the new stem (all three stages, every art bank
# the CD has), with the port's light and masks, and the built track races.
# usage: track_kit_cd.sh STUDIO TNFS ORIGINAL_DIR PORT_DATA_DIR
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
[ -f "$orig/SIMDATA/MISC/CL1.TRI" ] || { echo "skip: no CL1.TRI in $orig"; exit 77; }

for base in AL CL CY; do
    k="$work/$base"
    "$studio" track kit --from $base --id my-road --stem MYROAD --out "$k" --data "$orig" --port-data "$port" >"$work/log" 2>&1 || { fail "$base: track kit: $(cat "$work/log")"; continue; }
    "$studio" track build "$k" >"$work/log" 2>&1 || { fail "$base: track build: $(cat "$work/log")"; continue; }
    grep -q 'moved to the nearest palette colour' "$work/log" && fail "$base: an unedited kit moved pixels"
    b="$k/build/piece"
    for n in 1 2 3; do
        for pair in MISC/$base$n.TRI:MISC/MYROAD$n.TRI MISC/$base${n}INFO:MISC/MYROAD${n}INFO ETRACKFM/$base${n}_001.FAM:ETRACKFM/MYROAD${n}_001.FAM \
                    GTRACKFM/$base${n}_001.FAM:GTRACKFM/MYROAD${n}_001.FAM NTRACKFM/$base${n}_T01.FAM:NTRACKFM/MYROAD${n}_T01.FAM \
                    NTRACKFM/$base${n}_M01.FAM:NTRACKFM/MYROAD${n}_M01.FAM NTRACKFM/$base${n}_R01.FAM:NTRACKFM/MYROAD${n}_R01.FAM; do
            was="$orig/SIMDATA/${pair%%:*}"
            made="$b/SIMDATA/${pair#*:}"
            [ -f "$was" ] || { fail "$base: the CD has no ${pair%%:*}"; continue; }
            cmp -s "$was" "$made" || fail "$base: ${pair#*:} is not the CD's ${pair%%:*}"
        done
        # CR aside: a Windows checkout has CRLF and MSYS sed drops the CR
        [ ! -f "$port/track_light/$base$n.txt" ] || { { sed "s/^track $base$n\([[:space:]]\)*$/track MYROAD$n\1/" "$port/track_light/$base$n.txt" | tr -d '\r' >"$work/want"; } && tr -d '\r' <"$b/track_light/MYROAD$n.txt" | cmp -s "$work/want" -; } || fail "$base: the light of stage $n"
        for m in "$port/track_masks/$base$n"/*.png; do
            [ -f "$m" ] || continue
            cmp -s "$m" "$b/track_masks/MYROAD$n/${m##*/}" || fail "$base: the mask ${m##*/} of stage $n"
        done
    done
done

# the built CL races, from its zip as the game installs it
mkdir -p "$work/mods/my-road" "$work/user" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user"
( cd "$work/mods/my-road" && unzip -q "$work/CL/build/my-road.zip" ) || fail "the zip does not unpack"
timeout -k 5 180 "$tnfs" --data "$orig" --mods "$work/mods/my-road" --user "$work/user" --drive my-road --car 5 --racers 1 --node 300 --screenshot "$work/a.ppm" >"$work/out" 2>"$work/err" ||
    fail "the built track did not race: $(tail -3 "$work/err")"
[ -s "$work/a.ppm" ] || fail "no frame from the built track"
grep -q "track piece: my-road is track" "$work/user/logs/spirited-drive.log" || fail "the log does not say my-road is a track piece"

[ "$failures" -eq 0 ] && echo "track_kit_cd: ok"
exit $((failures != 0))
