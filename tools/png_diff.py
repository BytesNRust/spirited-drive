"""png_diff.py A.png B.png DIFF.png: the number of pixels at which two pictures differ (ImageMagick's `compare -metric AE`: a pixel counts when any of
its r, g, b differs at all), python standard library only (tools/rgb_image.py), so the menu comparison needs no ImageMagick.
Prints the count to stderr, as compare does (menu_compare.sh reads it there), and writes DIFF.png: the same-pixels faded, the differing ones red.
Exit 0 identical, 1 some pixels differ, 2 unreadable pictures or pictures of two sizes (then it prints a message that starts with no number)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rgb_image import Image  # noqa: E402


def diff(a, b):
    """(count, picture of the differences) of two rgb_image pictures of the same size."""
    w, h = a.size
    count = 0
    rows = []
    for ra, rb in zip(a._rows, b._rows):
        if ra == rb:
            rows.append(bytes(255 - (255 - v) * 3 // 10 for v in ra))
            continue
        out = bytearray(w * 3)
        for x in range(w):
            i = x * 3
            if ra[i:i + 3] != rb[i:i + 3]:
                count += 1
                out[i:i + 3] = b"\xff\x00\x00"
            else:
                for k in range(3):
                    out[i + k] = 255 - (255 - ra[i + k]) * 3 // 10
        rows.append(bytes(out))
    pic = type(a)(w, h, rows)
    return count, pic


def main(argv):
    if len(argv) != 4:
        print("usage: png_diff.py A.png B.png DIFF.png", file=sys.stderr)
        return 2
    try:
        a, b = Image.open(argv[1]).convert("RGB"), Image.open(argv[2]).convert("RGB")
    except (OSError, ValueError, KeyError, IndexError) as e:
        print("png_diff: cannot read a picture: %s" % e, file=sys.stderr)
        return 2
    if a.size != b.size:
        print("png_diff: the pictures are of two sizes (%dx%d and %dx%d)" % (a.size + b.size), file=sys.stderr)
        return 2
    count, pic = diff(a, b)
    pic.save_png(argv[3])
    print(count, file=sys.stderr)
    return 0 if count == 0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
