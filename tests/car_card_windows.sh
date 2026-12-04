#!/bin/sh
# tests/car_card.sh on a Windows shell (uname says MINGW64_NT-10.0): a made-up tnfs-studio behaves as the Windows one does (car new writes a card, car card refuses the game's
# pictures and says --generic, --generic writes the plain card, validate passes), and the test tries only that half and says it skipped the rest. No game, no CD data.
# usage: car_card_windows.sh REPO
set -u
repo=${1:?usage: car_card_windows.sh REPO}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
fail() { echo "FAIL: $*"; exit 1; }
mkdir -p "$work/shim" "$work/orig/SIMDATA/CARFAMS" "$work/port"
: > "$work/orig/SIMDATA/CARFAMS/DVIPER.CFM"
printf '#!/bin/sh\necho MINGW64_NT-10.0\n' > "$work/shim/uname"
cat > "$work/studio" <<'SH'
#!/bin/sh
# car new --out DIR ...; car card DIR [--generic [--force]] [--tnfs T]; validate DIR
case $1 in
    car)
        case $2 in
            new) while [ $# -gt 0 ]; do [ "$1" = --out ] && out=$2; shift; done; mkdir -p "$out"; echo plain > "$out/card.png" ;;
            card) dir=$3; for a in "$@"; do [ "$a" = --generic ] && exit 0; done
                  echo "the card's pictures from the game are not available on Windows: use --generic" >&2; exit 1 ;;
        esac ;;
    validate) echo "no findings" ;;
esac
SH
printf '#!/bin/sh\nexit 1\n' > "$work/tnfs"
chmod +x "$work/shim/uname" "$work/studio" "$work/tnfs"
out=$(PATH="$work/shim:$PATH" sh "$repo/tests/car_card.sh" "$work/tnfs" "$work/studio" "$work/orig" "$work/port" 2>&1) || fail "car_card on a Windows shell: $out"
case $out in *"SKIPPED-PART: car_card: "*) ;; *) fail "no SKIPPED-PART line: $out" ;; esac
case $out in *"car_card: ok (Windows: --generic only)"*) ;; *) fail "not the Windows ending: $out" ;; esac
# a Windows studio that took pictures from the game would be a surprise worth a failure
printf '#!/bin/sh\ncase $1$2 in carcard) exit 0 ;; carnew) while [ $# -gt 0 ]; do [ "$1" = --out ] && out=$2; shift; done; mkdir -p "$out"; echo plain > "$out/card.png" ;; esac\n' > "$work/studio2"
chmod +x "$work/studio2"
if out=$(PATH="$work/shim:$PATH" sh "$repo/tests/car_card.sh" "$work/tnfs" "$work/studio2" "$work/orig" "$work/port" 2>&1); then fail "a studio that takes game pictures on Windows passed: $out"; fi
echo "car_card_windows: ok"
