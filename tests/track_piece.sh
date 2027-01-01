#!/bin/sh
# An added track's whole life outside the menus (dep59 step 5, T8): a piece made with track new --piece runs to its finish and through its
# results screens (--drive <id>), keeps its record in race_records_tracks2.dat by id and never in the original's file, is kept as Replay.rpx
# with the track's block, which plays back with the piece as it was and, without it or with it changed, does not play and says why (the
# text names the track's rules, not the cars').
# A card with traits_from=coastal meets traffic and police in a head-to-head; one without it meets none. A circuit (kind=circuit, here the
# CD's Rusty Springs under a stem of its own) starts on its grid, runs the laps chosen and ends on the circuit's results screen.
#   usage: track_piece.sh TNFS STUDIO ORIGINAL_DIR [PART...]   (no PART: finish replay refusals stock traffic circuit; replay to stock need the ones before them)
set -u
abs() { case $1 in /* | [A-Za-z]:/*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }
tnfs=$(abs "$1")
studio=$(abs "$2")
orig=$(abs "$3")
shift 3
parts=${*:-finish replay refusals stock traffic circuit}
repo=$(cd "$(dirname "$0")/.." && pwd)
[ -f "$orig/SIMDATA/MISC/AL1.TRI" ] || { echo "skip: no AL1.TRI in $orig"; exit 77; }
work=$(mktemp -d)
trap '[ -n "${KEEP:-}" ] && echo "kept $work" >&2 || find "$work" -delete' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEO_DRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIO_DRIVER=dummy SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0

printf 'section 24\nsection 40 turn=90 grade=3 bank=6 width=50\nsection 30 turn=-120 grade=-3 bank=-6\nsection 30 bank=0 grade=0 width=40\n' > "$work/loop.trk"
"$studio" track new "$work/loop.trk" --template AL1 --piece --id dune-run --stem DUNERUN --out "$work/piece" --data "$orig" >"$work/studio.log" 2>&1 ||
    { echo "FAIL: track new --piece: $(cat "$work/studio.log")" >&2; exit 1; }
piece=$work/piece
mkdir -p "$work/user" && . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user"

# Enter on each results screen once it has faded in (its mark:results=NAME); headless the first screen needs a second Enter (the pointer is not over Done yet)
through() {
    first=1
    for name in "$@"; do
        printf ',0:WAIT:mark:results=%s:120,300:ENTER' "$name"
        [ $first -eq 1 ] && printf ',300:ENTER'
        first=0
    done
    printf ',0:ELSE:ENTER:5,0:WAIT:mark:screen=after_race:120,300:ENTER'   # the last screen's Enter again after 5 s if the after-race menu has not come (one too early is not taken), then Enter on that menu
    printf ',0:ELSE:ENTER:5,0:WAIT:mark:music close:60'   # and again after 5 s if the race has not ended, then its end: left there, the game would wait out the original's 120 s deadline
}
log() { grep -v "^input script" "$work/user/logs/spirited-drive.log" 2>/dev/null; }
# The races' clock runs eight times faster (TNFS_CLOCK_RATE, the most the game takes): the same steps, an eighth of the wait. Escape comes on the replay's tick REPLAY_TICKS, not after seconds: the ticks replay_sync compares
# are the ones our 30 s before it gave (2026-11-25), whatever the clock's rate. TNFS_REPLAY_EXIT=1 ends the process at that Escape
REPLAY_TICKS=1800
replay() {   # the replay file $1, the mods folder $2 (none: no --mods): the status; stderr in err, the trace in replay.out
    script="0:WAIT:mark:spray_v4=1:120,0:WAIT:mark:trace=$REPLAY_TICKS:120,300:ESC"
    file=$1
    if [ -n "$2" ]; then set -- --mods "$2"; else set --; fi
    TNFS_REPLAY_EXIT=1 TNFS_CLOCK_RATE=8 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 TNFS_INPUT_SCRIPT=$script \
        timeout -k 5 120 "$tnfs" --data "$orig" --user "$work/user" "$@" --replay "$file" >"$work/replay.out" 2>"$work/err"
}

part_finish() {
    # the whole race to its finish (the autopilot, one lap) and through its three results screens; a clean end
    TNFS_CLOCK_RATE=8 TNFS_AUTOPILOT=1 TNFS_LAPS=1 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 \
        TNFS_INPUT_SCRIPT="0:WAIT:mark:spray_v4=1:120$(through segment track best_totals)" \
        timeout -k 5 300 "$tnfs" --data "$orig" --mods "$piece" --user "$work/user" --drive dune-run --car 5 --type 0 >"$work/race.out" 2>"$work/err"
    rc=$?
    [ "$rc" -eq 0 ] || fail "finish: the race ended with status $rc: $(tail -3 "$work/err")"
    log | grep -q "^finish: 0=" || fail "finish: the race did not finish"
    # its record by id, in the file of added tracks; the original's file has none of it
    [ -s "$work/user/race_records_tracks2.dat" ] || fail "finish: race_records_tracks2.dat was not made"
    [ -s "$work/user/replays/Replay.rpx" ] || fail "finish: no Replay.rpx"
    find "$work/user" -iname 'replay.rpl' | grep -q . && fail "finish: Replay.rpl was written"
    # the track's block (45 bytes), then the pieces' prints (8 + 9 * 32 = 296 bytes, step 4 of the records by print)
    [ "$(tail -c 296 "$work/user/replays/Replay.rpx" | head -c 8)" = "TNFSPRN1" ] || fail "finish: Replay.rpx does not end with the prints' block"
    [ "$(tail -c 341 "$work/user/replays/Replay.rpx" | head -c 8)" = "TNFSTRK1" ] || fail "finish: Replay.rpx has no track's block before the prints'"
    tail -c 341 "$work/user/replays/Replay.rpx" | head -c 45 | grep -q "dune-run" || fail "finish: the track's block does not name dune-run"
    cp "$work/user/replays/Replay.rpx" "$work/kept.rpx"
    cp "$work/race.out" "$work/race.kept"
}

part_replay() {
    # its replay with the piece plays the race it recorded (the trace of every tick both logged is the same), then Esc and Enter end it
    [ -s "$work/kept.rpx" ] || { fail "replay: no replay from finish"; return; }
    replay "$work/kept.rpx" "$piece"
    rc=$?
    [ "$rc" -eq 0 ] || fail "replay: with the piece it ended with status $rc: $(tail -3 "$work/err")"
    python3 "$repo/tools/replay_sync.py" race "$work/race.kept" "$work/replay.out" >"$work/sync" 2>&1 || fail "replay: not in sync: $(cat "$work/sync")"
    compared=$(sed -n 's/^[0-9]* ticks ([0-9]*\.\.\([0-9]*\)).*/\1/p' "$work/sync")
    [ "${compared:-0}" -ge "$REPLAY_TICKS" ] || fail "replay: the ticks compared end at ${compared:-none}, before $REPLAY_TICKS: $(cat "$work/sync")"
    echo "replay compared: $(head -1 "$work/sync")"
}

