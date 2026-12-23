#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Runs INSIDE an ubuntu:18.04 ARM container (Build Test's handheld zip): the game built against glibc 2.27, because handhelds' Linux (ArkOS) has 2.30
# and the runner's own build needs 2.35. The game alone (no Manager, no Studio): C only.
#   docker run --rm -v REPO:/src -v SDL_SOURCES:/sdl:ro ubuntu:18.04 /src/tools/build_linux_old.sh
# Leaves /src/build/old (tnfs and generated/tnfs_version.c).
set -eu

export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq gcc-8 git ninja-build pkg-config curl ca-certificates python3 libasound2-dev libpulse-dev libx11-dev libxext-dev libxrandr-dev \
    libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev libxkbcommon-dev libdrm-dev libgbm-dev libegl1-mesa-dev libgles2-mesa-dev \
    libdbus-1-dev libudev-dev >/dev/null

# the project needs a newer CMake than the system's: Kitware's own build (glibc 2.17), at a pinned version and checksum
curl -fsSL --retry 5 --retry-all-errors -o /tmp/cmake.tar.gz https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-linux-aarch64.tar.gz
echo "b4cc788d63112b2749b40627e719eb5d3b8ed8f00c36d77189f4019cfe64bc9e  /tmp/cmake.tar.gz" | sha256sum -c - >/dev/null
mkdir /tmp/cmake && tar -xzf /tmp/cmake.tar.gz -C /tmp/cmake --strip-components=1
PATH=/tmp/cmake/bin:$PATH
export CC=gcc-8

cmake -S /sdl -B /tmp/sdl-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DCMAKE_INSTALL_PREFIX=/tmp/sdl3
cmake --build /tmp/sdl-build
cmake --install /tmp/sdl-build >/dev/null
for driver in VIDEO_DRIVER_KMSDRM VIDEO_DRIVER_X11 AUDIO_DRIVER_ALSA AUDIO_DRIVER_PULSEAUDIO; do
    grep -rqE "^#define SDL_$driver 1" /tmp/sdl-build || { echo "SDL was built without $driver" >&2; exit 1; }
done

git config --global --add safe.directory /src   # the checkout belongs to the runner's user
cmake -S /src -B /src/build/old -G Ninja -DCMAKE_BUILD_TYPE=Release -DTNFS_RELEASE=ON -DTNFS_EDITOR=OFF -DTNFS_LAUNCHER=OFF -DCMAKE_PREFIX_PATH=/tmp/sdl3
cmake --build /src/build/old --target tnfs > /tmp/build.log 2>&1 || { cat /tmp/build.log; exit 1; }
if grep 'warning:' /tmp/build.log | sort -u | grep .; then
    echo "the build has compiler warnings" >&2
    exit 1
fi
