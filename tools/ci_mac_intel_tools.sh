#!/bin/sh
# CI, macos-15-intel only: the tools of the test jobs without Homebrew's source builds.
# Homebrew builds no bottles for Intel on this image any more ("Homebrew no longer builds bottles for this
# configuration"): `brew install ccache coreutils librsvg` compiled 44 formulae (cmake, llvm, rust...) and hit the
# 30 minute limit of the step. So: ccache from its own release (universal binary, pinned by hash), a `timeout` shim
# (the tests call: timeout [-k N] DURATION command...), SDL3 built from the pinned commit (what Build Test does for the
# release; `brew install sdl3` builds from source too, and its configure failed in Nightly 48740007520), no
# rsvg-convert (the logo and icon tests report Skipped without it; Apple Silicon runs them). cmake and ninja are on the image.
# Usage: sh tools/ci_mac_intel_tools.sh   (puts $RUNNER_TEMP/bin on $GITHUB_PATH, SDL3 on CMAKE_PREFIX_PATH in $GITHUB_ENV)
set -eu

bin="${RUNNER_TEMP:?}/bin"
mkdir -p "$bin"

command -v ninja >/dev/null && command -v cmake >/dev/null || { echo "ci_mac_intel_tools: cmake and ninja are expected on the image" >&2; exit 1; }

# SDL3 at the pinned commit (the same pin as the release build), for this architecture only
here=$(cd "$(dirname "$0")" && pwd)
SDL_COMMIT=$(sed -n 's/^  SDL_COMMIT: \([0-9a-f]\{40\}\).*/\1/p' "$here/../.github/workflows/release.yml")
[ -n "$SDL_COMMIT" ] || { echo "ci_mac_intel_tools: no SDL_COMMIT in release.yml" >&2; exit 1; }
export SDL_COMMIT
sh "$here/fetch_pinned.sh" sdl "$RUNNER_TEMP/sdl-pack" "$RUNNER_TEMP/SDL"
cmake -S "$RUNNER_TEMP/SDL" -B "$RUNNER_TEMP/SDL/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES=x86_64 -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF \
    -DCMAKE_INSTALL_PREFIX="$RUNNER_TEMP/sdl3" > "$RUNNER_TEMP/sdl-build.log" 2>&1 || { tail -40 "$RUNNER_TEMP/sdl-build.log"; exit 1; }
cmake --build "$RUNNER_TEMP/SDL/build" >> "$RUNNER_TEMP/sdl-build.log" 2>&1 || { tail -40 "$RUNNER_TEMP/sdl-build.log"; exit 1; }
cmake --install "$RUNNER_TEMP/SDL/build" >> "$RUNNER_TEMP/sdl-build.log" 2>&1 || { tail -40 "$RUNNER_TEMP/sdl-build.log"; exit 1; }
echo "CMAKE_PREFIX_PATH=$RUNNER_TEMP/sdl3" >> "${GITHUB_ENV:?}"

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
