#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The copy of the workspace that the Gate's editor_real_workspace tests read: the three folders they open (cars/ansx, cars/ldiabl, tracks/AL1) out of BACKUP, as a tar.zst
# encrypted with age for RECIPIENT, the PUBLIC key the CD data is encrypted for (the private one is never needed here). The archive keeps the files' times and no owner's name.
# It writes OUT/workspace-<hash>.tar.zst.age and prints, last, the line for .github/actions/cd-data/blob-workspace.txt. The asset is then uploaded by hand to the data repository's
# release (gh release upload cd-data FILE -R BytesNRust/spirited-drive-data). Nothing is uploaded here; nothing in clear is left behind.
# usage: pack_workspace.sh BACKUP RECIPIENT OUT        (OUT outside any repository; needs age, zstd, python3)
set -eu
die() { echo "pack_workspace: $*" >&2; exit 1; }
usage="usage: pack_workspace.sh BACKUP RECIPIENT OUT"
backup=${1:?$usage}
recipient=${2:?$usage}
out=${3:?$usage}
case $recipient in age1*[!a-z0-9]*) die "the recipient is not an age public key (age1...)" ;; age1?*) ;; *) die "the recipient is not an age public key (age1...)" ;; esac
for d in cars/ansx cars/ldiabl tracks/AL1; do
    [ -d "$backup/$d" ] || die "no $d in $backup"
    [ -z "$(find "$backup/$d" -type l)" ] || die "$d holds a symbolic link"
done
for c in age zstd python3; do command -v "$c" >/dev/null || die "no $c"; done
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "${tmp:?}"' EXIT
python3 -I - "$backup" "$tmp/ws.tar" <<'PY'
import sys, tarfile

def clean(m):
    if m.name.rsplit("/", 1)[-1] == ".DS_Store":
        return None
    m.uid = m.gid = 0
    m.uname = m.gname = ""
    return m

with tarfile.open(sys.argv[2], "w", format=tarfile.PAX_FORMAT) as tar:
    for folder in ("cars/ansx", "cars/ldiabl", "tracks/AL1"):
        tar.add(sys.argv[1] + "/" + folder, arcname="workspace/" + folder, filter=clean)
PY
zstd -q -19 "$tmp/ws.tar" -o "$tmp/ws.tar.zst"
sum=$(python3 -I -c 'import hashlib, sys; print(hashlib.sha256(open(sys.argv[1], "rb").read()).hexdigest())' "$tmp/ws.tar.zst")
asset=workspace-$(printf '%s' "$sum" | cut -c1-8).tar.zst.age
[ ! -e "$out/$asset" ] || die "$out/$asset exists already"
age -r "$recipient" -o "$out/$asset" "$tmp/ws.tar.zst"
echo "pack_workspace: $out/$asset; the line for blob-workspace.txt:"
echo "$asset $sum"
