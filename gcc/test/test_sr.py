import sys, zipfile, struct
z = zipfile.ZipFile("/tmp/t.sr")
assert z.testzip() is None
names = z.namelist()
assert names == ["version", "metadata", "analog-1-1-1", "analog-1-2-1"], names
assert z.read("version") == b"2"
md = z.read("metadata").decode()
print(md)
n = int(sys.argv[1])
for ch, (mv, kg) in enumerate(((1000, 2044), (1000, 2011))):
    d = z.read("analog-1-%d-1" % (ch + 1))
    assert len(d) == n * 4, len(d)
    v = struct.unpack("<%df" % n, d)
    # expected: px = (s-2048)*Ak/4096, volts = px*mv/25/1000
    for i in (0, 1, 2, 3, 100, n - 1):
        s = (2048 + (i % 200) * 5 - 500) if ch == 0 else (2048 - (i % 97) * 3)
        ak = (kg * 4) // 1
        exp = ((s - 2048) * ak >> 4) * (mv if ch == 0 else 1000 * 1) / 256 / 25 / 1000
        if ch == 1:
            exp = ((s - 2048) * ak >> 4) * 1000 / 256 / 25 / 1000   # 0.1 V/div x10 probe
        assert abs(v[i] - exp) <= abs(exp) * 2e-7 + 1.5e-6, (ch, i, v[i], exp)
print("ok", n, "samples, rate line:", [l for l in md.splitlines() if l.startswith("samplerate")])
