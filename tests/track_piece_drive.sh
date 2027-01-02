#!/bin/sh
# A track piece races (dep59 step 5, T4): track new --piece makes one, --drive <id> runs it in Restomod from the first stage and draws the frame;
# Stock and Restored do not have it; a nonsense id is refused by name.
# usage: track_piece_drive.sh TNFS STUDIO ORIGINAL_DIR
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
"$studio" track new "$work/loop.trk" --template AL1 --piece --id demo-stage --stem DEMOST --out "$work/piece" --data "$orig" >"$work/log" 2>&1 || { echo "FAIL: track new --piece: $(cat "$work/log")" >&2; exit 1; }

run() {   # PROFILE, then the arguments
    profile=$1; shift
    mkdir -p "$work/user_$profile" && echo "profile=$profile" > "$work/user_$profile/port.cfg"
    timeout -k 5 120 "$tnfs" --data "$orig" --user "$work/user_$profile" "$@" >"$work/out" 2>"$work/err"
}

run restomod --mods "$work/piece" --drive demo-stage --car 5 --racers 1 --node 200 --screenshot "$work/a.ppm" || fail "the piece did not race: $(tail -3 "$work/err")"
[ -s "$work/a.ppm" ] || fail "no frame from the piece"
grep -q "track piece: demo-stage is track 16" "$work/user_restomod/logs/spirited-drive.log" || fail "the log does not say the piece is track 16"
run restomod --mods "$work/piece" --drive demo-stage --car 5 --racers 1 --node 400 --screenshot "$work/b.ppm" || fail "the piece did not race to node 400"
[ "$(cksum < "$work/a.ppm")" != "$(cksum < "$work/b.ppm")" ] || fail "the frames at 200 and 400 are the same"
run restomod --mods "$work/piece" --drive no-such-track --car 5 --racers 1 --node 200 --screenshot "$work/c.ppm" && fail "an unknown id raced"
grep -q "no-such-track" "$work/err" || fail "the refusal does not name the id: $(cat "$work/err")"
# P2: the card's own traits keys reach the race: police without traffic in a head-to-head (the piece has no traits_from, so neither by default)
cp -R "$work/piece" "$work/keys"
echo "police=yes" >> "$work/keys/mod.ini"
run restomod --mods "$work/keys" --drive demo-stage --car 5 --type 1 --node 200 --screenshot "$work/e.ppm" || fail "the piece with police=yes did not race: $(tail -3 "$work/err")"
grep -q "race field: 2 racers, police 1, traffic 0" "$work/user_restomod/logs/spirited-drive.log" || fail "police=yes: $(grep 'race field' "$work/user_restomod/logs/spirited-drive.log" | tail -1)"
echo "traffic=yes" >> "$work/keys/mod.ini"
run restomod --mods "$work/keys" --drive demo-stage --car 5 --type 1 --node 200 --screenshot "$work/f.ppm" || fail "the piece with traffic=yes did not race: $(tail -3 "$work/err")"
grep -q "race field: 2 racers, police 1, traffic 6" "$work/user_restomod/logs/spirited-drive.log" || fail "traffic=yes: $(grep 'race field' "$work/user_restomod/logs/spirited-drive.log" | tail -1)"
# P12: the card's start, run_off and splits reach the race: the same ticks from a moved grid draw another stretch of road
cp -R "$work/piece" "$work/lines"
printf 'start=300\nrun_off=90\nsplits=10,30,50,90\n' >> "$work/lines/mod.ini"
run restomod --mods "$work/lines" --drive demo-stage --car 5 --racers 1 --node 200 --screenshot "$work/g.ppm" || fail "the piece with start=300 did not race: $(tail -3 "$work/err")"
[ -s "$work/g.ppm" ] && [ "$(cksum < "$work/a.ppm")" != "$(cksum < "$work/g.ppm")" ] || fail "start=300 did not move the race"
# the dawn art is optional (an added track often has none): the race takes the midday art and says nothing of a missing file
cp -R "$work/piece" "$work/nodawn"
rm "$work/nodawn/SIMDATA/NTRACKFM/DEMOST1_T01.FAM"
run restomod --mods "$work/nodawn" --drive demo-stage --car 5 --racers 1 --node 200 --screenshot "$work/h.ppm" || fail "the piece without _T01 did not race: $(tail -3 "$work/err")"
[ -s "$work/h.ppm" ] || fail "no frame from the piece without _T01"
if grep -i "_T01\.fam" "$work/user_restomod/logs/spirited-drive.log" >"$work/t01"; then fail "a missing optional _T01 is logged: $(head -3 "$work/t01")"; fi
# times= and weathers=: a saved hour or weather the track does not take gives its first (light effects on)
cp -R "$work/piece" "$work/hours"
printf 'times=night,day\nweathers=rain\n' >> "$work/hours/mod.ini"
mkdir -p "$work/user_restomod"
printf 'light_effects=1\nlight_time=dusk\nweather=clear\n' > "$work/user_restomod/restomod.cfg"
run restomod --mods "$work/hours" --drive demo-stage --car 5 --racers 1 --node 5 --verbose --screenshot "$work/i.ppm" || fail "the piece with times= did not race: $(tail -3 "$work/err")"
grep -q "race conditions: time 0, weather 2," "$work/user_restomod/logs/spirited-drive.log" || fail "times=night,day weathers=rain with dusk and clear saved: $(grep 'race conditions' "$work/user_restomod/logs/spirited-drive.log" | tail -1)"
for profile in stock restored; do
    run "$profile" --mods "$work/piece" --drive demo-stage --car 5 --racers 1 --node 200 --screenshot "$work/d.ppm" && fail "$profile raced an added track"
done

[ "$failures" -eq 0 ] && echo "track_piece_drive: ok"
exit $((failures != 0))
