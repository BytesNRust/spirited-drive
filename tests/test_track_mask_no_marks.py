#!/usr/bin/env python3
"""Coastal 1's road textures slot_04 (and slot_24) have no reflective texel: the owner's corrected PSDs have none, and a PNG of data/track_masks that kept
the old draft's 7 marks made bright artifacts on the shoulder at night. A mask that is not there is not reflective, so a missing file passes.
Skipped (exit 77) when Pillow is not installed."""
import os
import sys

try:
    from PIL import Image
except ImportError as error:
    print("test_track_mask_no_marks: skipped (%s)" % error)
    sys.exit(77)

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "track_masks")
NONE = {"CL1": ("slot_01", "slot_04", "slot_10", "slot_24")}   # the textures whose mask must have no reflective texel
failures = 0
for track, names in NONE.items():
    for name in names:
        path = os.path.join(root, track, name + ".png")
        if not os.path.exists(path):
            continue
        image = Image.open(path).convert("RGBA")
        lit = sum(1 for r, g, b, a in image.getdata() if a >= 128 and r >= 128 and not (g >= 128 and b < 128))   # the game's rule (docs/modding.md): yellow is a lamp
        if lit:
            failures += 1
            print("FAIL: %s/%s.png has %d reflective texels, the PSD has none" % (track, name, lit))
if failures:
    sys.exit(1)
print("ok: Coastal 1 slot_04 and slot_24 have no reflective texel")
