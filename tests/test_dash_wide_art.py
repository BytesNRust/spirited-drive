#!/usr/bin/env python3
"""tools/dash_wide_art.py: a generated dash picture (flat green glass) becomes a wide dash art: glass clear, the CD frame's place blank (alpha and colour: the game makes the joins), the car's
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
    hole = {bytes(row[tool.FRAME_X * 4:(tool.FRAME_X + tool.FRAME_W) * 4]) for row in p911[tool.FRAME_Y:]}
    check("the whole hole is blank, colour too", hole, {bytes(tool.FRAME_W * 4)})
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

# the art that ships (data/dash_wide): nine cars, each with a blank hole and no colour under a clear pixel
shipped = os.path.join(here, "..", "data", "dash_wide")
found = sorted(f for f in (os.listdir(shipped) if os.path.isdir(shipped) else []) if f.endswith(".png"))
check("the cars' art", len(found), 9)
for name in found:
    w, h, rows = tool.png_read(os.path.join(shipped, name), alpha=True)
    check(name, tool.check(rows) if (w, h) == (tool.W, tool.H) else ["size"], [])

sys.exit(1 if failures else 0)
