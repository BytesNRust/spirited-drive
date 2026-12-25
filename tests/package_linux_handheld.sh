#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/package_linux_handheld.sh, the 64-bit ARM test zip for a Raspberry Pi or a handheld: stand-in program and made-up uname, readelf and strip (no Linux
# here). The unpacked start script is run: it hands the player's gamedata and its own user folder to the program.
#   tests/package_linux_handheld.sh SRC_DIR
set -eu
SRC=$1
command -v cmake >/dev/null && command -v unzip >/dev/null && command -v git >/dev/null || { echo "skip: no cmake, unzip or git"; exit 77; }
git -C "$SRC" rev-parse --is-inside-work-tree >/dev/null 2>&1 || { echo "skip: not a git checkout"; exit 77; }
T=$(mktemp -d "${TMPDIR:-/tmp}/handheld-XXXXXX")
trap 'rm -rf "${T:?}"' EXIT

mkdir -p "$T/build/generated" "$T/bin"
echo 'const char tnfs_version[] = "9.8.7-dev+abc";' > "$T/build/generated/tnfs_version.c"
# the stand-in program writes what it was started with
cat > "$T/build/tnfs" <<'EOF'
#!/bin/sh
echo "handheld=${TNFS_HANDHELD:-} frame_stats=${TNFS_FRAME_STATS:-} args=$*"
EOF
chmod +x "$T/build/tnfs"
echo licence > "$T/SDL-LICENSE.txt"
printf '#!/bin/sh\ncase ${1:-} in -m) echo aarch64 ;; *) echo Linux ;; esac\n' > "$T/bin/uname"
# readelf -V names the glibc versions the program needs ($NEEDS, the newest last)
printf '#!/bin/sh\n[ "$1" != -V ] || printf "Name: GLIBC_2.17\\nName: GLIBC_%%s\\n" "${NEEDS:-2.27}"\n' > "$T/bin/readelf"
printf '#!/bin/sh\nexit 0\n' > "$T/bin/strip"
chmod +x "$T/bin/uname" "$T/bin/readelf" "$T/bin/strip"

PATH="$T/bin:$PATH" SDL_LICENSE="$T/SDL-LICENSE.txt" "$SRC/tools/package_linux_handheld.sh" "$T/build" "$T/out" >/dev/null
ZIP="$T/out/Spirited-Drive-9.8.7-dev+abc-linux-aarch64-handheld-test.zip"
[ -f "$ZIP" ] || { echo "no zip" >&2; exit 1; }
mkdir "$T/unpacked" && (cd "$T/unpacked" && unzip -q "$ZIP")
S="$T/unpacked/Spirited Drive.sh"
D="$T/unpacked/spiriteddrive"
[ -x "$S" ] || { echo "the start script is missing or not executable" >&2; exit 1; }
[ -x "$D/tnfs" ] || { echo "the program is missing or not executable" >&2; exit 1; }
for f in README.txt gamedata/README.txt licenses/LICENSE licenses/NOTICE.md licenses/third-party/SDL3/LICENSE.txt data/icon/spirited_256.png; do
    [ -f "$D/$f" ] || { echo "missing: $f" >&2; exit 1; }
done
[ -z "$(find "$T/unpacked" -type l)" ] || { echo "the zip has symbolic links" >&2; exit 1; }

grep -q 'glibc 2.27 or newer' "$D/README.txt" || { echo "the README does not name the glibc the program needs" >&2; exit 1; }
# a program that needs more than the handhelds' glibc (2.30) is refused
if NEEDS=2.34 PATH="$T/bin:$PATH" SDL_LICENSE="$T/SDL-LICENSE.txt" "$SRC/tools/package_linux_handheld.sh" "$T/build" "$T/refused" >/dev/null 2>&1; then
    echo "it packed a program that needs glibc 2.34" >&2; exit 1
fi

# without the player's files: it says so, and does not start the program
if sh "$S" >/dev/null 2>&1; then echo "it started with an empty gamedata" >&2; exit 1; fi
grep -q gamedata "$D/log.txt" || { echo "the log does not say what is missing" >&2; exit 1; }
# with them
mkdir "$D/gamedata/SIMDATA"
(cd / && sh "$S" --verbose)
grep -q "handheld=1 frame_stats=1 args=--data gamedata --user $(cd "$D" && pwd -P)/user --verbose" "$D/log.txt" || { cat "$D/log.txt" >&2; exit 1; }

W="$SRC/.github/workflows/build-test.yml"
grep -q 'tools/build_linux_old.sh' "$W" || { echo "Build Test does not build the program on the old system" >&2; exit 1; }
grep -q 'tools/package_linux_handheld.sh build/old dist' "$W" || { echo "Build Test does not run the script" >&2; exit 1; }
grep -q 'dist/\*-handheld-test.zip' "$W" || { echo "Build Test uploads no handheld zip" >&2; exit 1; }
echo ok
