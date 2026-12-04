#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# age on a macOS or Windows runner, which have no package of it from the system: one release's archive, taken only when its sha256 is the one written here (reviewed like code), and its
# "age" program left in DEST. It runs in the step list of the action that holds the key, so no third-party action or install tool comes between. URL and SHA256 are for the test.
# usage: install_age.sh DEST [URL SHA256]   (a URL ending .zip is read as a Windows release: age.exe)
set -eu
die() { echo "cd-data: $*" >&2; exit 1; }
dest=${1:?usage: install_age.sh DEST [URL SHA256]}
if python3 -I -c 'import sys' >/dev/null 2>&1; then PY=python3; else PY=python; fi   # a Windows runner's Python may be called python only (or have a python3 that is a stub)
py() { "$PY" -I "$@"; }
if [ $# -ge 3 ]; then
  url=$2 sha=$3
else
  base=https://github.com/FiloSottile/age/releases/download/v1.3.2
  case $(uname -s) in
    MINGW* | MSYS* | CYGWIN*)
      case $(uname -m) in
        x86_64) url=$base/age-v1.3.2-windows-amd64.zip sha=f48d8f8f9ebe903ab5027ed067652f2cc1db94bc206976430133b905dcd8e8c7 ;;
        *) die "no pinned age for the processor $(uname -m)" ;;
      esac ;;
    *)
      case $(uname -m) in
        arm64) arch=arm64 sha=e2020b073c44f692685a24d6abc378817eb81ffaaf49fd0531ef8565f767f2f5 ;;
        x86_64) arch=amd64 sha=1d1e4bc66e1427edad7739ae7616157de0e79db8b6d2a1497d7d9925fb06a539 ;;
        *) die "no pinned age for the processor $(uname -m)" ;;
      esac
      url=$base/age-v1.3.2-darwin-$arch.tar.gz ;;
  esac
fi
mkdir -p "$dest"
case $url in
  *.zip) archive=age.zip ;;
  *) archive=age.tar.gz ;;
esac
curl -fsSL --retry 3 --max-time 120 -o "$dest/$archive" "$url" || die "could not download age"
sum=$(py -c 'import hashlib, sys; print(hashlib.sha256(open(sys.argv[1], "rb").read()).hexdigest())' "$dest/$archive")
[ "$sum" = "$sha" ] || die "the age archive is not the pinned one (sha256 $sum)"
if [ "$archive" = age.zip ]; then   # a Windows runner has no unzip in its Git Bash: Python reads the archive; the program is age.exe
  py -c 'import sys, zipfile
with zipfile.ZipFile(sys.argv[1]) as z, open(sys.argv[2], "wb") as out:
    out.write(z.read("age/age.exe"))' "$dest/$archive" "$dest/age.exe" || die "the age archive holds no age/age.exe"
else
  tar -xzf "$dest/$archive" -C "$dest" age/age || die "the age archive holds no age/age"
  mv "$dest/age/age" "$dest/age.bin"
  rmdir "$dest/age"
  mv "$dest/age.bin" "$dest/age"
fi
echo "cd-data: age installed"
