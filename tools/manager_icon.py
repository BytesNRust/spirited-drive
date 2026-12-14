#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The icon of Spirited Drive Manager: the game's red icon with MANAGER on a dark band across the top, as Studio's is made.

    tools/manager_icon.py [--out launcher/icon]

From 64 px up the pictures are the band version of the 1024 px artwork, scaled down. At 48 px and below the label cannot
be read, so there the game's own small pictures are used. Writes manager_<size>.png for 16 to 1024 px, manager.ico
(Windows) and manager.icns (macOS, through iconutil). Needs Pillow, Arial Black and iconutil (macOS). The same input
always gives the same files.
"""
import argparse
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

import studio_icon as base

BAND = (110, 14, 20)    # darker shade of the icon's red, behind the label
RULE = (232, 64, 64)    # the line under the band
ICO_SIZES = (16, 32, 48, 64, 128, 256)


def label_band(art):
    """MANAGER on a band across the top of the 1024 px artwork, clipped to the icon's own shape."""
    size = art.width
    layer = Image.new("RGBA", art.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    draw.rectangle((0, 0, size - 1, base.BAND_H - 1), fill=BAND + (255,))
    draw.rectangle((0, base.BAND_H - 8, size - 1, base.BAND_H - 1), fill=RULE + (255,))
    base.draw_centred(draw, size / 2.0, base.BAND_H / 2.0, "MANAGER", base.fit_font("MANAGER", 840, base.BAND_H - 90))
    layer.putalpha(ImageChops.multiply(layer.getchannel("A"), art.getchannel("A")))
    return Image.alpha_composite(art, layer)


def pictures():
    band = label_band(base.load_game_icon(1024))
    out = {}
    for size in base.SIZES:
        if size <= base.PLAIN_MAX:
            out[size] = base.load_game_icon(size)
        else:
            out[size] = band.resize((size, size), Image.Resampling.LANCZOS)
    return out


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", type=Path, default=base.ROOT / "launcher" / "icon")
    args = ap.parse_args(argv)
    args.out.mkdir(parents=True, exist_ok=True)
    pics = pictures()
    for size, im in pics.items():
        im.save(args.out / ("manager_%d.png" % size))
    pics[256].save(args.out / "manager.ico", sizes=[(s, s) for s in ICO_SIZES], append_images=[pics[s] for s in ICO_SIZES[:-1]])
    base.write_icns(pics, args.out / "manager.icns")
    print(args.out)


if __name__ == "__main__":
    main(__import__("sys").argv[1:])
