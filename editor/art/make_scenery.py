#!/usr/bin/env python3
"""The generic art's scenery: our own drawings (python standard library only), one PNG each, see-through where alpha is 0.
Run in this folder: python3 make_scenery.py. Their size in the world is 16 pixels a metre (core/formats/track_scenery.h).

  scenery_pine.png   64 x 128 (4 x 8 m)      scenery_rock.png  32 x 16 (2 x 1 m)
  scenery_oak.png    64 x 64  (4 x 4 m)      scenery_post.png   8 x 16 (0.5 x 1 m)
  scenery_bush.png   32 x 16  (2 x 1 m)      scenery_sign.png  32 x 32 (2 x 2 m), a bend chevron
"""
import random
import struct
import zlib

CLEAR = (0, 0, 0, 0)
TRUNK = (92, 66, 44, 255)


def picture(w, h, paint):
    """paint(x, y, noise) gives a colour or None (see-through); the noise is the same on every run."""
    rng = random.Random(w * 1000 + h)
    rows = []
    for y in range(h):
        rows.append([paint(x, y, rng.random()) or CLEAR for x in range(w)])
    return rows


def write(path, rows):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    raw = b"".join(b"\0" + b"".join(bytes(p) for p in row) for row in rows)
    head = struct.pack(">IIBBBBB", len(rows[0]), len(rows), 8, 6, 0, 0, 0)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def shade(colour, noise, spread=18):
    d = int((noise - 0.5) * 2 * spread)
    return tuple(max(0, min(255, c + d)) for c in colour) + (255,)


def pine(x, y, n):
    dx = abs(x - 31.5)
    if y >= 108:
        return TRUNK if dx < 4 else None
    tier = (y % 28) / 28.0   # four tiers of branches, each wider than the one above
    half = 4 + y * 0.22 + tier * 8
    if dx > half + (n - 0.5) * 5:
        return None
    return shade((40, 88, 52) if x < 34 else (28, 66, 40), n)


def blob(cx, cy, rx, ry, x, y, n, light, dark):
    d = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2
    if d > 1.0 + (n - 0.5) * 0.45:
        return None
    return shade(light if (x - cx) + (y - cy) < 0 else dark, n)


def oak(x, y, n):
    if y >= 42 and abs(x - 31.5) < 4:
        return TRUNK
    return blob(31.5, 24, 30, 23, x, y, n, (78, 122, 48), (50, 90, 36))


def bush(x, y, n):
    return blob(15.5, 11, 15, 10, x, y, n, (88, 126, 52), (56, 92, 40))


def rock(x, y, n):
    return blob(15.5, 14, 15, 12, x, y, n, (150, 142, 130), (100, 96, 92))


def post(x, y, n):
    if not 2 <= x <= 5:
        return None
    if 2 <= y <= 4:
        return (214, 58, 44, 255)
    return shade((228, 226, 218) if x < 4 else (184, 182, 176), n, 6)


def sign(x, y, n):
    if y >= 22:
        return (110, 110, 112, 255) if 14 <= x <= 17 else None
    if x < 1 or x > 30 or y < 1:
        return None
    k = (x + abs(y - 11)) % 12   # chevrons pointing right
    return (36, 36, 40, 255) if k < 5 else (240, 196, 32, 255)


PICTURES = (("pine", 64, 128, pine), ("oak", 64, 64, oak), ("bush", 32, 16, bush), ("rock", 32, 16, rock), ("post", 8, 16, post),
            ("sign", 32, 32, sign))

if __name__ == "__main__":
    for name, w, h, paint in PICTURES:
        write("scenery_%s.png" % name, picture(w, h, paint))
