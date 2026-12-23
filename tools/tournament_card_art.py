#!/usr/bin/env python3
"""Draws data/tournament_cards/<id>.png, the pictures of the game's own tournaments (284x117, our own art: shapes only).
The name is painted by the game at the foot, on the left, as on the CD's cards; no frame: the highlight is the game's. Usage: tournament_card_art.py [OUT_DIR]"""
import math
import random
import struct
import sys
import zlib
from pathlib import Path

W, H, S = 284, 117, 3   # drawn S times larger and averaged down: smooth edges


def mix(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def ramp(stops, t):
    for (p0, c0), (p1, c1) in zip(stops, stops[1:]):
        if t <= p1:
            return mix(c0, c1, (t - p0) / (p1 - p0))
    return stops[-1][1]


def circuit_masters(x, y, _):
    """A chequered flag in the wind over a red night, the kerb of a bend under it."""
    c = ramp([(0, (30, 4, 6)), (0.6, (120, 14, 14)), (1, (190, 60, 20))], y / H)
    wave = 9 * math.sin(x / 31.0) + 3 * math.sin(x / 13.0 + 1)
    u, v = (x - 96) / 17.0, (y - 34 - wave) / 15.0
    if 0 <= u < 10 and 0 <= v < 4:
        light = 0.72 + 0.28 * math.cos(x / 31.0)
        white = (int(u) + int(v)) % 2 == 0
        base = (235, 232, 220) if white else (18, 16, 18)
        c = mix(c, tuple(k * light for k in base), 0.55 + 0.45 * min(1, u / 3))
    # the bend: asphalt under a red and white kerb
    d = math.hypot(x - 40, (y - 190) * 1.25)
    if d < 122:
        c = (34, 30, 34)
        if d > 112:
            c = (220, 30, 30) if int(math.atan2(y - 190, x - 40) * 22) % 2 else (235, 235, 225)
        elif 66 < d < 68:
            c = (200, 190, 150)
    return c


def dust_devil_rally(x, y, rnd):
    """A desert at sunset: mesas, a dirt road and a dust devil."""
    c = ramp([(0, (46, 14, 30)), (0.35, (150, 44, 28)), (0.62, (240, 150, 40))], y / H)
    if math.hypot(x - 212, y - 68) < 20:
        c = (255, 214, 90)
    for x0, x1, top in ((-20, 58, 52), (66, 98, 62), (228, 300, 56)):
        slope = max(0, y - top) * 0.35
        if y >= top and x0 - slope < x < x1 + slope and y < 82:
            c = (92, 30, 26)
    if y >= 76:
        c = ramp([(0, (150, 70, 30)), (1, (84, 36, 20))], (y - 76) / 41.0)
        half = 6 + (y - 76) * 1.9
        centre = 176 - (y - 76) * 0.9 + 14 * math.sin((y - 76) / 12.0)
        if abs(x - centre) < half:
            c = mix(c, (206, 140, 74), 0.7)
    # the devil: stacked turns, wider as it climbs
    if 32 <= y < 98:
        t = (98 - y) / 66.0
        centre = 112 + 11 * math.sin(t * 5.2)
        half = 4 + 30 * t * t
        k = abs(x - centre) / half
        if k < 1:
            turn = 0.5 + 0.5 * math.sin(y * 0.85 + (x - centre) / half * 2.4)
            alpha = (1 - k * k) * (0.35 + 0.6 * turn) * (1 - 0.45 * t)
            c = mix(c, (250, 205, 140), alpha)
    return tuple(k + rnd for k in c)


def midnight_cup(x, y, _):
    """A city at night under a moon, the road running to it."""
    c = ramp([(0, (4, 6, 22)), (0.7, (26, 36, 86))], y / H)
    if math.hypot(x - 236, y - 36) < 13 and math.hypot(x - 230, y - 32) > 12:
        c = (236, 232, 200)
    random.seed(int(x // 5) * 7919 + int(y // 5))
    if y < 50 and random.random() < 0.035 and int(x) % 5 == 2 and int(y) % 5 == 2:
        c = (200, 205, 230)
    horizon = 82
    random.seed(int(x // 19))
    top = horizon - 12 - random.random() * 28
    lit = random.random()
    if top <= y < horizon:
        c = (12, 14, 34) if lit < 0.5 else (18, 20, 44)
        random.seed(int(x // 5) * 131 + int(y // 6))
        if x % 5 > 2.2 and y % 6 > 3 and y > top + 2 and random.random() < 0.3:
            c = (246, 196, 74)
    if y >= horizon:
        depth = (y - horizon) / float(H - horizon)
        c = (10, 10, 20)
        half = 5 + depth * 120
        off = x - 142
        if abs(off) < half:
            c = (30, 30, 44)
            if abs(abs(off) - half * 0.92) < 0.6 + depth * 1.6:
                c = (206, 206, 214)
            if abs(off) < 0.4 + depth * 2.6 and int(1.0 / (depth + 0.12) * 5) % 2 == 0:
                c = (246, 196, 74)
        else:
            c = mix(c, (150, 30, 30), 0.5 if abs(abs(off) - half - 4 - depth * 6) < depth * 2 else 0)
    return c


def png(rgb):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    rows = b"".join(b"\0" + rgb[y * W * 3:(y + 1) * W * 3] for y in range(H))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def draw(scene):
    noise = random.Random(1996)
    out = bytearray()
    for y in range(H):
        for x in range(W):
            grain = noise.uniform(-7, 7)
            total = [0.0, 0.0, 0.0]
            for j in range(S):
                for i in range(S):
                    c = scene(x + (i + 0.5) / S, y + (j + 0.5) / S, grain)
                    for k in range(3):
                        total[k] += c[k]
            for k in range(3):
                v = total[k] / (S * S) * (1 - 0.6 * max(0.0, min(1.0, (y - 88) / 10.0)))   # quiet under the name
                out.append(max(0, min(255, int(v + 0.5))))
    return bytes(out)


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "data" / "tournament_cards"
    out.mkdir(parents=True, exist_ok=True)
    for name, scene in (("circuit-masters", circuit_masters), ("dust-devil-rally", dust_devil_rally), ("midnight-cup", midnight_cup)):
        (out / (name + ".png")).write_bytes(png(draw(scene)))
        print(out / (name + ".png"))


if __name__ == "__main__":
    main()
