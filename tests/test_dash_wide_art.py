#!/usr/bin/env python3
"""tools/dash_wide_art.py: a generated dash picture (flat green glass) becomes a wide dash art: glass clear, the CD frame's place blank but for a soft band at its sides and top (the join with the CD's dash), the car's
door mirror box clear, a `mirror=` line written, and the art's own check refuses a picture that covers the CD's."""
import importlib.util
import os
import subprocess
import sys
import tempfile

here = os.path.dirname(os.path.abspath(__file__))
tool_path = os.path.join(here, "..", "tools", "dash_wide_art.py")
spec = importlib.util.spec_from_file_location("dash_wide_art", tool_path)
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)
failures = 0


def check(name, got, want):
    global failures
    if got != want:
        failures += 1
        print("FAIL %s: got %r, want %r" % (name, got, want))


GREEN, DARK, RED, BLUE = (0, 255, 0), (20, 20, 20), (200, 30, 30), (30, 30, 200)


def source(path, w, h):
    """a w x h generated picture: green glass; a dark roof over its first 130 art rows; a dark left pillar; a red door mirror at the (scaled) art place 330..350 x 400..420 (the rx7's box); blue dash in the middle"""
    sx, sy = w / tool.W, h / tool.H

    def pixel(x, y):
        ax, ay = x / sx, y / sy
        if ay < 130:
            return DARK
        if 330 <= ax < 350 and 400 <= ay < 420:
            return RED
        if 500 <= ax < 900 and 300 <= ay < 500:
            return BLUE
        if ax < 420:
            return DARK
        return GREEN
    rows = [b"".join(bytes(pixel(x, y)) for x in range(w)) for y in range(h)]
    raw = b"".join(b"\0" + row for row in rows)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + tool.chunk(b"IHDR", tool.struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + tool.chunk(b"IDAT", tool.zlib.compress(raw)) + tool.chunk(b"IEND", b""))


def run(car, size, out):
    picture = os.path.join(out, "in-%s-%d.png" % (car, size[0]))
    source(picture, *size)
    done = subprocess.run([sys.executable, "-I", tool_path, car, picture, out], capture_output=True, text=True)
    check("%s runs" % car, (done.returncode, done.stderr[-200:]), (0, ""))
    return done


def jpeg_leaves_nothing(out):
    """a JPEG is converted in a temporary folder, which is gone afterwards (a stand-in for Pillow: the converter is not what is tested)"""
    png, jpeg, scratch = os.path.join(out, "stand-in.png"), os.path.join(out, "in.jpg"), os.path.join(out, "scratch")
    source(png, tool.W, tool.H)
    open(jpeg, "wb").write(b"\xff\xd8\xff")
    os.mkdir(scratch)

    class Image:
        def convert(mode):
            return Image

        def save(path):
            open(path, "wb").write(open(png, "rb").read())
    Image.open = staticmethod(lambda path: Image)
    stand_in = type(sys)("PIL")
    stand_in.Image = Image
    before = (tempfile.tempdir, sys.modules.get("PIL"))
    tempfile.tempdir, sys.modules["PIL"] = scratch, stand_in
    try:
        check("a JPEG is read", len(tool.picture(jpeg)), tool.H)
        check("nothing is left behind", os.listdir(scratch), [])
    finally:
        tempfile.tempdir = before[0]
        if before[1] is None:
            del sys.modules["PIL"]
        else:
            sys.modules["PIL"] = before[1]


def alpha(rows, x, y):
    return rows[y][x * 4 + 3]


