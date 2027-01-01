#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Makes editor/art/empty_car/, the car kit that New > Car copies: a box with wheels, plain textures and numbers of our own, no byte of the CD.

    gen_empty_car.py TNFS_STUDIO OUT_DIR

It writes a raw kit (the mesh tables, the banks, the specs as below), builds it with `tnfs-studio car build` and lays the built piece out again with
`car kit`, so OUT_DIR is what Studio itself writes (near.obj and far.obj in metres, to open in Blender). The layouts it follows are formats/mesh_table.h and
shpi_exchange.h; the mesh is in units of 130 to the metre, x to the car's right, y up, z forward, and a face is clockwise seen from outside."""
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

TRANSPARENT = 255
# the colours of our palettes (6 bits a channel, as a VGA palette); the rest are black
BODY, GLASS, DARK, TYRE, HUB, LAMP_RED, LAMP_WHITE, SHADE = range(1, 9)
COLOURS = {BODY: (40, 42, 46), GLASS: (10, 13, 18), DARK: (8, 8, 8), TYRE: (4, 4, 4), HUB: (36, 36, 36), LAMP_RED: (44, 2, 2), LAMP_WHITE: (60, 60, 54), SHADE: (1, 1, 1)}
PALETTE = bytes(v for i in range(256) for v in COLOURS.get(i, (0, 0, 0)))


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data.encode() if isinstance(data, str) else data)


def png(width, height, pixel):
    """an indexed PNG on PALETTE, `pixel(x, y)` the index"""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    plte = bytes((v << 2) | (v >> 4) for v in PALETTE)
    rows = b"".join(b"\0" + bytes(pixel(x, y) for x in range(width)) for y in range(height))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 3, 0, 0, 0)) + chunk(b"PLTE", plte) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


def grey_png(width, height, pixel):
    """an 8-bit grey PNG, `pixel(x, y)` the grey"""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = b"".join(b"\0" + bytes(pixel(x, y) for x in range(width)) for y in range(height))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


def disc(width, height, inner, outer):
    """a round picture: `inner` inside half the radius, `outer` to the rim, transparent beyond"""
    def pixel(x, y):
        r = math.hypot((x + 0.5) / width * 2 - 1, (y + 0.5) / height * 2 - 1)
        return inner if r < 0.55 else outer if r <= 1.0 else TRANSPARENT
    return pixel


def plain(colour):
    return lambda x, y: colour


def tyre(turn):
    """a tyre and its hub with one bar across it, turned by `turn` quarters of 45 degrees: the four make the wheel spin"""
    a = turn * math.pi / 4
    ring = disc(40, 40, HUB, TYRE)

    def pixel(x, y):
        dx, dy = (x + 0.5) / 20 - 1, (y + 0.5) / 20 - 1
        on_bar = math.hypot(dx, dy) < 0.55 and abs(dx * math.sin(a) - dy * math.cos(a)) < 0.1
        return DARK if on_bar else ring(x, y)
    return pixel


def hexname(text, size):
    return text.encode().ljust(size, b"\0").hex()


def bank(folder, entries):
    """`entries` (name, label, width, height, pixel or None for the palette) as the flat files of a bank"""
    write(folder + "/bank.tsv", "# key\tvalue\ntag\t57524150\nlead_hex\t\nsize_word\tauto\n")
    rows = ["# index\tname_hex\tlabel\ttype\tblock_size\twidth\theight\tmisc0\tmisc1\tmisc2\tmisc3\tfile\ttail_hex\tpos"]
    for i, (name, label, w, h, pixel) in enumerate(entries):
        if pixel is None:
            file = "%04d__%s.bin" % (i, label.lstrip("_"))
            write(folder + "/" + file, PALETTE)
            row = (name.hex(), label, 34, 0, 256, 3, 256)
        else:
            file = "%04d_%s.png" % (i, label)
            write(folder + "/" + file, png(w, h, pixel))
            row = (name.hex(), label, 123, 0, w, h, 0)
        rows.append("\t".join(str(v) for v in (i,) + row + (0, 0, 0, file, "", i)))
    write(folder + "/entries.tsv", "\n".join(rows) + "\n")


