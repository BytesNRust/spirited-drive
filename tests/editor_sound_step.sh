#!/bin/sh
# The car's Sound step, headless: it is a step like Handling (not an empty one), its click shows the card with "Sound from"; a car picked in that box and saved is in
# mod.ini; Listen has the game mix that car's engine into build/listen/<word>.wav and plays it (that part needs the game and the CD's files).
# usage: editor_sound_step.sh EDITOR SOURCE_DIR TNFS
. "$(dirname "$0")/editor_headless_common.sh"
src=$2 game=$3
kit=$work/kit
mkdir -p "$work/ws" "$kit/model/near/bank"
printf 'id=own\nname=Own\nversion=1\ntype=car\nstem=MYCAR\nsound_from=911\n' >"$kit/mod.ini"
studio() { TNFS_NO_SEND=1 "$editor" "$kit" --workspace "$work/ws" --user "$work/u" --window 1440x900 --frames 10 "$@" 2>&1; }

out=$(studio --steps print-step) || fail "the kit: $out"
echo "$out" | grep -q '^step [0-9]: Sound$' || fail "Sound is not a step of an own car: $out"
out=$(studio --steps ui-click:step_Sound,print-step,print-panels) || fail "step Sound: $out"
echo "$out" | grep -q '^step [0-9]: Sound \*$' || fail "Sound is not the active step after its click: $out"
echo "$out" | grep -q '^panel [0-9]*: Car: open' || fail "step Sound: the card is not open: $out"

out=$(studio --steps ui-click:step_Sound,ui-click:sound_from_box,ui-click:sound_from_viper,save,status) || fail "picking the Viper's sound: $out"
grep -qx 'sound_from=viper' "$kit/mod.ini" || fail "the picked sound is not in mod.ini: $(cat "$kit/mod.ini") ($out)"

if [ -f "$src/original/SIMDATA/SOUNDBNK/VIPERSW.BNK" ] || [ -f "$src/original/SIMDATA/SOUNDBNK/Vipersw.bnk" ]; then
    out=$(studio --cd "$src/original" --game "$game" --steps ui-click:step_Sound,ui-click:listen_engine,listen-wait,status) || fail "Listen: $out"
    echo "$out" | grep -q "^status: playing the viper engine" || fail "Listen said something else: $out"
    [ "$(wc -c <"$kit/build/listen/viper.wav" 2>/dev/null || echo 0)" -gt 100000 ] || fail "Listen wrote no sound: $out"
fi

[ "$failures" = 0 ] && echo ok
exit "$failures"
