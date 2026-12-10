#!/usr/bin/env python3
"""One-shot: move a track light file's tunnel looks from the old scale (percent of full light, row 255) to the
open-tunnel scale (percent of the open road's light, 100 = the road as outside): every Light word of a
`tunnel_look` line is multiplied by 100/255. Files already converted carry the marker line and are left alone.

usage: light_tunnel_scale.py FILE...   (rewrites each file in place; prints one line a file)
"""
import re
import sys

MARKER = "# tunnel looks: percent of the open road (light_tunnel_scale.py)"


def colour_word(w):
    return "/" in w or re.fullmatch(r"[0-9a-fA-F]{6}(:.*)?", w) is not None


def convert_line(line):
    code, hash_, comment = line.partition("#")
    words = code.split()
    if not words or words[0] != "tunnel_look":
        return line
    i = 1
    if len(words) > 2 and words[1].isdigit() and words[2].isdigit() and not colour_word(words[1]) and not colour_word(words[2]):
        i = 3   # `tunnel_look A B ...`: two whole numbers first are the nodes
    if i >= len(words) or colour_word(words[i]) or not re.fullmatch(r"\d+(\.\d+)?", words[i]):
        return line   # no Light word (lamps only)
    value = float(words[i]) * 100.0 / 255.0
    words[i] = ("%.1f" % value).rstrip("0").rstrip(".")
    indent = code[: len(code) - len(code.lstrip())]
    return indent + " ".join(words) + ("  " + hash_ + comment if hash_ else "") + ("\n" if line.endswith("\n") else "")


def main(paths):
    status = 0
    for path in paths:
        with open(path, encoding="utf-8") as f:
            lines = f.readlines()
        if any(l.strip() == MARKER for l in lines):
            print(path + ": already converted")
            continue
        out = [convert_line(l) for l in lines]
        at = 1 if out and out[0].startswith("# tnfs track light") else 0
        out.insert(at, MARKER + "\n")
        with open(path, "w", encoding="utf-8") as f:
            f.writelines(out)
        print(path + ": converted (%d tunnel_look lines)" % sum(1 for a, b in zip(lines, out[:at] + out[at + 1:]) if a != b))
    return status


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]) if len(sys.argv) > 1 else print(__doc__) or 2)
