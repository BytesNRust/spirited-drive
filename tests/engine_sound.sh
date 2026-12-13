#!/bin/sh
# tnfs --engine-sound WORD --wav OUT.wav: what Studio's Listen plays. The named car's engine bank, mixed by the game's sound code with no window and no audio
# device, held at three revs (a second each). Needs the CD's files (77 without them).
# usage: engine_sound.sh TNFS SOURCE_DIR PYTHON
set -eu
tnfs=$1 cd_dir=$2/original python=$3
[ -f "$cd_dir/SIMDATA/SOUNDBNK/911_SW.BNK" ] || [ -f "$cd_dir/SIMDATA/SOUNDBNK/911_sw.bnk" ] || { echo "skipped: no game files"; exit 77; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy TNFS_NO_SEND=1
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
listen() { "$tnfs" --user "$work/user" --data "$cd_dir" --engine-sound "$1" --wav "$2"; }

listen 911 "$work/911.wav" >"$work/log" 2>&1 || fail "911: $(cat "$work/log")"
listen viper "$work/viper.wav" >"$work/log" 2>&1 || fail "viper: $(cat "$work/log")"
listen warrior "$work/warrior.wav" >"$work/log" 2>&1 || fail "warrior: $(cat "$work/log")"
cat >"$work/wav.py" <<'PY'
import array, sys, wave
def read(path):
    w = wave.open(path, "rb")
    assert (w.getnchannels(), w.getsampwidth()) == (2, 2), path
    rate, n = w.getframerate(), w.getnframes()
    assert abs(n - 3 * rate) <= rate // 10, "%s: %.2f s, not 3" % (path, n / rate)
    a = array.array("h", w.readframes(n))
    return rate, [a[2 * i] + a[2 * i + 1] for i in range(n)]
sounds = {}
for path in sys.argv[1:]:
    rate, s = read(path)
    for k in range(3):
        part = s[k * rate + rate // 4:(k + 1) * rate - rate // 4]
        assert max(map(abs, part)) > 500, "%s: second %d is silent" % (path, k + 1)
    sounds[path] = s
    # higher revs, a higher note: more zero crossings in the third second than in the first
    cross = lambda x: sum(1 for a, b in zip(x, x[1:]) if (a < 0) != (b < 0))
    first, last = cross(s[rate // 4:3 * rate // 4]), cross(s[2 * rate + rate // 4:2 * rate + 3 * rate // 4])
    assert last > first, "%s: the revs do not rise (%d then %d crossings)" % (path, first, last)
assert len({tuple(v) for v in sounds.values()}) == len(sounds), "two cars sound the same"
PY
"$python" "$work/wav.py" "$work/911.wav" "$work/viper.wav" "$work/warrior.wav" >"$work/log" 2>&1 || fail "$(tail -1 "$work/log")"

listen trabant "$work/no.wav" >"$work/log" 2>&1 && fail "a car that is not one was played"
grep -q "warrior" "$work/log" || fail "the refusal does not list the words: $(cat "$work/log")"
[ ! -e "$work/no.wav" ] || fail "a WAV was left for a refused word"
listen 911 "$work/no/such/folder.wav" >"$work/log" 2>&1 && fail "a WAV that cannot be written was taken"

# port (piece 2): a car piece's own engine loop in place of its sound_from's (--engine-own DIR: engine.wav under load, engine_off.wav off it)
cat >"$work/tone.py" <<'PY'
import sys, wave, struct
w = wave.open(sys.argv[1], "wb")
w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000)
half = 16000 // (2 * int(sys.argv[2])) if int(sys.argv[2]) else 0
w.writeframes(b"".join(struct.pack("<h", 0 if not half else (9000 if (i // half) % 2 == 0 else -9000)) for i in range(8000)))
PY
tone() { "$python" "$work/tone.py" "$1" "$2"; }
own() { "$tnfs" --user "$work/user" --data "$cd_dir" --engine-sound 911 --engine-own "$1" --wav "$2" >"$work/log" 2>&1; }
mkdir -p "$work/low" "$work/high" "$work/both" "$work/muted" "$work/none" "$work/bad"
tone "$work/low/engine.wav" 250
tone "$work/high/engine.wav" 1000
tone "$work/both/engine.wav" 250 && tone "$work/both/engine_off.wav" 250
tone "$work/muted/engine.wav" 250 && tone "$work/muted/engine_off.wav" 0
for d in low high both muted; do own "$work/$d" "$work/$d.wav" || fail "own engine $d: $(cat "$work/log")"; done
cmp -s "$work/low.wav" "$work/911.wav" && fail "an own engine sounds as the 911's"
cmp -s "$work/low.wav" "$work/both.wav" || fail "without engine_off.wav, engine.wav does not play off the throttle too"
cmp -s "$work/low.wav" "$work/muted.wav" && fail "engine_off.wav is not what plays off the throttle"
cat >"$work/cross.py" <<'PY'
import array, sys, wave
def crossings(path):
    w = wave.open(path, "rb")
    rate, a = w.getframerate(), array.array("h", w.readframes(w.getnframes()))
    s = [a[2 * i] + a[2 * i + 1] for i in range(len(a) // 2)][rate + rate // 4:2 * rate - rate // 4]
    return sum(1 for x, y in zip(s, s[1:]) if (x < 0) != (y < 0))
low, high = crossings(sys.argv[1]), crossings(sys.argv[2])
assert high > 2 * low, "a 1000 Hz loop does not sound higher than a 250 Hz one (%d, %d crossings)" % (high, low)
PY
"$python" "$work/cross.py" "$work/low.wav" "$work/high.wav" >"$work/err" 2>&1 || fail "$(tail -1 "$work/err")"
own "$work/none" "$work/none.wav" && fail "a folder without engine.wav was played"
grep -q "engine.wav" "$work/log" || fail "the refusal does not name engine.wav: $(cat "$work/log")"
printf 'junk' >"$work/bad/engine.wav"
own "$work/bad" "$work/bad.wav" && fail "a bad engine.wav was played"
[ ! -e "$work/none.wav" ] && [ ! -e "$work/bad.wav" ] || fail "a WAV was left for a refused engine"

[ "$failures" = 0 ] && echo ok
exit "$failures"