part_refusals() {
    [ -s "$work/kept.rpx" ] || { fail "refusals: no replay from finish"; return; }
    # without the piece: it names it
    replay "$work/kept.rpx" ""
    rc=$?
    { [ "$rc" -ne 0 ] && [ "$rc" -lt 128 ]; } || fail "refusals: without the piece: status $rc, not a clean failure"
    grep -q "replay: needs the mod dune-run" "$work/err" || fail "refusals: without the piece it did not name dune-run: $(tail -2 "$work/err")"
    # with the piece changed (another verge in its card), it does not play,
    # and the text names the track's rules, not the cars'
    changed=$work/changed
    cp -R "$piece" "$changed"
    chmod -R u+w "$changed"
    sed 's/^edge=grass$/edge=sand/' "$piece/mod.ini" > "$changed/mod.ini"   # a valid change the fingerprint takes: the verge
    replay "$work/kept.rpx" "$changed"
    rc=$?
    { [ "$rc" -ne 0 ] && [ "$rc" -lt 128 ]; } || fail "refusals: with the piece changed: status $rc, not a clean failure ($(tail -2 "$work/err"))"
    grep -q "replay: the mod dune-run has changed since this replay was made, or the game's rules for added tracks have" "$work/err" ||
        fail "refusals: with the piece changed the text is not the track's: $(tail -2 "$work/err")"
}

