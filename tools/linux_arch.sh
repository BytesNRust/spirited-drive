# SPDX-License-Identifier: GPL-3.0-or-later
# Sourced by tools/package_appimage.sh and tools/package_deb.sh. The program is built on the machine that packs it, so the machine's architecture is
# the package's: ARCH_NAME (x86_64 | aarch64), DEB_ARCH (dpkg's name for it) and COMPUTER (what the README beside the downloads asks for).
ARCH_NAME=$(uname -m)
case $ARCH_NAME in
x86_64) DEB_ARCH=amd64 COMPUTER="64-bit PC" ;;
aarch64) DEB_ARCH=arm64 COMPUTER="64-bit ARM computer (a Raspberry Pi with a 64-bit system, for example)" ;;
*) echo "no package for $ARCH_NAME" >&2; exit 1 ;;
esac
