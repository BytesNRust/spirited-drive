#!/bin/sh
# The car's Sound step, headless: it is a step like Handling (not an empty one), its click shows the card with "Sound from"; a car picked in that box and saved is in
# mod.ini; Listen has the game mix that car's engine into build/listen/<word>.wav and plays it (that part needs the game and the CD's files).
# usage: editor_sound_step.sh EDITOR SOURCE_DIR TNFS
. "$(dirname "$0")/editor_headless_common.sh"
src=$2 game=$3
# a home of the test's own: what Add replaces and Remove takes goes to its trash
export HOME="$work/home" XDG_DATA_HOME="$work/home/.local/share"
mkdir -p "$HOME/.Trash"
trashed() { find "$HOME/.Trash" "$XDG_DATA_HOME/Trash/files" -type f -name "$1*" 2>/dev/null | while read -r f; do cmp -s "$f" "$2" && echo "$f"; done | grep -q .; }
kit=$work/kit
mkdir -p "$work/ws" "$kit/art-generated/model/near/bank"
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

# piece 2: the car's own engine, under load and off the throttle: copied into the car's folder as Choose... does it (--engine-wav, --engine-off-wav)
python3 - "$work" <<'P'
import struct, sys, wave
for name, hz in (("load.wav", 250), ("coast.wav", 125)):
    w = wave.open(sys.argv[1] + "/" + name, "wb")
    w.setnchannels(1), w.setsampwidth(2), w.setframerate(22050)
    w.writeframes(b"".join(struct.pack("<h", 12000 if i * hz * 2 // 22050 % 2 else -12000) for i in range(4410)))
    w.close()
P
printf 'not a wav' >"$work/bad.wav"
out=$(studio --engine-off-wav "$work/coast.wav") && fail "the off-throttle sound was taken with no engine under load: $out"
[ ! -e "$kit/engine_off.wav" ] || fail "engine_off.wav was written with no engine.wav"
out=$(studio --engine-wav "$work/bad.wav") && fail "a file that is no WAV was taken: $out"
echo "$out" | grep -q "engine-wav" || fail "the refusal does not say which option: $out"
[ ! -e "$kit/engine.wav" ] || fail "a refused file was written"
out=$(studio --engine-wav "$work/load.wav" --engine-off-wav "$work/coast.wav") || fail "choosing the two sounds: $out"
cmp -s "$work/load.wav" "$kit/engine.wav" && cmp -s "$work/coast.wav" "$kit/engine_off.wav" || fail "the car's folder has not the two sounds: $out"
# with a sound of its own, the screen says what "Sound from" is still for
out=$(studio --steps ui-click:step_Sound,ui-hover:own_sound_note,0.5) || fail "no note on what Sound from covers: $out"
# another sound over one the car has: the one before is kept, in the trash
out=$(studio --engine-wav "$work/coast.wav") || fail "choosing over the engine sound: $out"
trashed engine "$work/load.wav" || fail "the sound that was replaced is gone: $out"
studio --engine-wav "$work/load.wav" >/dev/null || fail "choosing the load sound again"
out=$(studio --steps ui-click:step_Sound,ui-click:engine_off_remove,status) || fail "Remove (off): $out"
[ ! -e "$kit/engine_off.wav" ] && [ -f "$kit/engine.wav" ] || fail "Remove (off) removed the wrong file: $out"
studio --engine-off-wav "$work/coast.wav" >/dev/null || fail "choosing the off sound again"
if [ -f "$src/original/SIMDATA/SOUNDBNK/VIPERSW.BNK" ] || [ -f "$src/original/SIMDATA/SOUNDBNK/Vipersw.bnk" ]; then
    cp "$kit/build/listen/viper.wav" "$work/stock.wav" 2>/dev/null
    out=$(studio --cd "$src/original" --game "$game" --steps ui-click:step_Sound,ui-click:listen_engine,listen-wait,status) || fail "Listen with an own engine: $out"
    echo "$out" | grep -q "^status: playing the viper engine" || fail "Listen with an own engine said: $out"
    cmp -s "$work/stock.wav" "$kit/build/listen/viper.wav" && fail "Listen did not use the car's own engine"
fi
out=$(studio --steps ui-click:step_Sound,ui-click:engine_remove,status) || fail "Remove: $out"
[ ! -e "$kit/engine.wav" ] && [ ! -e "$kit/engine_off.wav" ] || fail "Remove (under load) leaves a sound: $out"
out=$(studio --steps ui-click:step_Sound,ui-absent:own_sound_note) || fail "the note stays with no sound of its own: $out"

# piece 3: the car's own gear click, apart from the engine's sounds (--shift-wav)
out=$(studio --shift-wav "$work/bad.wav") && fail "a file that is no WAV was taken as the gear click: $out"
echo "$out" | grep -q "shift-wav" || fail "the refusal does not say which option: $out"
out=$(studio --shift-wav "$work/load.wav") || fail "choosing the gear click: $out"
cmp -s "$work/load.wav" "$kit/shift.wav" || fail "the car's folder has not the gear click: $out"
out=$(studio --steps ui-click:step_Sound,ui-click:shift_remove,status) || fail "Remove (shift): $out"
[ ! -e "$kit/shift.wav" ] || fail "Remove leaves the gear click: $out"
trashed shift "$work/load.wav" || fail "the removed gear click is not in the trash: $out"
echo "$out" | grep -q "trash" || fail "Remove does not say where the file went: $out"

[ "$failures" = 0 ] && echo ok
exit "$failures"