class Mesh:
    def __init__(self, name):
        self.name, self.v, self.uv, self.faces = name, [], [], []

    def vertex(self, p):
        self.v.append(p)
        return len(self.v) - 1

    def face(self, texture, corners, size=None, flags=None, kind=18):
        """a face on reference `texture`, its corners clockwise from outside (top left first); `size` the bitmap's, for uvs over all of it"""
        verts = [self.vertex(c) if isinstance(c, tuple) else c for c in corners]
        uvs = []
        if size is not None:
            w, h = size
            for u in [(0, 0), (w - 1, 0), (w - 1, h - 1), (0, h - 1)][:len(verts)]:
                uvs.append(len(self.uv))
                self.uv.append(u)
        self.faces.append((texture, verts, uvs, flags if flags is not None else 0x80 | len(verts), kind))
        return len(self.faces) - 1

    def write(self, folder, obj, refs, parts, groups, points, labels, real):
        names = [(label, name) for label, name in refs]
        lines = ["# ORIP mesh '%s': integer units as stored, no axis flip" % self.name, "mtllib mesh.mtl", "o " + self.name]
        lines += ["v %d %d %d" % p for p in self.v] + ["vt %d %d" % u for u in self.uv]
        material = None
        for texture, verts, uvs, _, _ in self.faces:
            m = "t%d_%s" % (texture, names[texture][1] or "_____")
            if m != material:
                lines.append("usemtl " + m)
                material = m
            lines.append("f " + " ".join("%d/%d" % (a + 1, uvs[k] + 1) if uvs else "%d" % (a + 1) for k, a in enumerate(verts)))
        write(obj, "\n".join(lines) + "\n")

        def table(which, head, rows):
            write("%s/mesh.%s.tsv" % (folder, which), "\n".join(["# " + which, ("# " if which == "header" else "") + head] + ["\t".join(str(c) for c in r) for r in rows]) + "\n")
        table("header", "offset\tname\ttype\tvalue...", [("0x008", "unknown_08", "u32", 700), ("0x014", "unknown_14", "u32", real), ("0x02c", "name", "bytes", hexname(self.name, 12)), ("0x064", "unknown_64", "u32", 0)])
        table("polygons", "row\tflags\tunknown_1\ttexture\tunknown_3\tvertex_slot\tuv_slot", [(i, f[3], f[4], f[0], 0, 8 * i + 4, 8 * i) for i, f in enumerate(self.faces)])
        table("textures", "row\tlabel\tname\tunknown_1[0]\tunknown_1[1]", [(i, hexname(label, 8), hexname(name, 4), 0x81000040, 64) for i, (label, name) in enumerate(names)])
        table("parts", "row\tname\tunknown[0]\tunknown[1]\tunknown[2]", [(i, hexname(n, 8), len(vs), 0, first) for i, (n, vs, first) in enumerate(parts)])
        table("groups", "row\tname\tunknown[0]\tunknown[1]\tunknown[2]\tunknown[3]", [(i, hexname(n, 12), first, 0, len(ps), 0) for i, (n, ps, first) in enumerate(groups)])
        table("labels", "row\tname\tpolygon", [(i, hexname(n, 8), p) for i, (n, p) in enumerate(labels)])
        table("sectionc", "row\tname\tvalue", [(i, hexname(n, 8), v) for i, (n, v) in enumerate(points)])
        lists = ["# lists: kind\tindex\tname\tvalues"]
        lists += ["part\t%d\t%s\t%s" % (i, n, " ".join(map(str, vs))) for i, (n, vs, _) in enumerate(parts)]
        lists += ["group\t%d\t%s\t%s" % (i, n, " ".join(map(str, ps))) for i, (n, ps, _) in enumerate(groups)]
        write(folder + "/mesh.lists.tsv", "\n".join(lists) + "\n")


def box(mesh, x, y0, y1, z0, z1, front, back, side, top, x_top=None, z_top=None, bottom=None):
    """a box (its top narrowed to `x_top` and `z_top`: a cabin); each face is (reference, bitmap size). The polygons made."""
    xt = x if x_top is None else x_top
    zb, zf = (z0, z1) if z_top is None else z_top
    lfl, rfl, lbl, rbl = (-x, y0, z1), (x, y0, z1), (-x, y0, z0), (x, y0, z0)   # low: left front, right front, left back, right back
    ufl, ufr, ubl, ubr = (-xt, y1, zf), (xt, y1, zf), (-xt, y1, zb), (xt, y1, zb)
    faces = [mesh.face(front[0], [ufr, ufl, lfl, rfl], front[1]), mesh.face(back[0], [ubl, ubr, rbl, lbl], back[1]),
             mesh.face(side[0], [ubr, ufr, rfl, rbl], side[1]), mesh.face(side[0], [ufl, ubl, lbl, lfl], side[1]),
             mesh.face(top[0], [ufl, ufr, ubr, ubl], top[1])]
    if bottom is not None:
        faces.append(mesh.face(bottom[0], [rfl, lfl, lbl, rbl], bottom[1]))
    return faces


