#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Spirited Drive Manager, headless: it opens on Play, which says what to do, each row of the sidebar opens its page, and Settings shows the player folder (--user, as in the game;
# its button opens it) and the game's program: --game, else the tnfs beside the Manager.
# It is drawn in the game's reds, not Dear ImGui's blue.
# usage: manager_pages.sh <tnfs-launcher> <repo>
set -eu
manager=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/tnfs_manager.XXXXXX")
trap 'rm -rf "${work:?}"' EXIT
export SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy

fail() { echo "FAIL: $1" >&2; cat "$work/out" >&2; exit 1; }
has() { grep -qxF "$1" "$work/out" || fail "no line '$1'"; }

mkdir "$work/player" "$work/beside"
: > "$work/a game"
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 \
    --click page_editions --click page_installed --click page_settings --click page_play > "$work/out" 2>&1 || fail "the Manager did not run"
pages=$(sed -n 's/^page: //p' "$work/out" | tr '\n' ' ')
[ "$pages" = "Play Editions Mods Settings Play " ] || fail "the pages were: $pages"
has "player folder: $work/player"
# the brand's two fonts are in: a font that did not load would say MISSING (and the Manager would not open)
has "font: body 15 title 24 scale 1.00 nav keyboard+gamepad"   # and a pad is read for the focus
has "game: $work/a game"

# the window the player sees: the game's red on it, no blue
"$manager" --data "$work" --user "$work/player" --frames 3 --shot "$work/play.png" > "$work/out" 2>&1 || fail "the Manager did not take a picture"
python3 -I - "$2/tools" "$work/play.png" >> "$work/out" 2>&1 <<'EOF' || fail "the window is not drawn in the game's reds"
import sys
sys.path.insert(0, sys.argv[1])
from rgb_image import Image
pic = Image.open(sys.argv[2])
w, h = pic.size
pixels = [pic.getpixel((x, y)) for y in range(h) for x in range(w)]
red = sum(1 for r, g, b in pixels if r > 80 and r > 2 * g and r > 2 * b)
blue = sum(1 for r, g, b in pixels if b > 80 and b > r + 40)
print("red pixels %d, blue pixels %d" % (red, blue))
sys.exit(0 if red > 500 and blue == 0 else 1)
EOF

# the first page tells a new player what to do
"$manager" --data "$work" --user "$work/player" --frames 3 --click play_hint > "$work/out" 2>&1 || fail "the Play page does not say what to do"
grep -q '^play hint: To add cars or tracks, install them on Mods, then' "$work/out" || fail "the Play page names the Installed tab, not Mods: $(grep '^play hint' "$work/out")"

# the Mods page says where mods are used
"$manager" --data "$work" --user "$work/player" --frames 3 --click page_installed > "$work/out" 2>&1 || fail "the Manager did not run"
has "mods note: Mods are used in Restomod's editions; Stock and Restored load none."
"$manager" --data "$work" --user "$work/player" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
! grep -q '^mods note:' "$work/out" || fail "the Mods note is on another page"

# the first page has a plain line to the project's Discussions; a scripted run says the address instead of opening the browser, and sends nothing
"$manager" --data "$work" --user "$work/player" --frames 3 --click feedback_link > "$work/out" 2>&1 || fail "the Play page has no feedback link"
has "open page: https://github.com/BytesNRust/spirited-drive/discussions"

# beside the game's name, the Play page asks for a star: the button shows the project's page in the browser; a scripted run says the address
"$manager" --data "$work" --user "$work/player" --frames 3 --click star_link > "$work/out" 2>&1 || fail "the Play page has no star button"
has "open page: https://github.com/BytesNRust/spirited-drive"
if "$manager" --data "$work" --user "$work/player" --frames 3 --click page_settings --click star_link > "$work/out" 2>&1; then fail "the star button belongs to the Play page"; fi

