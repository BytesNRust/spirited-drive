#!/bin/sh
# M9 PR8: the Light step of an own (traced) track, headless. The panel opens on the project's own light/track_light/<STEM>1.txt, made with a neutral default on the first open;
# what is set there is saved there and Build puts that file in the piece. No CD data.
# usage: editor_trace_light.sh EDITOR
. "$(dirname "$0")/editor_headless_common.sh"

mkdir "$work/own"
printf 'id=own\nname=Own road\nauthor=\nstem=OWN\nart=GENERIC.FAM\n' > "$work/own/project.ini"
printf '{\n  "version": 1,\n  "width": 40.0,\n  "points": [[0.0, 0.0], [0.0, 60.0], [0.0, 120.0], [0.0, 180.0], [0.0, 240.0], [0.0, 300.0]]\n}\n' > "$work/own/trace.json"
art=$(dirname "$editor")/GENERIC.FAM
[ -f "$art" ] || art=$(find "$(dirname "$editor")" -name GENERIC.FAM | head -1)
cp "$art" "$work/own/GENERIC.FAM" || { echo "FAIL: no GENERIC.FAM beside the editor" >&2; exit 1; }
file="$work/own/light/track_light/OWN1.txt"

piece_light() {   # the light file the built piece holds, on stdout; status 1 when it holds none
    python3 -c 'import sys, zipfile
z = zipfile.ZipFile(sys.argv[1])
if "track_light/OWN1.txt" not in z.namelist(): sys.exit(1)
sys.stdout.buffer.write(z.read("track_light/OWN1.txt"))' "$work/own/build/own.zip"
}

# before the step is ever opened there is no file, and the piece has none
"$editor" "$work/own" --frames 4 --build >"$work/log" 2>&1 || fail "build before the Light step: $(cat "$work/log")"
[ -e "$file" ] && fail "a light file was made without the Light step"
piece_light >/dev/null && fail "the piece holds a light file that was never made"

# the step is not empty any more, opens on the project's own file and makes it
"$editor" "$work/own" --window 1280x800 --frames 8 --steps print-step,ui-click:step_Light,light-print >"$work/log" 2>&1 || fail "open the Light step: $(cat "$work/log")"
grep -q 'Light (empty)' "$work/log" && fail "the Light step is still empty: $(grep '^step ' "$work/log")"
grep -q "^light: OWN1 nodes [0-9]* time B" "$work/log" || fail "the panel is not on the project's own file: $(cat "$work/log")"
[ -f "$file" ] || fail "no default light file was made"
[ "$(sed -n '2p' "$file")" = "# tunnel looks: percent of the open road (light_tunnel_scale.py)" ] || fail "a new light file has no scale mark: $(cat "$file")"
[ "$(sed -n '3p' "$file")" = "track OWN1" ] || fail "the default file is not OWN1's: $(cat "$file")"
grep -Eq '^(tunnel|snow|  )' "$file" && fail "the default file is not neutral: $(cat "$file")"

# a tunnel added, its lamps set, saved: the project's file has them, and Build puts the same bytes in the piece
"$editor" "$work/own" --window 1280x800 --frames 8 --steps ui-click:step_Light,ui-click:tab_tunnels,ui-click:add_tunnel,tunnel-lamps:0,200,title,save,title >"$work/log" 2>&1 || fail "set a tunnel lamp: $(cat "$work/log")"
grep -q '^tunnel [0-9]' "$file" || fail "no tunnel in the saved file: $(cat "$file")"
grep -q 'lamps 200' "$file" || fail "no lamp strength in the saved file: $(cat "$file")"
"$editor" "$work/own" --frames 4 --build >"$work/log" 2>&1 || fail "build with a light file: $(cat "$work/log")"
piece_light >"$work/in_piece.txt" || fail "the piece holds no light file"
cmp -s "$work/in_piece.txt" "$file" || fail "the piece's light file is not the project's: $(cat "$work/in_piece.txt")"

# a light file the road no longer fits (a node past its end) stops the build and says so
printf 'tunnel 9000 9005\n' >> "$file.new"; { head -3 "$file"; cat "$file.new"; tail -n +4 "$file"; } > "$work/long.txt"; rm "$file.new"; cp "$work/long.txt" "$file"
"$editor" "$work/own" --frames 4 --build >"$work/log" 2>&1 && fail "a light file past the road's end was built"
grep -q 'OWN1.txt' "$work/log" || fail "the refusal does not name the light file: $(cat "$work/log")"

[ "$failures" -eq 0 ] && echo "editor_trace_light: ok"
exit "$((failures > 0))"
