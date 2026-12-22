#!/usr/bin/env python3
"""The wide dash art of a car (docs/settings.md, "Wide dash art") from a generated picture: flat green becomes glass, the 640 x 480 frame's place becomes blank (alpha and colour:
the game shows the CD's dash there) but for a soft band of the picture itself at its sides and top, which joins the two, and the car's door mirrors, where its box list says,
become glass too. No clear pixel keeps a colour.

usage: dash_wide_art.py <car> <picture> <out dir>        <car> is one of CARS below; <picture> a PNG (or a JPEG, with Pillow or macOS's sips) of any size, scaled to 1344 x 576
       dash_wide_art.py --check <art.png>                 the art's own check: nothing in the frame's place beyond the join's band, no colour under a clear pixel
       dash_wide_art.py --blank <art.png> <out.png>       an art made another way, blanked to pass the check
       dash_wide_art.py --body <art.png> <hue from> <hue to> <out.png>
                                                          <stem>_body.png: the car's paint in the art, by hue, which the game recolours with the chosen paint
       dash_wide_art.py --cowl <art.png> <x0> <x1> <y0> <y1> <body.png>
                                                          adds to <body.png> the dark body under the art's top edge in that box, which the hue cannot find
Writes <out dir>/<dash stem>.png and <dash stem>.txt: the first guess of its `mirror=` line (the rear-view mirror's centre, its top at the glass's top, and its width) and a
`hide=` line for each door mirror box, where the game does not show the CD's own picture."""
import colorsys
import os
import struct
import subprocess
import sys
import tempfile
import zlib

W, H = 1344, 576
FRAME_X, FRAME_Y, FRAME_W = 352, 96, 640   # the original's 640 x 480 frame in the art
MIRROR_X, MIRROR_W = 960, 180
BAND, BAND_ROOF, BAND_TOP = 40, 32, 2   # the join: columns at each side; the rows over the CD's picture (under the HUD's bars), whole, and the rows fading under them
COWL_LIGHT = 30    # --cowl stops at a pixel lighter than this under a darker one, unless the mask has it already
COWL_DEEP = 20     # and this far under the art's top edge: a bonnet seen over the dash is a thin strip
BODY_LEAST = 100   # a smaller patch of the car's hue is a lamp or a stitch, not its paint

# the car, its dash's stem (SIMDATA/DASH/<stem>DH.FSH), the polygons (x y x y ..., in the art's pixels) where a door mirror is, made glass, and the polygons
# round the mirror's own pixels in the CD's picture (the 640 x 480 frame at 352,96), written as hide= lines. Their lower and right edges follow the sill and
# the pillar, so the cut does not show against the road
def box(x0, y0, x1, y1):
    return (x0, y0, x1, y0, x1, y1, x0, y1)


CARS = {
    "rx7": ("MRX7", [(322, 358, 392, 358, 392, 453, 350, 465, 322, 475)], [(352, 381, 357, 381, 414, 410, 416, 436, 412, 443, 352, 463)]),
    "nsx": ("ANSX", [(170, 370, 384, 370, 384, 445, 170, 525), box(1316, 338, 1344, 442)], [(352, 386, 364, 388, 380, 416, 382, 436, 380, 446, 352, 457)]),
    "supra": ("TSUPRA", [(170, 325, 370, 325, 382, 345, 392, 360, 392, 425, 170, 478)], [(352, 346, 364, 346, 400, 423, 397, 427, 352, 441)]),
    "911": ("P911", [], [(352, 386, 374, 386, 396, 440, 396, 468, 352, 474)]),
    "zr1": ("CZR1", [(170, 340, 392, 340, 392, 415, 170, 475)], [(352, 348, 377, 348, 401, 386, 403, 412, 352, 428)]),
    "viper": ("DVIPER", [], []),
    "512tr": ("F512TR", [], []),
    "warrior": ("TRAFFC", [(245, 343, 392, 343, 392, 402, 347, 413, 300, 407, 250, 403, 245, 387), box(1252, 340, 1344, 418)],
                [(352, 346, 398, 346, 430, 396, 424, 401, 352, 417)]),
}


