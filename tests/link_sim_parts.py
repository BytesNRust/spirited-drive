#!/usr/bin/env python3
"""Every mutable variable test_net_link_sim keeps (its linker map, dead-stripped: only what the link flow reaches) is either swapped per machine, in its
file's LINK_NODE_PARTS table (game/frontend/link_node.h), or one the machines share on purpose, listed with its reason in tests/support/link_sim_shared.txt.
The list is exact both ways: a listed variable the binary no longer has fails too. No thread-local variable at all: the tables could not see it.

usage: link_sim_parts.py MAP SOURCE_DIR   (an ld64 map: -Wl,-dead_strip -Wl,-map,MAP)"""
import os
import re
import sys

MUTABLE = {("__DATA", "__data"), ("__DATA", "__bss"), ("__DATA", "__common")}
THREAD = re.compile(r"__thread_(vars|bss|data)")


def read_map(path):
    objects, sections, symbols, thread = {}, [], [], []
    part = None
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("# Object files:"):
                part = "objects"
                continue
            if line.startswith("# Sections:"):
                part = "sections"
                continue
            if line.startswith("# Symbols:"):
                part = "symbols"
                continue
            if line.startswith("# Dead Stripped"):
                break
            if line.startswith("#") or not line.strip():
                continue
            if part == "objects":
                m = re.match(r"\[\s*(\d+)\]\s+(.*)$", line)
                if m:
                    objects[int(m.group(1))] = m.group(2)
            elif part == "sections":
                cols = line.split()
                if len(cols) >= 4:
                    start, size = int(cols[0], 16), int(cols[1], 16)
                    if (cols[2], cols[3]) in MUTABLE:
                        sections.append((start, start + size))
                    if THREAD.search(cols[3]) and size > 0:
                        thread.append(cols[3])
            elif part == "symbols":
                m = re.match(r"(0x[0-9A-Fa-f]+)\s+(0x[0-9A-Fa-f]+)\s+\[\s*(\d+)\]\s+(\S+)$", line)
                if m:
                    symbols.append((int(m.group(1), 16), int(m.group(3)), m.group(4)))
    return objects, sections, symbols, thread


def object_name(path):
    """libtnfs_game_logic.a(net_seal.c.o) or .../net_seal.c.o -> net_seal.c"""
    m = re.search(r"\(([^)]+)\)$", path)
    base = os.path.basename(m.group(1) if m else path)
    return base[:-2] if base.endswith(".o") else base


def variable_name(symbol):
    """_name, or a function's own static _func.name: name (as the tables and the list write it)"""
    s = symbol[1:] if symbol.startswith("_") else symbol
    return s.split(".")[-1] if "." in s else s


def table_names(source_dir, source):
    """the LINK_NODE_PART names in that file (its LINK_NODE_PARTS table), if it has one"""
    for root in ("game/frontend", "game/race", "game/net", "tests/support"):
        path = os.path.join(source_dir, root, source)
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                return set(re.findall(r"LINK_NODE_PART\(\s*([A-Za-z_][A-Za-z_0-9]*)\s*\)", f.read()))
    return set()


def read_shared(path):
    shared = {}
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            cols = line.split(None, 2)
            if len(cols) < 3:
                sys.exit(f"{path}:{n}: want 'file variable reason': {line}")
            shared[(cols[0], cols[1])] = cols[2]
    return shared


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    map_path, source_dir = sys.argv[1], sys.argv[2]
    objects, sections, symbols, thread = read_map(map_path)
    if not objects or not symbols:
        sys.exit(f"{map_path}: no objects or symbols read: not an ld64 map?")
    shared = read_shared(os.path.join(source_dir, "tests/support/link_sim_shared.txt"))
    tables, seen, bad = {}, set(), []
    for address, index, symbol in symbols:
        if not any(a <= address < b for a, b in sections):
            continue
        source, name = object_name(objects.get(index, "?")), variable_name(symbol)
        if source not in tables:
            tables[source] = table_names(source_dir, source)
        if name in tables[source]:
            continue
        if (source, name) in shared:
            seen.add((source, name))
            continue
        bad.append(f"{source}: {name} is neither in the file's LINK_NODE_PARTS table nor in link_sim_shared.txt")
    for key in sorted(set(shared) - seen):
        bad.append(f"link_sim_shared.txt lists {key[0]} {key[1]}, which the binary no longer has")
    for name in thread:
        bad.append(f"a thread-local section ({name}): per-thread state the tables cannot see")
    for line in bad:
        print(line)
    print(f"{len(symbols)} symbols, {len(shared)} shared, {len(bad)} problems")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
