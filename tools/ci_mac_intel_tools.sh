#!/bin/sh
# CI, macos-15-intel only: the tools of the test jobs without Homebrew's source builds.
# Homebrew builds no bottles for Intel on this image any more ("Homebrew no longer builds bottles for this
# configuration"): `brew install ccache coreutils librsvg` compiled 44 formulae (cmake, llvm, rust...) and hit the
# 30 minute limit of the step. So: ccache from its own release (universal binary, pinned by hash), a `timeout` shim
# (the tests call: timeout [-k N] DURATION command...), sdl3 alone (cmake and pkgconf are on the image), no
# rsvg-convert (the logo and icon tests report Skipped without it; Apple Silicon runs them).
# Usage: sh tools/ci_mac_intel_tools.sh   (puts $RUNNER_TEMP/bin on $GITHUB_PATH)
set -eu

bin="${RUNNER_TEMP:?}/bin"
mkdir -p "$bin"

HOMEBREW_NO_AUTO_UPDATE=1 HOMEBREW_NO_INSTALL_UPGRADE=1 brew install --quiet --ignore-dependencies ninja sdl3

ccache_ver=4.14.4
ccache_sha=de1429cbcd37d761c5b01153aa99f6f7df7b9a6796d0bd6661bea72782954c72
curl -fsSL -o "$RUNNER_TEMP/ccache.tgz" "https://github.com/ccache/ccache/releases/download/v${ccache_ver}/ccache-${ccache_ver}-darwin.tar.gz"
echo "${ccache_sha}  $RUNNER_TEMP/ccache.tgz" | shasum -a 256 -c -
tar -xzf "$RUNNER_TEMP/ccache.tgz" -C "$RUNNER_TEMP"
cp "$RUNNER_TEMP/ccache-${ccache_ver}-darwin/ccache" "$bin/ccache"

cat > "$bin/timeout" <<'EOF'
#!/usr/bin/env python3
# timeout [-k KILL_AFTER] DURATION command [args...]: SIGTERM at DURATION, SIGKILL KILL_AFTER later, exit 124 on a timeout
import os, signal, subprocess, sys
a = sys.argv[1:]
kill_after = 0.0
while a and a[0].startswith("-"):
    if a[0] == "-k":
        kill_after = float(a[1].rstrip("smh")); a = a[2:]
    else:
        a = a[1:]
dur = float(a[0].rstrip("smh")) * (3600 if a[0].endswith("h") else 60 if a[0].endswith("m") else 1)
p = subprocess.Popen(a[1:], start_new_session=True)
def forward(signum, frame):   # kill $pid on the shim must reach the command: pass the signal to its group, then wait
    try:
        os.killpg(p.pid, signum)
    except ProcessLookupError:
        pass
for s in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP, signal.SIGQUIT):
    signal.signal(s, forward)
def code(rc):   # a child killed by signal N exits 128+N, as in a shell
    return 128 - rc if rc < 0 else rc
try:
    sys.exit(code(p.wait(timeout=dur)))
except subprocess.TimeoutExpired:
    os.killpg(p.pid, signal.SIGTERM)
    try:
        p.wait(timeout=kill_after or 1)
    except subprocess.TimeoutExpired:
        os.killpg(p.pid, signal.SIGKILL)
        p.wait()
    sys.exit(124)
EOF
chmod +x "$bin/timeout"

echo "$bin" >> "${GITHUB_PATH:?}"
