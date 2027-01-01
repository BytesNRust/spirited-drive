#!/bin/sh
# --drive <id> races the added track of that id (Studio's Drive is this) even when the id begins with the letters of a CD track (al, cl, cy, tr<n>);
# the CD's own names still race the CD's tracks with the piece turned on.
# usage: track_piece_drive_names.sh TNFS STUDIO ORIGINAL_DIR
set -u
tnfs=$1
studio=$2
orig=$3
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy

[ -f "$orig/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no AL1.TRI"; exit 77; }
printf 'section 24\nsection 40 turn=90 grade=3 bank=6 width=50\nsection 30 turn=-120 grade=-3 bank=-6\nsection 30 bank=0 grade=0 width=40\n' > "$work/loop.trk"
mkdir -p "$work/user" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user"

run() { "$tnfs" --data "$orig" --user "$work/user" "$@" --car 5 --racers 1 --node 200 >"$work/out" 2>"$work/err"; }

for id in alpine-loop clay-pass city-ring tr3-tribute al1-remake; do
    "$studio" track new "$work/loop.trk" --template AL1 --piece --id "$id" --stem DEMOST --out "$work/$id" --data "$orig" >"$work/log" 2>&1 || { echo "FAIL: track new --piece $id: $(cat "$work/log")" >&2; exit 1; }
    rm -f "$work/user/logs/spirited-drive.log"
    run --mods "$work/$id" --drive "$id" --screenshot "$work/$id.ppm" || fail "$id did not race: $(tail -3 "$work/err")"
    [ -s "$work/$id.ppm" ] || fail "no frame from $id"
    grep -q "track piece: $id is track" "$work/user/logs/spirited-drive.log" || fail "$id was not taken as the added track"
done

for cd_name in al1 cy2 tr3; do
    run --drive "$cd_name" --screenshot "$work/plain.ppm" || fail "the CD's $cd_name did not race: $(tail -3 "$work/err")"
    run --mods "$work/alpine-loop" --drive "$cd_name" --screenshot "$work/with.ppm" || fail "the CD's $cd_name did not race with a piece on: $(tail -3 "$work/err")"
    cmp -s "$work/plain.ppm" "$work/with.ppm" || fail "a piece turned on changed the CD's $cd_name"
done

[ "$failures" -eq 0 ] && echo "track_piece_drive_names: ok"
exit $((failures != 0))