# the near mesh's references: (label, the bank entry's name). A tyre reference has no name: the race shows the frames tire1..tire4 in it
TOPV, FRNT, RSID, BOTT, CIRC, SHAD, REAR_TYRES, FRONT_TYRES = range(8)
NEAR_REFS = [("", "topv"), ("", "frnt"), ("", "rsid"), ("", "bott"), ("", "circ"), ("", "shad"), ("rertires", ""), ("frntires", ""),
             ("pal", "!xxx"), ("tire1", "tyr1"), ("tire2", "tyr2"), ("tire3", "tyr3"), ("tire4", "tyr4")]
NEAR_BANK = [(b"!PAL", "_PAL", 256, 3, None), (b"topv", "topv", 128, 64, plain(BODY)),
             (b"frnt", "frnt", 64, 32, plain(BODY)), (b"bott", "bott", 64, 32, plain(DARK)), (b"circ", "circ", 8, 8, disc(8, 8, HUB, TYRE)),
             (b"shad", "shad", 4, 4, plain(SHADE)), (b"!xxx", "_xxx", 256, 3, None), (b"tyr1", "tyr1", 40, 40, tyre(0)), (b"tyr2", "tyr2", 40, 40, tyre(1)),
             (b"tyr3", "tyr3", 40, 40, tyre(2)), (b"tyr4", "tyr4", 40, 40, tyre(3)),
             # the side view: the body, its windows, and the two lamps' colours in its corners
             (b"rsid", "rsid", 264, 128, lambda x, y: LAMP_RED if x >= 248 and y < 16 else LAMP_WHITE if x >= 232 and x < 248 and y < 16 else GLASS if y < 56 and 70 < x < 190 else BODY)]
HALF_WIDTH, HALF_LENGTH, WHEEL_X, WHEEL_IN, WHEEL_TOP, WHEEL_R = 120, 280, 117, 79, 88, 45
AXLE_REAR, AXLE_FRONT = -165, 165
STEER = math.radians(32)


def lamp(mesh, u, v, x0, x1, z, front):
    """a lamp on the front or back face, its uvs a patch of the side view"""
    y0, y1 = 70, 92
    xs = (x1, x0) if front else (x0, x1)
    f = mesh.face(RSID, [(xs[0], y1, z), (xs[1], y1, z), (xs[1], y0, z), (xs[0], y0, z)], (16, 16))
    for k in mesh.faces[f][2]:
        mesh.uv[k] = (u + (mesh.uv[k][0] > 0) * 7 + 4, v + (mesh.uv[k][1] > 0) * 7 + 4)
    return f


