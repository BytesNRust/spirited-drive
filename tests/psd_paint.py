"""A car kit's texture repainted in one colour, as a paint program saves it: the PSD at `path` written again, its size kept, one raw layer "texture".

    psd_paint.py TEXTURE.psd R G B
"""
import struct
import sys


def paint(path, rgb):
    with open(path, "rb") as f:
        height, width = struct.unpack(">II", f.read()[14:22])
    n = width * height
    name = b"texture"
    extra = struct.pack(">II", 0, 0) + (bytes([len(name)]) + name).ljust((len(name) + 4) // 4 * 4, b"\0")
    record = struct.pack(">iiiiH", 0, 0, height, width, 3) + b"".join(struct.pack(">hI", i, 2 + n) for i in range(3))
    record += b"8BIMnorm" + bytes([255, 0, 0, 0]) + struct.pack(">I", len(extra)) + extra
    info = struct.pack(">h", 1) + record + b"".join(struct.pack(">H", 0) + bytes([c]) * n for c in rgb)
    info += b"\0" * (len(info) % 2)
    layers = struct.pack(">I", len(info)) + info + struct.pack(">I", 0)
    head = b"8BPS" + struct.pack(">H6xHIIHH", 1, 3, height, width, 8, 3) + struct.pack(">II", 0, 0) + struct.pack(">I", len(layers)) + layers
    with open(path, "wb") as f:
        f.write(head + struct.pack(">H", 0) + b"".join(bytes([c]) * n for c in rgb))


if __name__ == "__main__":
    paint(sys.argv[1], tuple(int(v) for v in sys.argv[2:5]))
