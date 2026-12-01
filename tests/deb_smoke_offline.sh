#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/deb_smoke.sh when the distribution's package mirror cannot be reached: the image's check is not run, it is said loudly and the script passes; any other
# failure still fails. docker, apt-get and dpkg-deb are made up (no network, no container).
# usage: deb_smoke_offline.sh REPO
set -u
repo=${1:?usage: deb_smoke_offline.sh REPO}
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
failures=0
fail() { echo "FAIL: $*"; failures=$((failures + 1)); }
mkdir "$work/bin"
: > "$work/x.deb"
# docker run --rm -v FILE:/new.deb:ro IMAGE sh -euc SCRIPT: the script runs here, with the made-up tools
cat > "$work/bin/docker" <<'SH'
#!/bin/sh
while [ $# -gt 0 ] && [ "$1" != sh ]; do shift; done
exec "$@"
SH
cat > "$work/bin/apt-get" <<'SH'
#!/bin/sh
case "$1" in
update) [ -z "${FAKE_UPDATE:-}" ] || { echo "$FAKE_UPDATE"; exit 100; } ;;
install) echo "${FAKE_INSTALL:-E: some other trouble}"; exit 100 ;;
esac
exit 0
SH
printf '#!/bin/sh\n[ "$1" != -R ] || { mkdir -p "$3/DEBIAN"; echo "Version: 1" > "$3/DEBIAN/control"; }\nexit 0\n' > "$work/bin/dpkg-deb"
printf '#!/bin/sh\nexit 0\n' > "$work/bin/cp"
printf '#!/bin/sh\nexit 0\n' > "$work/bin/sed"
chmod +x "$work/bin"/*
smoke() {   # smoke ENV...: status in $rc, output in $out
    out=$(env PATH="$work/bin:$PATH" "$@" sh "$repo/tools/deb_smoke.sh" "$work/x.deb" one:1 two:2 2>&1)
    rc=$?
}
smoke "FAKE_UPDATE=Err:1 http://archive.ubuntu.com/ubuntu jammy InRelease Could not connect to archive.ubuntu.com:80"
[ $rc -eq 0 ] || fail "an unreachable mirror blocks (status $rc): $out"
[ "$(printf '%s\n' "$out" | grep -c '::warning::.*NOT CHECKED')" -ge 2 ] || fail "not said for each image: $out"
printf '%s\n' "$out" | tail -1 | grep -q 'NOT CHECKED on: one:1 two:2' || fail "the last line does not say what was not checked: $out"
printf '%s\n' "$out" | grep -qx 'deb_smoke: ok' && fail "says ok though nothing was checked: $out"
smoke "FAKE_INSTALL=E: Failed to fetch http://deb.debian.org/x.deb  Temporary failure resolving 'deb.debian.org'"
[ $rc -eq 0 ] || fail "a mirror lost during the install blocks (status $rc): $out"
printf '%s\n' "$out" | grep -q '::warning::.*NOT CHECKED' || fail "the lost mirror is not said: $out"
smoke "FAKE_UPDATE=E: The repository is not signed."
[ $rc -ne 0 ] || fail "another failure of apt-get update passed: $out"
smoke "FAKE_INSTALL=E: Unmet dependencies."
[ $rc -ne 0 ] || fail "a package that does not install passed: $out"

[ "$failures" -eq 0 ] && echo "deb_smoke_offline: ok"
exit "$failures"