def near_mesh():
    m = Mesh("_EMPTY")
    m.vertex((0, 45, -HALF_LENGTH - 4))   # vertex 0: the exhaust
    top, side, ends = (TOPV, (128, 64)), (RSID, (232, 128)), (FRNT, (64, 32))
    body = box(m, HALF_WIDTH, 40, 100, -HALF_LENGTH, HALF_LENGTH, ends, ends, side, top, bottom=(BOTT, (64, 32)))
    cabin = box(m, 112, 100, 162, -130, 80, (TOPV, (8, 8)), (TOPV, (8, 8)), (RSID, (232, 128)), top, x_top=92, z_top=(-95, 25))
    glass = [cabin[0], cabin[1]]
    for f in glass:   # the windscreen and the rear window: the side view's glass, so the colour is glass
        t, verts, uvs, flags, kind = m.faces[f]
        m.faces[f] = (RSID, verts, uvs, flags, kind)
        for k, u in zip(uvs, [(80, 8), (180, 8), (180, 48), (80, 48)]):
            m.uv[k] = u
    brakes = [lamp(m, 248, 0, -105, -70, -HALF_LENGTH - 1, False), lamp(m, 248, 0, 70, 105, -HALF_LENGTH - 1, False)]
    heads = [lamp(m, 232, 0, -105, -70, HALF_LENGTH + 1, True), lamp(m, 232, 0, 70, 105, HALF_LENGTH + 1, True)]
    outer, inner, corners, steered = [], [], {}, {}
    # the wheels, rear then front, right then left: an outer face (the tyre's frames) and an inner one (the hub), two vertices on the road each
    for axle, z, tyres in (("r", AXLE_REAR, REAR_TYRES), ("f", AXLE_FRONT, FRONT_TYRES)):
        for side_x, name in ((1, "r"), (-1, "l")):
            ids = []
            for x, texture, list_, kind in ((WHEEL_X * side_x, tyres, outer, 0 if side_x > 0 else 2), (WHEEL_IN * side_x, CIRC, inner, 1 if side_x > 0 else 3)):
                quad = [(x, WHEEL_TOP, z + WHEEL_R), (x, WHEEL_TOP, z - WHEEL_R), (x, -2, z - WHEEL_R), (x, -2, z + WHEEL_R)]
                vs = [m.vertex(p) for p in quad]
                list_.append(m.face(texture, vs, None, 0x8C, kind))
                ids += vs
            corners[axle + name + "0"], corners[axle + name + "1"] = ids[3], ids[2]   # ...0 ahead, ...1 behind
            if axle == "f":
                steered[name] = (ids, (WHEEL_X + WHEEL_IN) // 2 * side_x, z)
    shadows = [m.face(SHAD, [(116, 25, z), (-115, 25, z), (-115, -3, z), (116, -3, z)], None, 0x8C, k) for z, k in ((AXLE_FRONT, 1), (AXLE_REAR, 3))]
    real = len(m.v)
    parts = []
    for name, part in (("l", "left_tur"), ("r", "right_tu")):
        ids, cx, cz = steered[name]
        parts.append((part, ids, len(m.v)))
        for i in ids:   # the offsets to add at full lock: the wheel turned about its middle
            x, _, z = m.v[i]
            rx, rz = x - cx, z - cz
            m.vertex((round(rx * math.cos(STEER) - rz * math.sin(STEER) - rx), 0, round(rx * math.sin(STEER) + rz * math.cos(STEER) - rz)))
    drawn = body + cabin + brakes + heads
    groups = [("NON-SORT", [], 0), ("inside", inner + shadows, 1), ("surface", drawn, 0), ("outside", outer, 0xFFFFFFFF)]
    points = [("smok", 0)] + [(n, corners[n]) for n in ("rr1", "rr0", "rl1", "rl0", "fr1", "fr0", "fl1", "fl0")]
    # outer: rear right, rear left, front right, front left
    labels = [("bkll", brakes[0]), ("bklr", brakes[1]), ("rt_rear", outer[0]), ("lt_rear", outer[1]), ("rt_frnt", outer[2]), ("lt_frnt", outer[3])]
    return m, NEAR_REFS, parts, groups, points, labels, real


def far_mesh():
    m = Mesh("_EMPTYL")
    box(m, HALF_WIDTH, 0, 130, -HALF_LENGTH, HALF_LENGTH, (0, (64, 32)), (1, (64, 32)), (2, (128, 32)), (2, (8, 8)))
    refs = [("", "frnt"), ("", "rear"), ("", "side")]
    groups = [("NON-SORT", [], 0), ("surface", list(range(len(m.faces))), 0)]
    return m, refs, [], groups, [], [], len(m.v)


FAR_BANK = [(b"!PAL", "_PAL", 256, 3, None), (b"frnt", "frnt", 64, 32, lambda x, y: LAMP_WHITE if 8 <= y < 16 and (x < 12 or x > 51) else BODY),
            (b"rear", "rear", 64, 32, lambda x, y: LAMP_RED if 8 <= y < 16 and (x < 12 or x > 51) else BODY),
            (b"side", "side", 128, 32, lambda x, y: TYRE if y > 22 and (12 < x < 36 or 92 < x < 116) else GLASS if y < 10 and 40 < x < 88 else BODY)]


# the colour masks (core/formats/car_mask_codec.h): 0 is paint, the race repaints it in the chosen colour
PAINT, SHINE, BRAKE, HEADLIGHT, MATTE = 0, 128, 240, 248, 255
CLASS_OF = {BODY: PAINT, GLASS: SHINE, LAMP_RED: BRAKE, LAMP_WHITE: HEADLIGHT}   # the rest keep their colour


def masks(piece):
    """a mask for each body texture of the two banks, classed from the colours it is drawn with: into the piece, so that the kit's PSDs have them painted"""
    for bank_, suffix, wanted in ((NEAR_BANK, "", ("topv", "frnt", "rsid", "bott")), (FAR_BANK, "_lo", ("frnt", "rear", "side"))):
        for _, label, w, h, pixel in bank_:
            if label in wanted:
                write("%s/car_masks/XEMPTY/%s%s_mask.png" % (piece, label, suffix), grey_png(w, h, lambda x, y: CLASS_OF.get(pixel(x, y), MATTE)))
    dash = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "dash_masks", "TSUPRA", "dash_mask.png")
    with open(dash, "rb") as f:   # the dash is the donor's (dash_from=supra), and so is its mask (ours, from data/)
        write(piece + "/dash_masks/XEMPTY/dash_mask.png", f.read())


