#!/usr/bin/env python3
"""The Manager's fixed art, launcher/art/background.png (the dashboard relief in red with the header band:
BYTES&RUST and the Spirited Drive logo) and dashboard.png (behind Setup's progress: the rev counter between two
dials and the turn arrows). All of it is drawn here, no CD art. The PNGs are committed; run this to
change them, in the nix dev shell (rsvg-convert draws the gloves and the keys):

    python3 tools/manager_art.py --slab Arvo-Bold.ttf

The header's slab serif is Arvo Bold (SIL OFL, github.com/google/fonts, ofl/arvo); only its pixels are shipped.
"""
import argparse
import math
import random
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

import spirited_icon as si

ROOT = Path(__file__).resolve().parent.parent
W, H, K = 960, 640, 2  # the window; the picture is drawn at twice its size for HiDPI screens
HEADER, MID = 90, 42  # the header band's height and its centre line
BLACK = (0, 0, 0)
INK, LIT = (0xBC, 0x1E, 0x10), (0xE4, 0x68, 0x52)  # the background's red, a step darker, and its light edge
BAND = (0x48, 0x00, 0x00)  # behind the header's words and logo
SLAB = ""  # the slab serif's file, set by main()
BAND_ALPHA = 255  # how much of BAND covers what is behind the header's words (255: flat; less when a picture shows through)

# the "&" of our tile, in its cells
AMP = (
    "...######.......", "...######.......", "...######.......", "###......###....", "###......###....",
    "###......###....", "###......###....", "###......###....", "###......###....", "...######.......",
    "...######.......", "...######.......", "###...###...###.", "###...###...###.", "###...###...###.",
    "###......###....", "###......###....", "###......###....", "...######...###.", "...######...###.",
    "...######...###.",
)


def slab(size):
    return ImageFont.truetype(SLAB, size * K)


def amp_shape(cell):
    art = Image.new("L", (16, 21))
    art.putdata([255 if c == "#" else 0 for row in AMP for c in row])
    return art.resize((16 * cell * K, 21 * cell * K), Image.NEAREST)


def gloves_art():
    under = '<g filter="url(#under)">' + si.at(si.glove(), 22, 30, -46, .8) + '</g>'
    frame = "-7 -6 76 76"
    gloves = si.thick(si.on_table(si.flat(under + si.at(si.glove(), 37, 26, 16, .8), frame), .17, 1.0, .11),
                      13, (58, 30, 12))
    keys = si.thick(si.on_table(si.flat(si.at(si.keys(), 40, 50, -14, .7, 35, 34), frame), .17, 1.0, .11),
                    4, (20, 12, 8))
    gloves.alpha_composite(keys)
    return gloves.crop(gloves.getbbox())