part_stock() {
    # Stock and Restored do not race it: no record file made by them, the replay file as it was
    for profile in stock restored; do
        echo "profile=$profile" > "$work/user/port.cfg"
        [ -f "$work/user/race_records_tracks2.dat" ] && touch -t 200001010000 "$work/user/race_records_tracks2.dat"   # back-dated, so a write by this run is newer than the marker whatever the clock's resolution
        touch -t 200001020000 "$work/stock.marker"
        timeout -k 5 120 "$tnfs" --data "$orig" --mods "$piece" --user "$work/user" --drive dune-run --car 5 --node 200 --screenshot "$work/s.ppm" >/dev/null 2>"$work/err" &&
            fail "stock: $profile raced an added track"
        cmp -s "$work/kept.rpx" "$work/user/replays/Replay.rpx" || fail "stock: $profile changed Replay.rpx"
        [ -n "$(find "$work/user" -name 'race_records_tracks2.dat' -newer "$work/stock.marker")" ] && fail "stock: $profile wrote race_records_tracks2.dat"
    done
    . "$(dirname "$0")/../tools/capture_preset.sh" && capture_preset_files "$work/user"
}

part_traffic() {
    # a head-to-head 600 ticks in, with and without traits_from=: the race's field as it was made
    based=$work/based
    cp -R "$piece" "$based"
    chmod -R u+w "$based"
    echo "traits_from=coastal" >> "$based/mod.ini"
    for dir in "$based" "$piece"; do
        TNFS_BANDS=0 timeout -k 5 120 "$tnfs" --data "$orig" --mods "$dir" --user "$work/user" --drive dune-run --car 5 --type 1 --node 600 \
            --screenshot "$work/t.ppm" >/dev/null 2>"$work/err" || fail "traffic: the race with $dir ended badly: $(tail -3 "$work/err")"
        field=$(log | grep "race field:" | tail -1)
        if [ "$dir" = "$based" ]; then
            echo "$field" | grep -q "police 1, traffic [1-9]" || fail "traffic: traits_from=coastal saw none: ${field:-no race field line}"
        else
            echo "$field" | grep -q "police 0, traffic 0" || fail "traffic: the piece without traits_from has: ${field:-no race field line}"
        fi
    done
}

part_circuit() {
    ring=$work/ring
    mkdir -p "$ring/SIMDATA/MISC" "$ring/SIMDATA/ETRACKFM" "$ring/SIMDATA/GTRACKFM"
    printf 'id=ring-loop\nname=Ring Loop\nversion=1\ntype=track\nstem=RING\nkind=circuit\nlaps=short\n' > "$ring/mod.ini"
    cp "$orig/SIMDATA/MISC/TR1.TRI" "$ring/SIMDATA/MISC/RING1.TRI"
    cp "$orig/SIMDATA/MISC/TR1INFO" "$ring/SIMDATA/MISC/RING1INFO"
    cp "$orig/SIMDATA/ETRACKFM/TR1_001.FAM" "$ring/SIMDATA/ETRACKFM/RING1_001.FAM"
    cp "$orig/SIMDATA/GTRACKFM/TR1_001.FAM" "$ring/SIMDATA/GTRACKFM/RING1_001.FAM"
    TNFS_CLOCK_RATE=8 TNFS_AUTOPILOT=1 TNFS_LAPS=3 TNFS_BANDS=0 TNFS_VERBOSE=1 TNFS_TRACE_PLAYER=30 TNFS_INPUT_SETTLE=300 \
        TNFS_INPUT_SCRIPT="0:WAIT:mark:spray_v4=1:120$(through circuit)" \
        timeout -k 5 300 "$tnfs" --data "$orig" --mods "$ring" --user "$work/user" --drive ring-loop --car 5 --type 0 >"$work/ring.out" 2>"$work/err"
    rc=$?
    [ "$rc" -eq 0 ] || fail "circuit: the race ended with status $rc: $(tail -3 "$work/err")"
    log | grep -q "free laps: 3 laps" || fail "circuit: the race did not take the 3 laps chosen"
    log | grep -q "^finish: 0=" || fail "circuit: the race did not finish"
    log | grep -q "mark:results=circuit" || fail "circuit: no circuit results screen"
    # the grid is at node 0: thirty ticks in, the car is still beside it (the ring has 512 nodes)
    node=$(sed -n 's/^trace 0 30: node \([0-9]*\) .*/\1/p' "$work/ring.out" | head -1)
    { [ -n "$node" ] && { [ "$node" -lt 20 ] || [ "$node" -gt 492 ]; }; } || fail "circuit: not on the grid at tick 30: node ${node:-none}"
}

for part in $parts; do
    case $part in
    finish|replay|refusals|stock|traffic|circuit) "part_$part" ;;
    *) echo "FAIL: no part $part" >&2; exit 2 ;;
    esac
done
[ "$failures" -eq 0 ] && echo "track_piece ($parts): all checks passed"
exit "$failures"