def record(rows):
    """a specs TSV: (offset, name, type, values)"""
    return "".join("0x%03x\t%s\t%s\t%s\n" % (o, n, t, "\t".join(str(v) for v in (values if isinstance(values, list) else [values]))) for o, n, t, values in rows)


def words(*values):
    return b"".join(struct.pack("<I", v & 0xFFFFFFFF) for v in values).hex()


def specs():
    """our own middle-of-the-road sports car: rear drive, six gears, 6500 rpm"""
    torque = []   # pairs (torque at this rev, the next rev), 51 points of 200 rpm from 1000
    for i in range(51):
        rpm = 1000 + 200 * i
        torque += [int(240 + 90 * max(0.0, 1 - ((rpm - 4400) / 3600.0) ** 2)) if rpm <= 6600 else max(60, 320 - (rpm - 6600) // 10), rpm + 200]
    grip = bytes(min(2 + i // 2, 118) if i < 300 else max(96, 118 - (i - 300) // 12) for i in range(512))
    i32 = lambda o, n, v: (o, n, "i32", v)
    raw = lambda o, n, h: (o, n, "bytes", h)
    rows = [i32(0x000, "mass_front", 0x03000000), i32(0x004, "mass_rear", 0x03000000), i32(0x008, "mass_total", 0x06000000), i32(0x00C, "inverse_mass_front", 80),
            i32(0x010, "inverse_mass_rear", 80), i32(0x014, "mass", 40), i32(0x018, "front_drive_share", 0), i32(0x01C, "front_brake_share", 45000), raw(0x020, "pad_020", words(0x5000)),
            i32(0x024, "centre_of_gravity_height", 30000), i32(0x028, "max_brake_force_1", 1700000), i32(0x02C, "max_brake_force_2", 1400000), raw(0x030, "pad_030", words(0xE000)), i32(0x034, "drag", 24000),
            i32(0x038, "top_speed", 4500000), i32(0x03C, "power", 52000), i32(0x040, "wheelbase", 160000), i32(0x044, "inverse_wheelbase", 25000),
            raw(0x048, "pad_048", words(0x19000, 0xA000, 0x8000)), i32(0x054, "wheel_rpm", 6500000), i32(0x058, "gear_limit", 8), i32(0x05C, "final_drive", 210000),
            raw(0x060, "pad_060", words(0x4800)), i32(0x064, "inverse_wheel_radius", 230000), i32(0x068, "gear_ratio", [-230000, 230000, 230000, 150000, 110000, 85000, 66000, 53000]),
            i32(0x088, "torque_points", 51), raw(0x08C, "pad_08c", words(0x27100000, 0x27100000, 0x4700, 0x8000, 0x8000, 0x2E00)), i32(0x0A4, "max_slip", 2000000),
            raw(0x0A8, "pad_0a8", words(45)), i32(0x0AC, "redline_rpm", 6500), i32(0x0B0, "idle_rpm", 800), i32(0x0B4, "torque_start_rpm", 1000),
            i32(0x0B8, "torque_curve", torque[:60]), raw(0x1A8, "pad_1a8", words(*(torque[60:] + [0] * (56 - len(torque[60:]))))),
            i32(0x288, "shift_rpm", [0, 0, 0, 6400, 6400, 6400, 6400, 6400, 0, 0, 256]), raw(0x2B4, "pad_2b4", words(0xF0)),
            i32(0x2B8, "drive_ratio", [256] * 6), i32(0x2D0, "inertia_factor", 0x8000), i32(0x2D4, "body_roll_factor", 9830), i32(0x2D8, "body_pitch_factor", 9830),
            i32(0x2DC, "front_friction_factor", 0x28000), i32(0x2E0, "rear_friction_factor", 0x32000), i32(0x2E4, "half_length", 282000), i32(0x2E8, "half_width", 121000),
            i32(0x2EC, "steer_assist", 1000), raw(0x2F0, "pad_2f0", words(1, 1, 2, 2)), i32(0x300, "steer_rate", 4), raw(0x304, "pad_304", words(8, 16)),
            i32(0x30C, "steer_rate_base", 144000), i32(0x310, "steer_rate_speed", 2600), i32(0x314, "steer_fast_shift", 1), i32(0x318, "steer_slow_shift", 1),
            i32(0x31C, "lateral_accel_cutoff", 0x180000), i32(0x320, "force_scale_copy", 700), i32(0x324, "force_scale_copy_inverse", 0x10000 // 700), i32(0x328, "force_scale", 700),
            i32(0x32C, "thrust_to_acc_factor", 0x10000 // 700), raw(0x330, "pad_330", words(100)), i32(0x334, "abs_equipped", 0x10000), i32(0x338, "tcs_equipped", 0x10000),
            i32(0x33C, "throttle_up", 24), i32(0x340, "throttle_down", 16), i32(0x344, "brake_up", 16), i32(0x348, "brake_up_hard", 2), i32(0x34C, "brake_down", 24),
            i32(0x350, "brake_down_hard", 8), i32(0x354, "shift_ticks", 1), i32(0x358, "rpm_fall", 300), i32(0x35C, "rpm_rise", 700), i32(0x360, "rpm_drop", 180),
            i32(0x364, "rpm_catch_up", 300), i32(0x368, "engine_brake", 20), raw(0x36C, "pad_36c", words(0x10000, 80)), raw(0x374, "grip_front", grip.hex()),
            raw(0x574, "grip_rear", grip.hex()), i32(0x774, "checksum", 0)]
    return "# our own numbers (tools/gen_empty_car.py)\n" + record(rows)


def pdn(half):
    speed = [12000 if i < 8 else max(1000, 14000 - 190 * i) for i in range(70)] + [0] * 30
    rows = [(0x000, "car_size", "i32", list(half)), (0x00C, "body_0c", "i32", 90000), (0x010, "body_10", "i32", 65536), (0x014, "bend_tolerance", "i32", 255 << 16),
            (0x018, "ai_top_speed", "i32", 65536), (0x01C, "ai_speed", "i32", speed), (0x1AC, "gear_top_speed", "i32", [1100000, 1800000, 2500000, 3300000, 4300000, 4400000]),
            (0x1C4, "rev_limit", "i32", 0x1A900000), (0x1C8, "horn", "i32", 5)]
    return "# our own numbers (tools/gen_empty_car.py)\n" + record(rows)


def half_sizes(mesh, real):
    """the body's half sizes as the race takes them from a model (car_piece.c model_halves)"""
    return [(max(p[a] for p in mesh.v[:real]) - min(p[a] for p in mesh.v[:real])) * 512 // 2 for a in range(3)]


def raw_kit(kit):
    for level, (mesh, refs, parts, groups, points, labels, real), entries in (("near", near_mesh(), NEAR_BANK), ("far", far_mesh(), FAR_BANK)):
        mesh.write("%s/art-generated/model/%s/mesh" % (kit, level), "%s/art-source/mesh/%s.obj" % (kit, level), refs, parts, groups, points, labels, real)
        bank("%s/art-generated/model/%s/bank" % (kit, level), entries)
        if level == "near":
            half = half_sizes(mesh, real)
    write(kit + "/specs/specs.tsv", specs())
    write(kit + "/specs/pdn.tsv", pdn(half))
    write(kit + "/mod.ini", "id=empty-car\nname=Empty car\nversion=0.1\ntype=car\nstem=XEMPTY\nshort_name=EMPTY\nsound_from=supra\ndash_from=supra\nabs=no\ntraction=no\n# author=   (your name, up to 48 characters)\n# description=   (what the piece is, up to 400 characters)\npaints=Silver:a8b0bc,Red:b01818,Blue:1838a0,Black:101014,Yellow:e0b020\n")
    write(kit + "/card.png", png(309, 166, plain(BODY)))


def run(*command):
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL)


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: gen_empty_car.py TNFS_STUDIO OUT_DIR")
    studio, out = sys.argv[1], sys.argv[2]
    with tempfile.TemporaryDirectory() as work:
        raw_kit(work + "/raw")
        run(studio, "car", "build", work + "/raw")
        piece = work + "/raw/build/piece"
        run(studio, "car", "card", piece, "--generic", "--force")
        masks(piece)
        run(studio, "car", "kit", piece, work + "/kit")
        shutil.rmtree(out, ignore_errors=True)
        shutil.copytree(work + "/kit", out)
    print("gen_empty_car: %s" % out)


if __name__ == "__main__":
    main()