# the Play page opens with the game's icon, its name and version; the radio opens on Restored when no mode was used yet (the advice of the website)
"$manager" --data "$work" --user "$work/player" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^play header: Spirited Drive .*|icon=yes$' "$work/out" || fail "the Play page has no header with the icon"
has "showcase: Original paint, new bearings.|The same game on a modern screen: widescreen and smooth motion up to 144 fps.|Nothing else is changed. Loads no mods. Start here if unsure."
# each mode says its tag line (A), one sentence (B) and the fine print (C): one wording
"$manager" --data "$work" --user "$work/player" --frames 3 --click mode_stock > "$work/out" 2>&1 || fail "the Manager did not run"
has "showcase: Factory spec, recalls done.|The 1996 game as it shipped: 4:3, original menus, only its bugs fixed.|Nothing else is changed. Loads no mods."
"$manager" --data "$work" --user "$work/player" --frames 3 --click mode_restomod > "$work/out" 2>&1 || fail "the Manager did not run"
has "showcase: Original block, modern running gear.|Everything in Restored, plus weather, four times of day, night lighting, shining cars, a 360 degree camera and the lost moon track.|Takes editions. Still being tuned: expect odd reflections and tunnels (always in the workshop). 8-bit colour."
# no picture yet: the game's logo in a frame with one grey line saying why; no title and no tag line inside the frame
has "placeholder: No picture yet|logo=yes"
"$manager" --data "$work" --user "$work/player" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^play header:' "$work/out" && [ "$(grep -c '^play header:' "$work/out")" = 1 ] || fail "the header belongs to the Play page"

# Play is the big button at the right of the top bar, with a margin to the window's edge (the window is 960 wide)
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
line=$(sed -n 's/^play button: //p' "$work/out" | head -1)
[ -n "$line" ] || fail "the Play button was not drawn"
python3 -I - "$line" <<'EOF2' || fail "the Play button is not big and at the right with a margin: $line"
import sys
x, y, w, h = (float(v) for v in sys.argv[1].split("|"))
sys.exit(0 if x + w <= 960 - 12 and x + w >= 960 - 60 and w >= 100 and h >= 36 and y < 40 else 1)
EOF2

# Settings says the state of the game: found with the version, missing, or not found
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^settings: Game found\. Version [0-9]' "$work/out" || fail "Settings does not say the game was found: $(grep '^settings' "$work/out")"
"$manager" --data "$work" --user "$work/player" --game "$work/no such game" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^settings: That file is missing' "$work/out" || fail "Settings does not say the file is missing: $(grep '^settings' "$work/out")"
# the line about the edition played is a fact
mkdir -p "$work/player/editions"
printf 'name=Alpha\ncars=viper\ntracks=alpine\n' > "$work/player/editions/alpha.ini"
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 --click mode_restomod > "$work/out" 2>&1 || fail "the Manager did not run"
has "edition line: The game's own cars and tracks."
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 --click mode_restomod --click edition --click edition_alpha > "$work/out" 2>&1 || fail "the Manager did not run"
has "edition line: Alpha: your own cars and tracks."

# the mode used last opens the next time
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 --click mode_stock --click play > "$work/out" 2>&1 || true
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q "^showcase: Factory spec, recalls done\." "$work/out" || fail "the mode used last did not open"

# Settings opens the player folder; a scripted run says which instead of opening the system's file manager
"$manager" --data "$work" --user "$work/player" --game "$work/a game" --frames 3 --click page_settings --click open_folder > "$work/out" 2>&1 || fail "the Manager did not run"
has "open folder: $work/player"

# no --game: the program beside the Manager
cp "$manager" "$work/beside/tnfs-launcher"
: > "$work/beside/tnfs"
"$work/beside/tnfs-launcher" --data "$work" --user "$work/player" --frames 3 --click page_settings > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game: .*/beside/tnfs$' "$work/out" || fail "the game beside the Manager was not found"

# as the Windows package names them: the game beside the Manager is "Spirited Drive.exe"
: > "$work/beside/Spirited Drive.exe"
"$work/beside/tnfs-launcher" --data "$work" --user "$work/player" --frames 3 > "$work/out" 2>&1 || fail "the Manager did not run"
grep -q '^game: .*/beside/Spirited Drive\.exe$' "$work/out" || fail "the packaged game beside the Manager was not found"

# a click on a widget that is not there fails the run
if "$manager" --data "$work" --user "$work/player" --frames 3 --click page_nowhere > "$work/out" 2>&1; then fail "a click on nothing passed"; fi
echo "ok"
