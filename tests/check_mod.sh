#!/bin/sh
# tnfs --check-mod FILE.zip: the validator of --install without installing, what the catalogue's intake runs on a submitted zip. A good tweak
# says "ok <id> <version> <type> <format>"; a tweak carrying a TRI, a card that is not one and a file that is no zip are refused with a reason
# and status 1; nothing is installed either way. No CD is needed.
# With --no-cd (the intake has no CD) a format 2 mod is checked against the committed table of the CD's files: "ok-no-cd <id> <version> <type> <format> <n>",
# n the files the mod takes from the CD. The names, sizes and hashes used here are read from the table's source: no byte of the CD is needed.
# usage: check_mod.sh TNFS PYTHON CD_FILES_C
set -u
tnfs=$1
python=$2
table=$3
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
failures=0
fail() { echo "FAIL: $*" >&2; failures=$((failures + 1)); }
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ASAN_OPTIONS=detect_leaks=0
"$python" - "$work" "$table" <<'EOF'
import hashlib, re, struct, sys, zipfile
work = sys.argv[1]
cd = {m[0]: (int(m[1]), m[2]) for m in re.findall(r'\{ "([^"]+)", (\d+), "([0-9a-f]{64})" \}', open(sys.argv[2]).read())}
def zip_of(name, files):
    with zipfile.ZipFile(f"{work}/{name}.zip", "w") as z:
        for n, data in files.items():
            z.writestr(n, data)
card = "id=my-tweak\nname=My tweak\nversion=1.0\n"
zip_of("good", {"mod.ini": card, "readme.txt": "hi\n"})
zip_of("tri", {"mod.ini": card, "SIMDATA/DRIVEDAT/AL1.TRI": "x"})
zip_of("card", {"mod.ini": "name=No id\n"})
open(f"{work}/junk.zip", "w").write("not a zip\n")
art = "FRONTEND/ART/CREDITS.QFS"
size, sha = cd[art]
two = "id=my-tweak\nname=My tweak\nversion=1.0\nformat=2\n"
zip_of("cd", {"mod.ini": two, "files.ini": f"{art} = cd {art} {sha}\n"})
zip_of("wrong", {"mod.ini": two, "files.ini": f"{art} = cd {art} {'0' * 64}\n"})
own = b"my own picture bytes"
patch = b"SDP1" + struct.pack("<I", size) + bytes.fromhex(sha) + struct.pack("<I", len(own)) + hashlib.sha256(own).digest() + b"\x02" + struct.pack("<I", len(own)) + own + b"\x00"
zip_of("patched", {"mod.ini": two, "files.ini": f"{art} = patch patches/a.sdp {art} {sha}\n", "patches/a.sdp": patch})
EOF
cmd() { "$tnfs" --user "$work/user" --check-mod "$1" >"$work/out" 2>"$work/err"; }
cmd "$work/good.zip" || fail "the good zip is refused: $(cat "$work/err")"
[ "$(cat "$work/out")" = "ok my-tweak 1.0 tweak 1" ] || fail "the good zip says: $(cat "$work/out")"
for z in tri card junk missing; do
    cmd "$work/$z.zip"
    status=$?
    [ $status -eq 1 ] || fail "$z: status $status, not 1"
    grep -q "^tnfs: " "$work/err" || fail "$z: no reason on stderr: $(cat "$work/err")"
    [ ! -s "$work/out" ] || fail "$z: says on stdout: $(cat "$work/out")"
done
nocd() { "$tnfs" --user "$work/user" --check-mod --no-cd "$1" >"$work/out" 2>"$work/err"; }
nocd "$work/good.zip" || fail "--no-cd: the good zip is refused: $(cat "$work/err")"
[ "$(cat "$work/out")" = "ok-no-cd my-tweak 1.0 tweak 1 0" ] || fail "--no-cd: the good zip says: $(cat "$work/out")"
for z in cd patched; do
    nocd "$work/$z.zip" || fail "--no-cd: $z is refused: $(cat "$work/err")"
    [ "$(cat "$work/out")" = "ok-no-cd my-tweak 1.0 tweak 2 1" ] || fail "--no-cd: $z says: $(cat "$work/out")"
done
for z in wrong tri junk; do
    nocd "$work/$z.zip"
    status=$?
    [ $status -eq 1 ] || fail "--no-cd: $z: status $status, not 1"
    grep -q "^tnfs: " "$work/err" || fail "--no-cd: $z: no reason on stderr: $(cat "$work/err")"
    [ ! -s "$work/out" ] || fail "--no-cd: $z: says on stdout: $(cat "$work/out")"
done
cmd "$work/cd.zip" && fail "the plain check takes a mod that needs the CD, with none set up: $(cat "$work/out")"
[ ! -e "$work/user/mods" ] || fail "a check installed something: $(find "$work/user/mods")"
[ $failures -eq 0 ]
