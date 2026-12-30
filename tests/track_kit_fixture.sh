# Sourced: a "CD track" CL with no CD (fam build, track new --generic), two stages, the dusk art in both, a light file and a mask of the port
# for stage 1. Needs $work and $studio; makes $data (the CD) and $port (the port's data) and leaves $work/p.png. Exits 77 with no python3.
png() {   # FILE R G: a 32x32 gradient when R is "-", else FILE painted one colour at its own size
    python3 - "$@" <<'PY'
import sys, zlib, struct
flat = sys.argv[2] != "-"
w, h = struct.unpack(">II", open(sys.argv[1], "rb").read()[16:24]) if flat else (32, 32)
def pixel(x, y): return (int(sys.argv[2]), int(sys.argv[3]), 90) if flat else (x * 8 % 256, y * 8 % 256, 90)
raw = b"".join(b"\x00" + b"".join(bytes(pixel(x, y)) for x in range(w)) for y in range(h))
def chunk(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
open(sys.argv[1], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
PY
}

png "$work/p.png" - - || { echo "skip: no python3"; exit 77; }
{ i=0; while [ $i -lt 10 ]; do echo "terrain $i letters=A p.png"; i=$((i + 1)); done; echo "terrain 10 letters=C p.png"; for n in ${KIT_SCENERY:-}; do echo "scenery p.png"; done; echo "horizon p.png"; } > "$work/art.txt"
"$studio" fam build "$work/art.txt" --out "$work/art.fam" >"$work/log" 2>&1 || { fail "fam build: $(cat "$work/log")"; exit 1; }
printf 'section 10\nsection 20 turn=90 grade=2\nsection 10\n' > "$work/t.trk"
"$studio" track new "$work/t.trk" --generic "$work/art.fam" --piece --id gen-test --stem GENTEST --out "$work/gen" >"$work/log" 2>&1 || { fail "track new: $(cat "$work/log")"; exit 1; }

data="$work/cd"
port="$work/port"
mkdir -p "$data/SIMDATA/MISC" "$data/SIMDATA/ETRACKFM" "$data/SIMDATA/GTRACKFM" "$data/SIMDATA/NTRACKFM" "$port/track_light" "$port/track" "$port/track_masks/CL1"
for n in 1 2; do
    cp "$work/gen/SIMDATA/MISC/GENTEST1.TRI" "$data/SIMDATA/MISC/CL$n.TRI"
    cp "$work/gen/SIMDATA/MISC/GENTEST1INFO" "$data/SIMDATA/MISC/CL${n}INFO"
    cp "$work/art.fam" "$data/SIMDATA/ETRACKFM/CL${n}_001.FAM"
    cp "$work/art.fam" "$data/SIMDATA/GTRACKFM/CL${n}_001.FAM"
    cp "$work/art.fam" "$data/SIMDATA/NTRACKFM/CL${n}_T01.FAM"
done
printf '# tnfs track light 2\ntrack CL1\ntunnel 2 3\n' > "$port/track_light/CL1.txt"
printf '# tnfs track light 2\ntrack CL1\ntunnel 2 3\ntime B\n  tunnel_look 25\n' > "$port/track_light/CL1.engine2.txt"
printf '# places\ntrack CL1\n' > "$port/track/CL1.txt"
cp "$work/p.png" "$port/track_masks/CL1/scenery_00.png"