def gloves(img, x, y, w):
    art = gloves_art()
    art = art.resize((w * K, art.height * w * K // art.width), Image.LANCZOS)
    tone = art.convert("L").point(lambda v: max(0, min(255, int((v - 110) * 1.45 + 150))))
    img.paste(tone, (x * K, y * K), art.getchannel("A"))


def collage():
    """The height map of the background (white is raised)."""
    img = blank()
    d = ImageDraw.Draw(img)
    big_flag(img, 622, 124, 12, 4, 60, -8.5)  # fills the upper band
    gauge(d, 150, 380, 135, needle=0.62)
    gear(d, 270, 185)
    flag(img, -60, 470, 6, 3, 46, 18)
    wheel(d, 510, 560, 150)
    turned_wheel(img, 945, 420, 110, 50)
    gloves(img, 567, 222, 290)
    return img


def pale_amp(img, x=772, y=108, alpha=70):
    """The big pale & behind the pages."""
    mask = Image.new("L", img.size, 0)
    mask.paste(amp_shape(11).point(lambda v: alpha if v else 0), (x * K, y * K))
    img.paste(Image.new("RGB", img.size, (0xFF, 0xF0, 0xE4)), (0, 0), mask)


def header(img):
    """BYTES, the pixel & and RUST in red, raised (lit edge above, black shadow below), and the game's logo."""
    big = slab(52)
    # one flat colour: a window wider than the art repeats a slice of the band, and any relief in it would show
    if BAND_ALPHA >= 255:
        ImageDraw.Draw(img).rectangle([0, 0, W * K, 84 * K], fill=BAND)
    else:  # a picture behind: veiled by the band's red, still seen
        # the middle slice a wider window repeats stays flat (the Manager checks it is plain); the picture shows at the words and the logo
        alpha = Image.new("L", (W * K, 1))
        for x in range(W * K):
            near = min(abs(x / (W * K) - 0.5), 0.5) - 0.0625  # < 0 inside the repeated slice
            alpha.putpixel((x, 0), 255 if near <= 0 else int(255 - (255 - BAND_ALPHA) * min(1.0, near / 0.05)))
        img.paste(Image.new("RGB", (W * K, 84 * K + 1), BAND), (0, 0), alpha.resize((W * K, 84 * K + 1)))

    def raised(art, x):
        y = MID * K - art.height // 2
        img.paste(BLACK, (x + 3 * K, y + 3 * K), art)
        img.paste(LIT, (x - K, y - K), art)
        img.paste(INK, (x, y), art)
        return x + art.width

    def word(s, x):
        left, top, right, bottom = big.getbbox(s, anchor="ls")
        art = Image.new("L", (right - left, bottom - top), 0)
        ImageDraw.Draw(art).text((-left, -top), s, font=big, fill=255, anchor="ls")
        art = art.crop(art.getbbox())
        return raised(art.resize((art.width, 54 * K), Image.LANCZOS), x)

    x = word("BYTES", 20 * K) + 12 * K
    amp = amp_shape(3)
    x = raised(amp.crop(amp.getbbox()), x) + 12 * K
    word("RUST", x)
    logo = Image.open(ROOT / "data/logo/spirited_logo.png").convert("RGBA")
    logo = logo.resize((244 * K, logo.height * 244 * K // logo.width), Image.LANCZOS)
    img.paste(logo, (696 * K, (MID - 29) * K), logo)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 84 * K, W * K, 85 * K - 1], fill=LIT)  # the rule in the letters' red, lit from above
    d.rectangle([0, 85 * K, W * K, 87 * K], fill=INK)
    d.rectangle([0, 87 * K, W * K, HEADER * K], fill=BLACK)


def scale(points):
    return [(x * K, y * K) for x, y in points]


def blank():
    return Image.new("L", (W * K, H * K), 40)


def box(cx, cy, r):
    return [(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K]


def gauge(d, cx, cy, r, top=8, needle=None, numbers=True):
    d.ellipse(box(cx, cy, r), fill=150)
    d.ellipse(box(cx, cy, r * 0.93), fill=60)
    d.ellipse(box(cx, cy, r * 0.90), fill=95)
    for i in range(top * 5 + 1):
        a = math.radians(150 + 240 * i / (top * 5))
        inner = 0.72 if i % 5 == 0 else 0.80
        d.line(scale([(cx + math.cos(a) * r * inner, cy + math.sin(a) * r * inner),
                      (cx + math.cos(a) * r * 0.87, cy + math.sin(a) * r * 0.87)]),
               fill=235, width=int(r * (0.03 if i % 5 == 0 else 0.012) * K) + 1)
    if numbers:
        f = slab(max(8, int(r * 0.15)))
        for n in range(top + 1):
            a = math.radians(150 + 240 * n / top)
            d.text(((cx + math.cos(a) * r * 0.57) * K, (cy + math.sin(a) * r * 0.57) * K), str(n), font=f, fill=240,
                   anchor="mm")
    d.ellipse(box(cx, cy, r * 0.11), fill=170)
    if needle is not None:
        a = math.radians(150 + 240 * needle)
        side = a + math.pi / 2
        d.polygon(scale([(cx + math.cos(side) * r * 0.035, cy + math.sin(side) * r * 0.035),
                         (cx + math.cos(a) * r * 0.82, cy + math.sin(a) * r * 0.82),
                         (cx - math.cos(side) * r * 0.035, cy - math.sin(side) * r * 0.035)]), fill=255)
        d.ellipse(box(cx, cy, r * 0.07), fill=210)


def flag(img, x, y, cols, rows, cell, angle):
    tile = Image.new("LA", (cols * cell * K, (rows * cell + 60) * K), (0, 0))
    d = ImageDraw.Draw(tile)
    for c in range(cols * 4):
        x0 = c * cell / 4
        wave = 30 + 22 * math.sin(x0 / (cell * 1.3))
        fold = 28 * math.cos(x0 / (cell * 1.3))
        for r in range(rows):
            v = 185 if (c // 4 + r) % 2 else 70
            d.rectangle([x0 * K, (wave + r * cell) * K, (x0 + cell / 4) * K, (wave + (r + 1) * cell) * K],
                        fill=(int(max(0, min(255, v + fold))), 255))
    tile = tile.rotate(angle, Image.BICUBIC, expand=True)
    img.paste(tile.getchannel("L"), (x * K, y * K), tile.getchannel("A"))


def wheel(d, cx, cy, r):
    """A three-spoke sports wheel: round-section rim, grips, dished drilled spokes, horn button, bolts."""
    def at(radius, deg):
        a = math.radians(deg)
        return (cx + math.cos(a) * radius, cy + math.sin(a) * radius)

    for i in range(14):  # the rim's round section, dark at both edges
        t = i / 13
        d.ellipse(box(cx, cy, r * (1.0 - 0.17 * t)), fill=int(55 + 185 * math.sin(math.pi * (0.08 + 0.84 * t))))
    d.ellipse(box(cx, cy, r * 0.81), fill=40)
    for deg in (180, 0, 90):
        wide, narrow = 24 if deg != 90 else 18, 11 if deg != 90 else 9
        d.polygon(scale([at(r * 0.27, deg - wide * 2), at(r * 0.83, deg - narrow), at(r * 0.83, deg + narrow),
                         at(r * 0.27, deg + wide * 2)]), fill=185)
        for k in (0.46, 0.64):
            px, py = at(r * k, deg)
            d.ellipse(box(px, py, r * (0.075 if k < 0.5 else 0.055)), fill=55)
    for deg in (200, 340):  # thumb grips
        d.arc(box(cx, cy, r * 0.985), deg - 14, deg + 14, fill=130, width=int(r * 0.15 * K))
    for deg in range(0, 360, 6):  # stitching
        d.line(scale([at(r * 0.89, deg), at(r * 0.93, deg + 2.5)]), fill=70, width=int(2 * K))
    d.ellipse(box(cx, cy, r * 0.34), fill=120)
    d.ellipse(box(cx, cy, r * 0.29), fill=205)
    for i in range(6):
        px, py = at(r * 0.235, i * 60 + 30)
        d.ellipse(box(px, py, r * 0.028), fill=60)
    d.ellipse(box(cx, cy, r * 0.16), fill=110)
    d.ellipse(box(cx, cy, r * 0.13), fill=190)


def gear(d, x, y):
    d.rounded_rectangle([x * K, y * K, (x + 190) * K, (y + 190) * K], radius=26 * K, fill=130)
    for gx in (45, 95, 145):
        d.line(scale([(x + gx, y + 45), (x + gx, y + 145)]), fill=35, width=16 * K)
    d.line(scale([(x + 45, y + 95), (x + 145, y + 95)]), fill=35, width=16 * K)
    d.line(scale([(x + 95, y + 95), (x + 60, y + 20)]), fill=205, width=17 * K)
    d.ellipse(box(x + 54, y + 8, 30), fill=225)


def big_flag(img, cx, cy, cols, rows, cell, angle):
    """The chequered flag, placed by its centre."""
    layer = Image.new("LA", (cols * cell * K, (rows * cell + 60) * K), (0, 0))
    d = ImageDraw.Draw(layer)
    for c in range(cols * 4):
        x0 = c * cell / 4
        wave = 30 + 22 * math.sin(x0 / (cell * 1.3))
        fold = 28 * math.cos(x0 / (cell * 1.3))
        for r in range(rows):
            v = 185 if (c // 4 + r) % 2 else 70
            d.rectangle([x0 * K, (wave + r * cell) * K, (x0 + cell / 4) * K, (wave + (r + 1) * cell) * K],
                        fill=(int(max(0, min(255, v + fold))), 255))
    layer = layer.rotate(angle, Image.BICUBIC, expand=True)
    img.paste(layer.getchannel("L"), (cx * K - layer.width // 2, cy * K - layer.height // 2), layer.getchannel("A"))


def turned_wheel(img, cx, cy, r, angle):
    """The wheel drawn whole on its own square, then turned: turning a layer cut by the picture's edge showed the cut."""
    side = 2 * (r + 4)
    layer = Image.new("L", (side * K, side * K), 0)
    wheel(ImageDraw.Draw(layer), side // 2, side // 2, r)
    layer = layer.rotate(angle, Image.BICUBIC)
    img.paste(layer, ((cx - side // 2) * K, (cy - side // 2) * K), layer.point(lambda v: 255 if v > 8 else 0))


TURN = 5            # the dials of the progress screen, turned to the left (degrees)
GROW = 1.07
MIDDLE = 465        # the rev counter's centre line, between the two side dials; manager_gauge.cpp draws its filling there


def arrow(cx, cy, way):
    """A turn signal, the same shape both ways, turned with the dials."""
    shape = ((36, 0), (2, -33), (2, -16), (-34, -16), (-34, 16), (2, 16), (2, 33))
    c, n = math.cos(math.radians(TURN)), math.sin(math.radians(TURN))
    return [(cx + way * x * c + y * n, cy - way * x * n + y * c) for x, y in shape]


def turned_gauge(img, cx, cy, r, top=8):
    side = 2 * (r + 4)
    layer = Image.new("L", (side * K, side * K), 40)
    gauge(ImageDraw.Draw(layer), side // 2, side // 2, r, top=top)
    layer = layer.rotate(TURN, Image.BICUBIC, fillcolor=40)
    mask = Image.new("L", layer.size, 0)
    ImageDraw.Draw(mask).ellipse(box(side // 2, side // 2, r), fill=255)
    img.paste(layer, ((cx - side // 2) * K, (cy - side // 2) * K), mask)


def dashboard():
    """The progress screen's height map: the rev counter with no needle, the two side dials, and the turn signals
    as engraved outlines between them."""
    img = blank()
    turned_gauge(img, MIDDLE, 345, round(215 * GROW))
    turned_gauge(img, 55, 500, round(145 * GROW), top=4)
    turned_gauge(img, 915, 470, round(185 * GROW), top=6)
    d = ImageDraw.Draw(img)
    for pts in (arrow(162, 311, -1), arrow(756, 255, 1)):
        d.line(scale(pts + pts[:2]), fill=170, width=4 * K, joint="curve")
    return img


def red_relief(height, seed):
    random.seed(seed)
    noise = Image.frombytes("L", (W, H), bytes(random.getrandbits(8) for _ in range(W * H))).resize((W * K, H * K))
    soft = height.filter(ImageFilter.GaussianBlur(1.6 * K))
    soft = Image.blend(soft, noise, 0.07)
    off = 3 * K
    soft = soft.copy()
    emb = ImageChops.subtract(ImageChops.offset(soft, off, off), ImageChops.offset(soft, -off, -off), 1.0, 128)
    edge = ImageDraw.Draw(emb)  # offset() wraps around: no relief in that margin
    edge.rectangle([0, 0, W * K - 1, H * K - 1], outline=128, width=2 * off)
    # base: bright top right, dark away from it
    small = Image.new("RGB", (96, 64))
    for y in range(64):
        for x in range(96):
            t = min(1.0, math.hypot((x - 92) / 96, (y - 2) / 64) / 1.15)
            a, b = (0xEC, 0x18, 0x10), (0x50, 0, 0)
            small.putpixel((x, y), tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3)))
    base = small.resize((W * K, H * K), Image.BICUBIC)
    # the picture's own tones, faintly, then the light and the shadow of the relief
    tone = soft.point(lambda v: max(0, min(255, int(128 + (v - 95) * 0.55))))
    base = ImageChops.multiply(base, Image.merge("RGB", [tone.point(lambda v: min(255, int(v * 1.75)))] * 3))
    light = emb.point(lambda v: max(0, min(230, int((v - 128) * 3.1))))
    dark = emb.point(lambda v: max(0, min(215, int((128 - v) * 3.0))))
    base = Image.composite(Image.new("RGB", base.size, (0xFF, 0x8E, 0x76)), base, light)
    out = Image.composite(Image.new("RGB", base.size, (0x1E, 0, 0)), base, dark)
    m = 2 * off  # offset() wraps around: cut that margin away
    return out.crop((m, m, out.width - m, out.height - m)).resize(out.size, Image.LANCZOS)


def photo_dashboard(style):
    """The progress screen's art as it was (the rev counter's relief, the pale &), softened as much as the picture behind the pages,
    so the two look alike; no part of the picture is in it."""
    img = red_relief(dashboard(), 11)
    pale_amp(img, 772, 300)
    return img.filter(ImageFilter.GaussianBlur(1.4 * K)) if style == "blur" else img.resize((img.width // (4 * K), img.height // (4 * K)), Image.BOX).resize(img.size, Image.NEAREST)


def photo_relief(path, style):
    """The owner's own red embossed picture, cover-scaled to the art (3:2, centred), softened (blur) or made coarse (pixel: low
    resolution scaled up), and veiled from the header down to the bottom so the lists and buttons on it keep their contrast."""
    src = Image.open(path).convert("RGB")
    size = (W * K, H * K)
    cover = max(size[0] / src.width, size[1] / src.height)
    scaled = src.resize((round(src.width * cover), round(src.height * cover)), Image.LANCZOS)
    left, top = (scaled.width - size[0]) // 2, (scaled.height - size[1]) // 2
    img = scaled.crop((left, top, left + size[0], top + size[1]))
    if style == "blur":
        img = img.filter(ImageFilter.GaussianBlur(1.4 * K))
    else:  # blocks of 4 points
        img = img.resize((size[0] // (4 * K), size[1] // (4 * K)), Image.BOX).resize(size, Image.NEAREST)
    veil = Image.new("L", (1, size[1]))
    for y in range(size[1]):
        t = min(1.0, max(0.0, (y / K - HEADER) / (H - HEADER)))
        veil.putpixel((0, y), int(255 * (0.15 + 0.35 * t)))  # 15 % under the header, 50 % at the bottom
    img.paste(Image.new("RGB", size, (0x14, 0, 0)), (0, 0), veil.resize(size))
    pale_amp(img, alpha=50)  # the logo's pale pixel &, where the pages' own art had it, fainter so it never fights a row or a button
    return img


def save(img, out, truecolour=False):
    header(img)
    out.parent.mkdir(parents=True, exist_ok=True)
    if truecolour:  # a softened picture: a 256-colour dither would show as grain and ragged edges in it
        img.convert("RGB").save(out, optimize=True)
    else:
        # 256 colours with dither: the picture is one red and its lights, and the PNG goes into the program (1.5 MB, not 3.4)
        img.convert("RGB").quantize(256, dither=Image.FLOYDSTEINBERG).save(out, optimize=True)
    print(f"{out}: {img.width}x{img.height}, {out.stat().st_size} bytes")


def main():
    global SLAB
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--slab", required=True, help="Arvo-Bold.ttf")
    ap.add_argument("--out", type=Path, default=ROOT / "launcher/art", help="the folder the PNGs go to")
    ap.add_argument("--photo", type=Path, help="the owner's picture: makes background.png from it, and dashboard.png softened the same way (without the picture)")
    ap.add_argument("--style", choices=("blur", "pixel"), default="blur", help="with --photo: slightly blurred, or low resolution scaled up")
    a = ap.parse_args()
    SLAB = a.slab
    if a.photo is not None:
        global BAND_ALPHA
        BAND_ALPHA = 215
        save(photo_relief(a.photo, a.style), a.out / "background.png", truecolour=True)
        save(photo_dashboard(a.style), a.out / "dashboard.png", truecolour=True)
        return
    img = red_relief(collage(), 7)
    pale_amp(img)
    save(img, a.out / "background.png")
    img = red_relief(dashboard(), 11)
    pale_amp(img, 772, 300)  # clear of the right arrow
    save(img, a.out / "dashboard.png")


if __name__ == "__main__":
    main()