with tempfile.TemporaryDirectory() as out:
    run("rx7", (1493, 640), out)    # a 1493 wide picture is scaled too
    run("911", (1496, 640), out)
    run("viper", (1496, 640), out)
    jpeg_leaves_nothing(out)
    _, _, rx7 = tool.png_read(os.path.join(out, "MRX7.png"), alpha=True)
    _, _, p911 = tool.png_read(os.path.join(out, "P911.png"), alpha=True)
    check("size", (len(rx7), len(rx7[0]) // 4), (tool.H, tool.W))
    check("glass is clear", alpha(rx7, 1100, 300), 0)
    check("the roof is opaque", alpha(rx7, 100, 200 - 150), 255)
    check("the left pillar is opaque", alpha(p911, 100, 300), 255)
    check("a door mirror stays without a box", alpha(p911, 340, 410), 255)
    check("a door mirror in the box is glass", alpha(rx7, 340, 410), 0)
    check("the pillar outside the box stays", alpha(rx7, 100, 300), 255)
    check("the CD's place is clear: its dash", alpha(p911, 700, 400), 0)
    check("the band at the sides fades over 40 columns", [alpha(p911, x, 300) for x in (352, 372, 391, 392, 951, 952)], [255, 128, 7, 0, 0, 0])
    check("and keeps the picture's colour", bytes(p911[300][352 * 4:352 * 4 + 3]), bytes(DARK))
    check("the rows over the CD's picture are whole, two fade under them", [alpha(p911, 370, y) for y in (100, 127, 128)], [255, 255, 255])
    check("a door mirror's box is glass in the band too", alpha(rx7, 355, 410), 0)
    inner = {bytes(row[(tool.FRAME_X + 40) * 4:(tool.FRAME_X + tool.FRAME_W - 40) * 4]) for row in p911[tool.FRAME_Y + 34:]}
    check("the rest of the hole is blank, colour too", inner, {bytes((tool.FRAME_W - 80) * 4)})
    check("no clear pixel carries a colour", any(row[i + 3] == 0 and row[i:i + 3] != b"\0\0\0" for row in rx7 for i in range(0, len(row), 4)), False)
    mirror = open(os.path.join(out, "MRX7.txt")).read()
    check("the box is a hide= line", [l for l in mirror.splitlines() if l.startswith("hide=")], ["hide=352 381 357 381 414 410 416 436 412 443 352 463"])
    check("no box, no hide= line", [l for l in open(os.path.join(out, "DVIPER.txt")).read().splitlines() if l.startswith("hide=")], [])
    check("mirror line", [l for l in mirror.splitlines() if l.startswith("mirror=")][0].split()[0], "mirror=960")
    check("art passes its check", tool.check(rx7), [])
    covered = [bytearray(row) for row in rx7]
    covered[300][700 * 4 + 3] = 255
    check("a picture covering the CD's is refused", len(tool.check([bytes(r) for r in covered])), 1)
    dirty = [bytearray(row) for row in rx7]
    dirty[300][1100 * 4] = 7   # glass, outside the hole, with a colour left in it
    check("a colour under a clear pixel is refused", len(tool.check([bytes(r) for r in dirty])), 1)
    old = os.path.join(out, "old.png")
    tool.png_write(old, [bytes(r) for r in dirty])
    done = subprocess.run([sys.executable, "-I", tool_path, "--blank", old, os.path.join(out, "new.png")], capture_output=True, text=True)
    check("--blank runs", (done.returncode, done.stderr[-200:]), (0, ""))
    check("--blank cleans it", tool.check(tool.png_read(os.path.join(out, "new.png"), alpha=True)[2]), [])
    done = subprocess.run([sys.executable, "-I", tool_path, "--check", os.path.join(out, "MRX7.png")], capture_output=True, text=True)
    check("--check of good art", (done.returncode, "fine" in done.stdout), (0, True))

def body_mask(out):
    """--body: the car's paint in an art, by its hue: a large patch of it outside the frame's place, white; small specks, other colours, clear pixels and the frame's place, not"""
    art, mask = os.path.join(out, "paint.png"), os.path.join(out, "paint_body.png")
    rows = [bytearray(tool.W * 4) for _ in range(tool.H)]

    def put(x0, y0, x1, y1, rgba):
        for y in range(y0, y1):
            rows[y][x0 * 4:x1 * 4] = bytes(rgba) * (x1 - x0)
    put(1000, 370, 1040, 390, (200, 30, 30, 255))   # red paint
    put(1100, 370, 1103, 373, (200, 30, 30, 255))   # a red lamp: too small
    put(1000, 420, 1040, 440, (30, 30, 200, 255))   # blue: not this hue
    put(100, 370, 140, 390, (200, 30, 30, 0))       # clear
    put(500, 370, 540, 390, (200, 30, 30, 255))     # the frame's place
    put(1040, 370, 1041, 390, (140, 110, 110, 255))   # the patch's soft edge
    put(952, 370, 992, 390, (200, 30, 30, 60))       # the join's band: paint there too, faint as it is
    tool.png_write(art, [bytes(r) for r in rows])
    done = subprocess.run([sys.executable, "-I", tool_path, "--body", art, "340", "30", mask], capture_output=True, text=True)
    check("--body runs", (done.returncode, done.stderr[-200:]), (0, ""))
    if done.returncode:
        return
    _, _, got = tool.png_read(mask, alpha=True)
    check("the paint and its soft edge", [alpha(got, 1000, 370), alpha(got, 1039, 389), alpha(got, 1040, 380)], [255, 255, 255])
    check("not a speck, another hue, a clear pixel or the frame's place", [alpha(got, 1101, 371), alpha(got, 1020, 430), alpha(got, 120, 380), alpha(got, 520, 380)], [0, 0, 0, 0])
    check("in the join's band too", [alpha(got, 952, 370), alpha(got, 991, 389)], [255, 255])
    check("no more than that", sum(row[i] == 255 for row in got for i in range(3, len(row), 4)), 81 * 20)


def cowl_mask(out):
    """--cowl: a body the hue cannot find (dark), by its shape: in each column of the box, from the art's top edge down to the first light pixel, in one grey; what --body
    marked before stays white, and the grey is its middle lightness"""
    art, mask = os.path.join(out, "cowl.png"), os.path.join(out, "cowl_body.png")
    rows = [bytearray(tool.W * 4) for _ in range(tool.H)]

    def put(x0, y0, x1, y1, rgba):
        for y in range(y0, y1):
            rows[y][x0 * 4:x1 * 4] = bytes(rgba) * (x1 - x0)
    put(1000, 370, 1040, 380, (10, 30, 10, 255))     # the dark bonnet
    put(1000, 380, 1040, 400, (200, 200, 200, 255))  # the dash's lip under it
    put(1000, 400, 1040, 410, (10, 10, 10, 255))     # dark again, under the lip: the dash
    put(1050, 370, 1051, 439, (10, 30, 10, 255))     # dark all the way down: no lip to stop at
    tool.png_write(art, [bytes(r) for r in rows])
    done = subprocess.run([sys.executable, "-I", tool_path, "--cowl", art, "992", "1020", "320", "440", mask], capture_output=True, text=True)
    check("--cowl runs", (done.returncode, done.stderr[-200:]), (0, ""))
    if done.returncode:
        return
    _, _, got = tool.png_read(mask, alpha=True)
    check("the strip, not the lip, the dash, past the box or above", [alpha(got, 1000, 370), alpha(got, 1019, 379), alpha(got, 1000, 381), alpha(got, 1000, 405), alpha(got, 1021, 375), alpha(got, 1000, 369)],
          [255, 255, 0, 0, 0, 0])
    subprocess.run([sys.executable, "-I", tool_path, "--cowl", art, "1050", "1051", "320", "440", mask + ".deep"], capture_output=True, text=True)
    check("no deeper than a bonnet strip", sum(row[1050 * 4 + 3] == 255 for row in tool.png_read(mask + ".deep", alpha=True)[2]), 20)
    check("one grey, not white", sorted({row[i] for row in got for i in range(0, len(row), 4) if row[i + 3]}), [128])
    red = [bytearray(tool.W * 4) for _ in range(tool.H)]
    red[370][1000 * 4:1001 * 4] = b"\xff" * 4
    tool.png_write(mask, [bytes(r) for r in red])
    subprocess.run([sys.executable, "-I", tool_path, "--cowl", art, "992", "1020", "320", "440", mask], capture_output=True, text=True)
    _, _, got = tool.png_read(mask, alpha=True)
    check("what was white stays; the rest takes its lightness", [got[370][1000 * 4], got[375][1010 * 4]], [255, (10 * 77 + 30 * 150 + 10 * 29) >> 8])
    put(1000, 370, 1001, 372, (200, 30, 30, 255))     # a red line along the top, lighter than the stop, already marked: the walk goes on under it
    tool.png_write(art, [bytes(r) for r in rows])
    red[371][1000 * 4:1001 * 4] = b"\xff" * 4
    tool.png_write(mask, [bytes(r) for r in red])
    subprocess.run([sys.executable, "-I", tool_path, "--cowl", art, "992", "1020", "320", "440", mask], capture_output=True, text=True)
    check("under a marked line too", tool.png_read(mask, alpha=True)[2][374][1000 * 4 + 3], 255)
    tool.png_write(mask, [bytes(tool.W * 4)] * tool.H)
    subprocess.run([sys.executable, "-I", tool_path, "--cowl", art, "1000", "1001", "320", "440", mask], capture_output=True, text=True)
    got = tool.png_read(mask, alpha=True)[2]
    put(960, 370, 961, 380, (10, 30, 10, 60))
    tool.png_write(art, [bytes(r) for r in rows])
    tool.png_write(mask, [bytes(tool.W * 4)] * tool.H)
    subprocess.run([sys.executable, "-I", tool_path, "--cowl", art, "960", "961", "320", "440", mask], capture_output=True, text=True)
    check("the cowl in the join's band too", tool.png_read(mask, alpha=True)[2][375][960 * 4 + 3], 255)
    subprocess.run([sys.executable, "-I", tool_path, "--cowl", art, "1000", "1001", "320", "440", mask], capture_output=True, text=True)
    got = tool.png_read(mask, alpha=True)[2]
    check("a light edge at the top is part of the strip", [got[y][1000 * 4 + 3] for y in (370, 371, 374, 381)], [255, 255, 255, 0])


with tempfile.TemporaryDirectory() as out:
    body_mask(out)
    cowl_mask(out)

# the art that ships (data/dash_wide): nine cars, each with only the join's band in the hole and no colour under a clear pixel
shipped = os.path.join(here, "..", "data", "dash_wide")
found = sorted(f for f in (os.listdir(shipped) if os.path.isdir(shipped) else []) if f.endswith(".png") and not f.endswith(("_body.png", "_doors.png", "_doorglass.png")))
check("the cars' art", len(found), 9)
for name in found:
    w, h, rows = tool.png_read(os.path.join(shipped, name), alpha=True)
    check(name, tool.check(rows) if (w, h) == (tool.W, tool.H) else ["size"], [])
# the body masks: the cars whose paint shows outside the frame's place, each mask only over the art's own opaque pixels, never in the frame's place
masks = sorted(f for f in os.listdir(shipped) if f.endswith("_body.png"))
check("the body masks", masks, ["CZR1_body.png", "DVIPER_body.png", "F512TR_body.png", "TSUPRA_body.png"])
for name in masks:
    _, _, art = tool.png_read(os.path.join(shipped, name.replace("_body", "")), alpha=True)
    w, h, mask = tool.png_read(os.path.join(shipped, name), alpha=True)
    marked = [(x, y) for y in range(h) for x in range(w) if mask[y][x * 4 + 3]]
    check(name + " marks something", len(marked) > 500, True)
    check(name + " reaches the right join", sum(tool.FRAME_X + tool.FRAME_W <= x < tool.FRAME_X + tool.FRAME_W + 8 for x, _ in marked) >= 8, True)
    doors = os.path.join(shipped, name.replace("_body", "_doors"))
    housing = tool.png_read(doors, alpha=True)[2] if os.path.exists(doors) else art
    check(name + " only on the art", [p for p in marked if not tool.shows(art, *p) and not tool.shows(housing, *p)][:3], [])
# the door mirrors: the mirror's picture and its glass, each the art's size, the glass within the mirror's box and clear of the base art
for stem in sorted(f[:-len("_doors.png")] for f in os.listdir(shipped) if f.endswith("_doors.png")):
    art, doors, pane = [tool.png_read(os.path.join(shipped, stem + end), alpha=True)[2] for end in (".png", "_doors.png", "_doorglass.png")]
    glass = [(x, y) for y in range(tool.H) for x in range(tool.W) if pane[y][4 * x + 3] >= 128]
    check(stem + ": the door mirror has glass", len(glass) > 500, True)
    check(stem + ": the glass is in the mirror, on nothing of the dash", [p for p in glass if art[p[1]][4 * p[0] + 3]][:3], [])
    whole = [bytearray(r) for r in art]
    for y in range(tool.H):
        for x in range(tool.W):
            if doors[y][4 * x + 3]:
                whole[y][4 * x:4 * x + 4] = doors[y][4 * x:4 * x + 4]
    check(stem + ": the art with its mirror keeps the art's rules", tool.check(whole), [])
# the 911's art draws no door mirror: nothing of its picture's green paint in the side windows
_, _, art = tool.png_read(os.path.join(shipped, "P911.png"), alpha=True)
check("the 911's door mirrors", sum(art[y][4 * x + 3] > 0 and art[y][4 * x + 1] > art[y][4 * x] + 20
                                    for y in range(374, 440) for x0, x1 in ((318, 390), (1326, 1344)) for x in range(x0, x1)), 0)
# a right door mirror is glass, and the pillar and the sill round it stay: no square cut out of the dash
for stem, solid, glass in (("TRAFFC", [(1270, 350), (1262, 420), (1300, 420), (1335, 430)], [(1310, 375), (1340, 345)]),
                           ("ANSX", [(1320, 400), (1322, 434), (1340, 436)], [(1338, 400), (1340, 355)])):
    _, _, art = tool.png_read(os.path.join(shipped, stem + ".png"), alpha=True)
    check(stem + ": pillar and sill", [art[y][4 * x + 3] for x, y in solid], [255] * len(solid))
    check(stem + ": the mirror is glass", [art[y][4 * x + 3] for x, y in glass], [0] * len(glass))

sys.exit(1 if failures else 0)
