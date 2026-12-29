#!/usr/bin/env python3
"""The reflective masks from the painted PSDs (tools/track_mask_psd.py): reads each PSD's "mask" layer and writes data/track_masks/<TRACK>/<name>.png, the file track_mask_load reads
(a mod puts its own in <mod>/track_masks/<TRACK>/).

A texel of the mask layer is reflective when it is painted: opaque enough (alpha 128 or more) and not black (its brightest channel 64 or more). A yellow texel (red and green 192
or more, blue 64 or less, as car_mask_from_psd.py reads a headlight) is a lamp's mark instead (track_mask.c: the tunnel and street lamps, tools/track_lamp_marks): not reflective,
kept yellow. A green texel (green 192 or more, red and blue 64 or less) is a lit area's mark: it keeps its light at night, not reflective, kept green. Without lamps or lit areas
the PNG is grey, 255 (white) for the reflective texels and 0 (black) for the rest; with them it is RGBA, white reflective, yellow (255, 255, 0) the lamps, green (0, 255, 0) the lit
areas, transparent the rest, as tools/track_lamp_marks writes them. The game reads red 128 or more as reflective, red and green 128 or more with blue under 128 as a lamp and green
128 or more with red and blue under 128 as a lit area. The
layer's own opacity is ignored: it is only how the mask shows over the texture.

An optional "color" layer gives the lit areas (and lamps) their colour at night; it is written as <name>_color.png beside the mask, only where those are marked, and an old
one is deleted when there is none.

usage: track_mask_from_psd.py <dir of TRACK/<name>.psd> [<output dir, default data/track_masks next to tools/>]
Needs psd-tools (pip install psd-tools) and Pillow.
"""
import os
import sys

from PIL import Image

ALPHA_FROM = 128   # a texel of the layer less opaque than this is not painted
PAINT_FROM = 64    # a painted texel darker than this (its brightest channel) is black: not reflective


LAMP_FROM = 192   # a lamp's yellow: red and green this much or more
LAMP_BLUE = 64    # and blue this much or less


def texel_lamp(r, g, b, a):
    """Whether a texel of the mask layer marks a lamp: opaque enough and yellow."""
    return a >= ALPHA_FROM and r >= LAMP_FROM and g >= LAMP_FROM and b <= LAMP_BLUE


def texel_lit(r, g, b, a):
    """Whether a texel of the mask layer marks a lit area: opaque enough and green."""
    return a >= ALPHA_FROM and g >= LAMP_FROM and r <= LAMP_BLUE and b <= LAMP_BLUE


def texel_reflective(r, g, b, a):
    """Whether a texel of the mask layer is painted reflective: opaque enough, not black and not a lamp's yellow or a lit area's green."""
    return a >= ALPHA_FROM and max(r, g, b) >= PAINT_FROM and not texel_lamp(r, g, b, a) and not texel_lit(r, g, b, a)


def find_layer(psd, name):
    stack = list(psd)
    while stack:
        layer = stack.pop(0)
        if layer.is_group():
            stack = list(layer) + stack
        elif layer.name.strip().lower() == name:
            return layer
    return None


def reflective_mask(psd):
    """The mask layer of an opened PSD as an 'L' Image the size of the PSD: 255 reflective, 0 not."""
    return marks(psd)[0]


def mask_png(psd):
    """The PNG to write for an opened PSD: the grey mask (reflective_mask) when it marks no lamp or lit area, else RGBA: white reflective, yellow the lamps, green the lit
    areas, transparent the rest."""
    reflective, lamps, lit = marks(psd)
    if lamps.getbbox() is None and lit.getbbox() is None:
        return reflective
    out = Image.new("RGBA", reflective.size, (0, 0, 0, 0))
    out.paste((255, 255, 255, 255), mask=reflective)
    out.paste((255, 255, 0, 255), mask=lamps)
    out.paste((0, 255, 0, 255), mask=lit)
    return out


def colour_png(psd):
    """The NAME_color.png of an opened PSD (the night colour of its lit areas and lamps, game/race/track_mask.h): its "color" (or "colour") layer where the mask marks one
    of those, clear elsewhere; None when there is no such layer or nothing of it falls on them."""
    layer = find_layer(psd, "color") or find_layer(psd, "colour")
    image = layer.topil() if layer is not None else None
    if image is None:
        return None
    _, lamps, lit = marks(psd)
    painted = Image.new("RGBA", (psd.width, psd.height), (0, 0, 0, 0))
    painted.paste(image.convert("RGBA"), (layer.left, layer.top))
    out = Image.new("RGBA", painted.size, (0, 0, 0, 0))
    px, out_px, lamp_px, lit_px = painted.load(), out.load(), lamps.load(), lit.load()
    any_texel = False
    for y in range(psd.height):
        for x in range(psd.width):
            r, g, b, a = px[x, y]
            if a >= ALPHA_FROM and (lamp_px[x, y] or lit_px[x, y]):
                out_px[x, y] = (r, g, b, 255)
                any_texel = True
    return out if any_texel else None


def marks(psd):
    """The mask layer of an opened PSD as three 'L' Images the size of the PSD: its reflective texels, its lamps' and its lit areas' (255 marked, 0 not)."""
    layer = find_layer(psd, "mask")
    if layer is None:
        raise ValueError('no layer named "mask"')
    image = layer.topil()   # the layer's own pixels, over its own bounds (the layer may be moved or trimmed)
    width, height = psd.width, psd.height
    mask = Image.new("L", (width, height), 0)
    lamps = Image.new("L", (width, height), 0)
    lit = Image.new("L", (width, height), 0)
    if image is None:
        return mask, lamps, lit
    image = image.convert("RGBA")
    px = image.load()
    out, lamp_out, lit_out = mask.load(), lamps.load(), lit.load()
    for y in range(image.height):
        for x in range(image.width):
            tx, ty = layer.left + x, layer.top + y
            if not (0 <= tx < width and 0 <= ty < height):
                continue
            r, g, b, a = px[x, y]
            if texel_lamp(r, g, b, a):
                lamp_out[tx, ty] = 255
            elif texel_lit(r, g, b, a):
                lit_out[tx, ty] = 255
            elif texel_reflective(r, g, b, a):
                out[tx, ty] = 255
    return mask, lamps, lit


def main(argv):
    if len(argv) not in (2, 3):
        print(__doc__)
        return 2
    from psd_tools import PSDImage
    src = argv[1]
    dest = argv[2] if len(argv) == 3 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "track_masks")
    count = 0
    for track in sorted(os.listdir(src)):
        folder = os.path.join(src, track)
        if not os.path.isdir(folder):
            continue
        for name in sorted(os.listdir(folder)):
            if not name.endswith(".psd"):
                continue
            opened = PSDImage.open(os.path.join(folder, name))
            mask, colour = mask_png(opened), colour_png(opened)
            os.makedirs(os.path.join(dest, track), exist_ok=True)
            path = os.path.join(dest, track, name[: -len(".psd")] + ".png")
            mask.save(path, optimize=True)
            colour_path = path[: -len(".png")] + "_color.png"
            if colour is not None:
                colour.save(colour_path, optimize=True)
            elif os.path.exists(colour_path):
                os.remove(colour_path)
            count += 1
            print(path)
    print(count, "masks")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
