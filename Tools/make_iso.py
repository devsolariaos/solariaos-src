#!/usr/bin/env python3
"""Builds a bootable ISO9660 image (El Torito, 1.44 MB floppy emulation) around SolariaOS.img.
Usage: make_iso.py SolariaOS.img out.iso [extra files as ISOPATH=hostfile ...]
BIOS emulates a floppy drive from the image, so the normal boot sector works unchanged."""
import struct, sys, datetime

SEC = 2048
img = open(sys.argv[1], "rb").read()
assert len(img) == 1474560, "image must be a 1.44 MB floppy image"
files = {"BOOT/SOLARIA.IMG": img}
for a in sys.argv[3:]:
    p, h = a.split("=", 1)
    files[p.upper()] = open(h, "rb").read()

def both32(v): return struct.pack("<I", v) + struct.pack(">I", v)
def both16(v): return struct.pack("<H", v) + struct.pack(">H", v)
def pad(b, n): return b + b"\0" * (-len(b) % n)
def iso_name(n, is_dir):
    return n if is_dir else (n + ";1")

now = datetime.datetime(2026, 12, 13, 12, 0, 0)
def dir_date():
    return bytes([now.year - 1900, now.month, now.day, now.hour, now.minute, now.second, 0])

# ---- directory tree ----
tree = {"": {"dirs": set(), "files": []}}
for path in files:
    parts = path.split("/")
    cur = ""
    for d in parts[:-1]:
        nxt = (cur + "/" + d) if cur else d
        tree.setdefault(nxt, {"dirs": set(), "files": []})
        tree[cur]["dirs"].add(d)
        cur = nxt
    tree[cur]["files"].append((parts[-1], path))
dirs = sorted(tree.keys(), key=lambda d: (d.count("/") if d else -1, d))   # root first, breadth-first

def rec(name_bytes, lba, size, is_dir):
    n = len(name_bytes)
    l = 33 + n
    l += l % 2
    r = struct.pack("<BB", l, 0) + both32(lba) + both32(size) + dir_date()
    r += struct.pack("<BBB", 2 if is_dir else 0, 0, 0) + both16(1) + struct.pack("<B", n) + name_bytes
    return pad(r, 2) if len(r) % 2 else r

# ---- layout ----
LBA_PVD, LBA_BRD, LBA_TERM, LBA_CAT, LBA_PTL, LBA_PTM = 16, 17, 18, 19, 20, 21
cur = 22
dir_lba = {}
for d in dirs:
    dir_lba[d] = cur; cur += 1
file_lba = {}
for path, data in files.items():
    file_lba[path] = cur
    cur += (len(data) + SEC - 1) // SEC
total = cur

# ---- directories ----
dir_data = {}
for d in dirs:
    parent = d.rsplit("/", 1)[0] if "/" in d else ""
    ents = [("." , dir_lba[d], SEC, True, b"\0"), ("..", dir_lba[parent if d else d], SEC, True, b"\1")]
    items = []
    for sub in tree[d]["dirs"]:
        full = (d + "/" + sub) if d else sub
        items.append((sub, rec(sub.encode(), dir_lba[full], SEC, True)))
    for fn, full in tree[d]["files"]:
        items.append((fn, rec(iso_name(fn, False).encode(), file_lba[full], len(files[full]), False)))
    blob = rec(b"\0", dir_lba[d], SEC, True) + rec(b"\1", dir_lba[parent if d else d], SEC, True)
    for _, r in sorted(items):
        blob += r
    assert len(blob) <= SEC
    dir_data[d] = pad(blob, SEC)

# ---- path tables ----
order = dirs
num = {d: i + 1 for i, d in enumerate(order)}
def path_table(big):
    out = b""
    for d in order:
        name = d.rsplit("/", 1)[-1].encode() if d else b"\0"
        par = d.rsplit("/", 1)[0] if "/" in d else ""
        pn = num[par] if d else 1
        e = struct.pack("<BB", len(name), 0)
        e += struct.pack(">I" if big else "<I", dir_lba[d])
        e += struct.pack(">H" if big else "<H", pn) + name
        out += pad(e, 2)
    return out
ptl, ptm = path_table(False), path_table(True)

# ---- volume descriptors ----
def a(s, n): return s.encode().ljust(n)[:n]
d17 = lambda s: s.encode() + b"\0"
pvd = struct.pack("<B", 1) + b"CD001" + b"\1" + b"\0"
pvd += a("SOLARIAOS", 32) + a("SOLARIAOS", 32) + b"\0" * 8 + both32(total) + b"\0" * 32
pvd += both16(1) + both16(1) + both16(SEC) + both32(len(ptl))
pvd += struct.pack("<I", LBA_PTL) + struct.pack("<I", 0) + struct.pack(">I", LBA_PTM) + struct.pack(">I", 0)
pvd += rec(b"\0", dir_lba[""], SEC, True)
pvd += a("", 128) + a("", 128) + a("", 128) + a("SOLARIAOS", 128) + a("", 37) * 3
pvd += d17("2026121312000000") + d17("2026121312000000") + d17("0000000000000000") + d17("2026121312000000")
pvd += b"\1" + b"\0"
pvd = pad(pvd, SEC)
assert len(pvd) == SEC

brd = struct.pack("<B", 0) + b"CD001" + b"\1" + a("EL TORITO SPECIFICATION", 32) + b"\0" * 32
brd += struct.pack("<I", LBA_CAT)
brd = pad(brd, SEC)
term = pad(struct.pack("<B", 255) + b"CD001" + b"\1", SEC)

# ---- El Torito boot catalog ----
val = struct.pack("<BBH", 1, 0, 0) + a("SOLARIAOS", 24) + struct.pack("<H", 0) + b"\x55\xAA"
words = struct.unpack("<16H", val)
chk = (-sum(words)) & 0xFFFF
val = val[:28] + struct.pack("<H", chk) + b"\x55\xAA"
assert sum(struct.unpack("<16H", val)) & 0xFFFF == 0
entry = struct.pack("<BBHBBHI", 0x88, 2, 0, 0, 0, 1, file_lba["BOOT/SOLARIA.IMG"]) + b"\0" * 20
cat = pad(val + entry, SEC)

# ---- write ----
out = bytearray(b"\0" * (SEC * total))
def put(lba, blob): out[lba * SEC: lba * SEC + len(blob)] = blob
put(LBA_PVD, pvd); put(LBA_BRD, brd); put(LBA_TERM, term); put(LBA_CAT, cat)
put(LBA_PTL, ptl); put(LBA_PTM, ptm)
for d in dirs: put(dir_lba[d], dir_data[d])
for p, data in files.items(): put(file_lba[p], data)
open(sys.argv[2], "wb").write(out)
print("wrote %s (%d sectors)" % (sys.argv[2], total))
