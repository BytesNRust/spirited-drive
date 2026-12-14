#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Makes the DMG of a folder:  tools/make_dmg.sh VOLNAME SRCFOLDER DMG
# hdiutil create fails now and then on a busy CI Mac ("Resource busy"), so it is tried 3 times, DMG_RETRY_WAIT seconds apart (20), and it
# is not run -quiet: what it says of a failure is the only trace of it in the log.
set -eu
[ $# = 3 ] || { echo "usage: $0 VOLNAME SRCFOLDER DMG" >&2; exit 2; }
for try in 1 2 3; do
    rm -f "$3"   # a failed try may leave a partial image, which the next one would refuse
    hdiutil create -volname "$1" -srcfolder "$2" -format UDZO -fs HFS+ "$3" && exit 0
    [ "$try" = 3 ] || { echo "hdiutil create failed (try $try of 3), again in ${DMG_RETRY_WAIT:-20} s" >&2; sleep "${DMG_RETRY_WAIT:-20}"; }
done
exit 1
