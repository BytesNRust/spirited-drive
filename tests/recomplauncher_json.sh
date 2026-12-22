#!/bin/sh
# recomplauncher.json (packaging/recomplauncher/): valid against RecompLauncher's pinned schema, carried by the Windows zip and the AppImage, named in their READMEs.
# usage: tests/recomplauncher_json.sh <repo root>
set -u
repo=$1
fails=0
fail() { echo "FAIL: $*" >&2; fails=$((fails + 1)); }
d=$repo/packaging/recomplauncher
chk=$repo/tests/recomplauncher_schema.py
work=$(mktemp -d)
trap 'find "$work" -delete' EXIT
# the pinned copy is the one the note says
want=$(sed -n 's/^SHA-256 of the copy: //p' "$d/SCHEMA.md")
got=$(shasum -a 256 "$d/recomplauncher.schema.json" | cut -d' ' -f1)
[ -n "$want" ] && [ "$want" = "$got" ] || fail "recomplauncher.schema.json is not the pinned copy (SCHEMA.md says $want, the file is $got)"
# the file is valid, and the check is not blind: each of these made-up files must be refused
python3 -I "$chk" "$d/recomplauncher.schema.json" "$d/recomplauncher.json" || fail "recomplauncher.json does not validate against the schema"
printf '{"format":1,"repo":"a/b","name":"x","start":{"program":["x.exe"]},"nonsense":1}' > "$work/extra.json"
printf '{"repo":"a/b","name":"x"}' > "$work/noformat.json"
printf '{"format":1,"repo":"a/b","name":"x","start":{"program":[]}}' > "$work/empty.json"
printf '{"format":1,"saves":"{data}/a"}' > "$work/saves.json"
printf '{"format":1,"repo":"a/b","name":"x","start":{"program":["x.exe"]},"inputs":[{"id":"game","label":"x"}]}' > "$work/noformats.json"   # an input with no formats: an allOf rule
printf '{"format":1,"repo":"a/b","name":"x","start":{"program":["x.exe"]},"prepare":{"args":[]}}' > "$work/noprogram.json"
for bad in extra noformat empty saves noformats noprogram; do
    python3 -I "$chk" "$d/recomplauncher.schema.json" "$work/$bad.json" 2> /dev/null && fail "the check accepted $bad.json"
done
# keeps_copy names the build folder the step keeps what it needs in: folders.game (the schema cannot say it)
python3 -I -c 'import json,sys; j=json.load(open(sys.argv[1])); sys.exit(0 if not j.get("prepare",{}).get("keeps_copy") or j.get("folders",{}).get("game") else 1)' "$d/recomplauncher.json" || fail "keeps_copy is set and folders.game is not"
# the schema's prose rule the schema cannot check: a * only in the last part of a saves path
grep -E '"[^"]*\*[^"]*/' "$d/recomplauncher.json" && fail "a saves entry has a * before its last part"
# every network setting file the game writes in the player folder is kept (the port of a LAN race, the last internet address)
for f in net_address.txt net_host_port.txt net_host_port_lan.txt net_join_internet.txt; do
    grep -q "{data}/$f" "$d/recomplauncher.json" || fail "saves lacks {data}/$f"
done
# saved games and replays where the game writes them (saves/ and replays/ of the player folder), not at its root
for f in 'saves/*.SAV' 'saves/*.VAR' 'replays/*.RPL' 'replays/*.RPX'; do
    grep -qF "\"{data}/$f\"" "$d/recomplauncher.json" || fail "saves lacks {data}/$f"
done
grep -q '{data}/\*\.\(SAV\|VAR\|RPL\|RPX\)' "$d/recomplauncher.json" && fail "saves lists saved games or replays at the root of the player folder"
grep -q 'free_records\.dat' "$d/recomplauncher.json" && fail "saves lists free_records.dat, which the game no longer writes"
# the player picks what Play opens: the game (nothing added), or the Manager
python3 -I - "$d/recomplauncher.json" <<'EOF' || fail "no «Open at start» setting with Game (no argument) and Manager (--manager)"
import json, sys
s = [s for s in json.load(open(sys.argv[1])).get("settings", []) if s.get("label") == "Open at start"]
assert len(s) == 1 and s[0]["in"] == "args"
assert [(c["label"], c.get("args", [])) for c in s[0]["choices"]] == [("Game", []), ("Manager", ["--manager"])]
EOF
# carried by the packages, and told in their READMEs (one line each)
grep -q 'cp "\$SRC_DIR/packaging/recomplauncher/recomplauncher.json" "\$DIR/"' "$repo/tools/package_windows.sh" || fail "package_windows.sh does not put recomplauncher.json beside Spirited Drive.exe"
grep -q 'cp "\$SRC_DIR/packaging/recomplauncher/recomplauncher.json" "\$APP/"' "$repo/tools/package_appimage.sh" || fail "package_appimage.sh does not put recomplauncher.json at the AppDir root"
for s in package_windows package_appimage; do
    grep -q 'recomplauncher.json is only for RecompLauncher; the game does not read it' "$repo/tools/$s.sh" || fail "$s.sh: the README does not say what recomplauncher.json is"
done
# the start entries name what the packages hold
grep -q '"Spirited Drive.exe"' "$d/recomplauncher.json" || fail "start.program does not name Spirited Drive.exe"
grep -q 'Spirited-Drive-.*linux-\$ARCH_NAME.AppImage' "$repo/tools/package_appimage.sh" && grep -q '\.AppImage"' "$d/recomplauncher.json" || fail "start.program names no AppImage"
[ "$fails" = 0 ]
