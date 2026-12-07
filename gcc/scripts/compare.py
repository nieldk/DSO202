#!/usr/bin/env python3
"""Compare the GCC build with the stock IAR DS202APP.hex.
Usage: compare.py STOCK.hex build/ds202app.hex"""
import sys

def load(p):
    """Parse Intel HEX into {addr: byte}."""
    mem, base = {}, 0
    for ln in open(p):
        ln = ln.strip()
        if not ln.startswith(":"):
            continue
        b = bytes.fromhex(ln[1:])
        n, a, t = b[0], (b[1] << 8) | b[2], b[3]
        if t == 0:
            for i in range(n):
                mem[base + a + i] = b[4 + i]
        elif t == 4:
            base = ((b[4] << 8) | b[5]) << 16
    return mem

def word(m, a):
    return sum(m.get(a + i, 0) << (8 * i) for i in range(4))

s, g = load(sys.argv[1]), load(sys.argv[2])
B = 0x08008000
print("stock: %d B, gcc: %d B" % (len(s), len(g)))
print("initial SP  stock %08x gcc %08x" % (word(s, B), word(g, B)))
print("vector table (word 1..N): index stock gcc, handler address in flash range")
bad = 0
for i in range(1, 87):
    a, b = word(s, B + 4 * i), word(g, B + 4 * i)
    ins = lambda x: B <= (x & ~1) < B + 0x35000
    st = "ok" if (a == 0) == (b == 0) and (not a or (ins(a) and ins(b) and a & 1 and b & 1)) else "DIFF"
    if a >= 0x08000000 and a < B:
        st = "ok" if a == b else "DIFF"
    if st != "ok":
        bad += 1
        print("  %2d %08x %08x %s" % (i, a, b, st))
print("vector entries with structural mismatch:", bad)
# BIOS stub targets used by the app must equal the fixed stock addresses