def inside(shape, x, y):
    """whether the middle of the pixel x, y is in the polygon (even-odd), as the game reads a hide= line"""
    hit, n = False, len(shape) // 2
    cx, cy = x + 0.5, y + 0.5
    for k in range(n):
        ax, ay = shape[2 * k], shape[2 * k + 1]
        bx, by = shape[2 * ((k + 1) % n)], shape[2 * ((k + 1) % n) + 1]
        if (ay > cy) != (by > cy) and cx < ax + (cy - ay) * (bx - ax) / (by - ay):
            hit = not hit
    return hit


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def png_read(path, alpha=False):
    """(width, height, rows) of an 8 bit RGB or RGBA PNG: the rows are RGB bytes, or RGBA with `alpha`"""
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("%s is not a PNG" % path)
    i, idat = 8, b""
    while i < len(data):
        n, kind = struct.unpack(">I4s", data[i:i + 8])
        body = data[i + 8:i + 8 + n]
        i += 12 + n
        if kind == b"IHDR":
            w, h, depth, colour, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8 or colour not in (2, 6) or interlace:
                raise ValueError("%s: only 8 bit RGB or RGBA PNGs, not interlaced" % path)
        elif kind == b"IDAT":
            idat += body
    bpp = 3 if colour == 2 else 4
    raw, stride, prev, rows = zlib.decompress(idat), w * bpp, bytearray(w * bpp), []
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        if f:
            for x in range(stride):
                a, b = (line[x - bpp] if x >= bpp else 0), prev[x]
                c = prev[x - bpp] if x >= bpp else 0
                if f == 1:
                    line[x] = (line[x] + a) & 255
                elif f == 2:
                    line[x] = (line[x] + b) & 255
                elif f == 3:
                    line[x] = (line[x] + (a + b) // 2) & 255
                else:
                    p = a + b - c
                    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                    line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        if bpp == 4 and not alpha:
            rows.append(b"".join(bytes(line[k:k + 3]) for k in range(0, stride, 4)))
        else:
            rows.append(bytes(line))
    return w, h, rows


def png_write(path, rows):
    raw = b"".join(b"\0" + row for row in rows)
    head = struct.pack(">IIBBBBB", len(rows[0]) // 4, len(rows), 8, 6, 0, 0, 0)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def picture(path):
    """the picture as 1344 x 576 rows of RGB bytes: a JPEG goes through Pillow or sips first, another size is scaled (bilinear)"""
    if open(path, "rb").read(8).startswith(b"\x89PNG"):
        w, h, rows = png_read(path)
    else:
        with tempfile.TemporaryDirectory() as folder:
            converted = os.path.join(folder, "in.png")
            try:
                from PIL import Image
                Image.open(path).convert("RGB").save(converted)
            except ImportError:
                subprocess.run(["sips", "-s", "format", "png", path, "--out", converted], check=True, stdout=subprocess.DEVNULL)
            w, h, rows = png_read(converted)
    if (w, h) == (W, H):
        return rows
    out = []
    for y in range(H):
        fy = (y + 0.5) * h / H - 0.5
        y0 = max(0, min(h - 1, int(fy)))
        y1, ty = min(h - 1, y0 + 1), min(1.0, max(0.0, fy - y0))
        a, b, row = rows[y0], rows[y1], bytearray(W * 3)
        for x in range(W):
            fx = (x + 0.5) * w / W - 0.5
            x0 = max(0, min(w - 1, int(fx)))
            x1, tx = min(w - 1, x0 + 1), min(1.0, max(0.0, fx - x0))
            for c in range(3):
                top = a[x0 * 3 + c] * (1 - tx) + a[x1 * 3 + c] * tx
                bottom = b[x0 * 3 + c] * (1 - tx) + b[x1 * 3 + c] * tx
                row[x * 3 + c] = int(top * (1 - ty) + bottom * ty + 0.5)
        out.append(bytes(row))
    return out


def green_of(r, g, b):
    return g - max(r, b)


def make(rows, shapes):
    """(RGBA rows, the glass's top row at the mirror's column) of the art for the picture's rows"""
    out, glass_top = [], None
    for y in range(H):
        line = bytearray(W * 4)
        for x in range(W):
            r, g, b = rows[y][x * 3:x * 3 + 3]
            a = 255
            green = green_of(r, g, b)
            if green > 90:
                a = 0
            elif green > 30:
                a, g = a * (90 - green) // 60, max(r, b)
            if any(inside(shape, x, y) for shape in shapes):
                a = 0
            if x == MIRROR_X and glass_top is None and y >= FRAME_Y and green > 90:
                glass_top = y
            line[x * 4:x * 4 + 4] = bytes((r, g, b, a))
        out.append(bytes(line))
    return blank(out), glass_top


def band(x, y):
    """how opaque the art may be at x, y of the frame's place: the soft join with the CD's dash, BAND columns at each side and BAND_TOP rows under the rows over the CD's
    picture, which are whole. 0 elsewhere in it"""
    if y < FRAME_Y + BAND_ROOF:
        return 255
    return max(0, 255 - 255 * (x - FRAME_X) // BAND, 255 - 255 * (FRAME_X + FRAME_W - 1 - x) // BAND, 255 - 255 * (y - FRAME_Y - BAND_ROOF) // BAND_TOP)


def shows(rows, x, y):
    """whether the art has a pixel there: half opaque, or any of it in the join's faint band"""
    a = rows[y][4 * x + 3]
    if y >= FRAME_Y and FRAME_X <= x < FRAME_X + FRAME_W:
        return a > 0 and band(x, y) > 0
    return a >= 128


def blank(rows):
    """the art with nothing in the frame's place but the join's band, and no colour under a clear pixel"""
    out = []
    for y, row in enumerate(rows):
        line = bytearray(row)
        if y >= FRAME_Y:
            for x in range(FRAME_X, FRAME_X + FRAME_W):
                line[x * 4 + 3] = min(line[x * 4 + 3], band(x, y))
        for i in range(0, len(line), 4):
            if line[i + 3] == 0:
                line[i:i + 3] = b"\0\0\0"
        out.append(bytes(line))
    return out


def check(rows):
    """the problems of finished art (rows of RGBA bytes): a list of words, empty when it is fine"""
    bad = []
    if len(rows) != H or any(len(row) != W * 4 for row in rows):
        return ["not %d x %d" % (W, H)]
    for y in range(FRAME_Y, H):
        if any(rows[y][x * 4 + 3] > band(x, y) for x in range(FRAME_X, FRAME_X + FRAME_W)):
            return ["something in the frame's place on row %d" % y]
    for y in range(H):
        for i in range(0, W * 4, 4):
            if rows[y][i + 3] == 0 and rows[y][i:i + 3] != b"\0\0\0":
                return ["a colour under the clear pixel %d,%d" % (i // 4, y)]
    return bad


def body(rows, hue_from, hue_to):
    """the car's paint in an art (rows of RGBA bytes), as a mask of the same size: white where it is, the rest empty. It is the strong colour of a hue from
    `hue_from` to `hue_to` degrees (over 0 when from > to) (the frame's place but its band holds nothing), in patches of BODY_LEAST pixels or more, with their soft edge"""
    def of_hue(x, y, saturation):
        r, g, b = rows[y][4 * x:4 * x + 3]
        h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
        h *= 360
        hue = hue_from <= h <= hue_to if hue_from <= hue_to else h >= hue_from or h <= hue_to
        return shows(rows, x, y) and v > 0.2 and s > saturation and hue

    def around(x, y):
        return [(i, j) for i in (x - 1, x, x + 1) for j in (y - 1, y, y + 1) if 0 <= i < W and 0 <= j < H and (i, j) != (x, y)]
    strong = {(x, y) for y in range(H) for x in range(W) if of_hue(x, y, 0.4)}
    seen, mask = set(), set()
    for start in strong:
        if start in seen:
            continue
        seen.add(start)
        patch = [start]
        for p in patch:   # grows while it is walked
            for q in around(*p):
                if q in strong and q not in seen:
                    seen.add(q)
                    patch.append(q)
        if len(patch) >= BODY_LEAST:
            mask.update(patch)
    mask.update([q for p in mask for q in around(*p) if q not in mask and of_hue(q[0], q[1], 0.15)])
    return [b"".join(b"\xff\xff\xff\xff" if (x, y) in mask else b"\0\0\0\0" for x in range(W)) for y in range(H)]


def cowl(rows, x0, x1, y0, y1, mask):
    """the body the hue cannot find (a dark bonnet, a dark band), by its shape, added to `mask` (rows of RGBA bytes): in each column x0..x1-1, from the art's top
    edge at or below row y0 down to the first light pixel under a dark one (the dash's lip), row y1 or COWL_DEEP rows. Those pixels take one grey, the middle lightness of what `mask` already
    marked white (128 with none): the game paints them as that lightness"""
    def light(p):
        return (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8
    white = sorted(light(rows[y][4 * x:4 * x + 3]) for y in range(H) for x in range(W) if mask[y][4 * x + 3] and mask[y][4 * x] == 255)
    grey = max(1, min(254, white[len(white) // 2])) if white else 128
    out = [bytearray(row) for row in mask]
    for x in range(x0, x1):
        y = next((y for y in range(y0, y1) if shows(rows, x, y)), y1)
        foot = min(y1, y + COWL_DEEP)
        dark = False
        while y < foot and shows(rows, x, y):
            here = light(rows[y][4 * x:4 * x + 3])
            if dark and here > COWL_LIGHT and not out[y][4 * x + 3]:
                break
            dark = dark or here <= COWL_LIGHT
            if not out[y][4 * x + 3]:
                out[y][4 * x:4 * x + 4] = bytes((grey, grey, grey, 255))
            y += 1
    return [bytes(row) for row in out]


def main(argv):
    if len(argv) == 3 and argv[1] == "--check":
        w, h, rows = png_read(argv[2], alpha=True)
        problems = check(rows) if (w, h) == (W, H) else ["not %d x %d" % (W, H)]
        print("%s: %s" % (argv[2], "; ".join(problems) or "fine"))
        raise SystemExit(1 if problems else 0)
    if len(argv) == 4 and argv[1] == "--blank":
        w, h, rows = png_read(argv[2], alpha=True)
        if (w, h) != (W, H):
            raise SystemExit("%s: not %d x %d" % (argv[2], W, H))
        png_write(argv[3], blank(rows))
        return
    if len(argv) == 6 and argv[1] == "--body":
        w, h, rows = png_read(argv[2], alpha=True)
        if (w, h) != (W, H):
            raise SystemExit("%s: not %d x %d" % (argv[2], W, H))
        png_write(argv[5], body(rows, int(argv[3]), int(argv[4])))
        return
    if len(argv) == 8 and argv[1] == "--cowl":
        w, h, rows = png_read(argv[2], alpha=True)
        if (w, h) != (W, H):
            raise SystemExit("%s: not %d x %d" % (argv[2], W, H))
        mask = png_read(argv[7], alpha=True)[2] if os.path.exists(argv[7]) else [bytes(W * 4)] * H
        png_write(argv[7], cowl(rows, *map(int, argv[3:7]), mask))
        return
    if len(argv) != 4 or argv[1] not in CARS:
        raise SystemExit(__doc__)
    car, source, out_dir = argv[1:]
    stem, shapes, hides = CARS[car]
    rows, glass_top = make(picture(source), shapes)
    problems = check(rows)
    if problems:
        raise SystemExit("%s: %s" % (car, "; ".join(problems)))
    os.makedirs(out_dir, exist_ok=True)
    png_write(os.path.join(out_dir, stem + ".png"), rows)
    text = "# mirror: centre x, top y, width: a first guess, to set by eye in the game\nmirror=%d %d %d\n" % (MIRROR_X, glass_top or FRAME_Y + 22, MIRROR_W)
    if hides:
        text += "# hide: polygons where the CD's picture is not shown (its door mirror)\n" + "".join("hide=%s\n" % " ".join(map(str, shape)) for shape in hides)
    open(os.path.join(out_dir, stem + ".txt"), "w").write(text)
    print("%s: %s.png, mirror=%d %d %d" % (car, stem, MIRROR_X, glass_top or FRAME_Y + 22, MIRROR_W))


if __name__ == "__main__":
    main(sys.argv)
