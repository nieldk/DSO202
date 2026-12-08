#!/usr/bin/env python3
"""Flash a Miniware DS202 through its DFU disk.

  1. Hold Power for 4 s to enter DFU. A disk named "DFU V3_xx_D" appears.
  2. python3 ds202flash.py ds202app.hex

Windows writes the FAT12 sectors directly (raw mode, like the LA104 dfuload).
Linux and macOS copy the hex to the DFU disk and wait until the DS202 renames
it from .hex to .rdy. Then restart the DS202.

  ds202flash.py FILE.hex                 find the DFU disk and flash it
  ds202flash.py FILE.hex --disk PATH     use this mount point or drive letter
  ds202flash.py FILE.hex --raw DEV       raw write to DEV (/dev/sdX or D:)
  ds202flash.py FILE.hex --copy          copy mode, also on Windows
  ds202flash.py --list                   show the DFU disks that are found

Raw mode is confirmed on a DS202 with DFU V3_60_D (Windows). It refuses to
write unless the disk geometry and label match what dfuload expects. Linux
needs root for it.
"""
import argparse
import os
import struct
import sys
import time

APP_BASE = 0x08008000          # DS202 APP
FLASH_END = 0x08040000         # STM32F303VC, 256 KB
SECTOR = 512
RAW_OFFSET = 0xF000
DIRENT = 32


# ---- hex file check ---------------------------------------------------------

def check_hex(path):
    """Validate Intel HEX and the address range. Returns (lowest, highest)."""
    lo, hi, base, eof = None, 0, 0, False
    with open(path, "r", encoding="ascii", errors="strict") as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            if line[0] != ":":
                raise SystemExit("%s:%d: not an Intel HEX line" % (path, n))
            raw = bytes.fromhex(line[1:])
            if sum(raw) & 0xFF:
                raise SystemExit("%s:%d: bad checksum" % (path, n))
            size, addr, kind = raw[0], (raw[1] << 8) | raw[2], raw[3]
            if kind == 0:
                a = base + addr
                lo = a if lo is None else min(lo, a)
                hi = max(hi, a + size)
            elif kind == 4:
                base = ((raw[4] << 8) | raw[5]) << 16
            elif kind == 2:
                base = ((raw[4] << 8) | raw[5]) << 4
            elif kind == 1:
                eof = True
    if lo is None or not eof:
        raise SystemExit("%s: no data or no end-of-file record" % path)
    if lo < APP_BASE or hi > FLASH_END:
        raise SystemExit("%s: addresses 0x%08X-0x%08X are outside the APP area "
                         "0x%08X-0x%08X" % (path, lo, hi, APP_BASE, FLASH_END))
    return lo, hi


# ---- finding the DFU disk ---------------------------------------------------

def is_dfu(label):
    return label.upper().replace("_", " ").startswith("DFU V")


def find_disks():
    """Return a list of (label, mount point) for mounted DFU disks."""
    found = []
    if os.name == "nt":
        import ctypes
        bits = ctypes.windll.kernel32.GetLogicalDrives()
        for i in range(26):
            if not bits & (1 << i):
                continue
            root = "%s:\\" % chr(65 + i)
            buf = ctypes.create_unicode_buffer(261)
            if ctypes.windll.kernel32.GetVolumeInformationW(
                    root, buf, 261, None, None, None, None, 0) and is_dfu(buf.value):
                found.append((buf.value, root))
    elif sys.platform == "darwin":
        base = "/Volumes"
        for name in os.listdir(base) if os.path.isdir(base) else []:
            if is_dfu(name):
                found.append((name, os.path.join(base, name)))
    else:
        try:
            with open("/proc/mounts") as f:
                for line in f:
                    mnt = line.split()[1].encode().decode("unicode_escape")
                    name = os.path.basename(mnt)
                    if is_dfu(name):
                        found.append((name, mnt))
        except OSError:
            pass
    return found


def pick_disk(arg):
    if arg:
        if os.name == "nt" and len(arg) == 2 and arg[1] == ":":
            arg += "\\"
        if not os.path.isdir(arg):
            raise SystemExit("%s is not a mounted disk" % arg)
        return arg
    disks = find_disks()
    if not disks:
        raise SystemExit("No DFU disk found. Hold Power for 4 s to enter DFU, "
                         "check that the disk is mounted, or pass --disk PATH.")
    if len(disks) > 1:
        raise SystemExit("More than one DFU disk: %s. Pass --disk PATH."
                         % ", ".join(m for _, m in disks))
    print("DFU disk: %s (%s)" % disks[0])
    return disks[0][1]


# ---- copy mode --------------------------------------------------------------

def dest_name(src):
    """8.3 name: the DFU disk is plain FAT12."""
    stem = os.path.splitext(os.path.basename(src))[0].upper()
    stem = "".join(c for c in stem if c.isalnum() or c == "_")[:8] or "DS202APP"
    return stem + ".HEX"


def listing(disk):
    try:
        return {n.upper() for n in os.listdir(disk)}
    except OSError:
        return None                    # disk gone


def copy_flash(disk, src, timeout):
    name = dest_name(src)
    stem = name[:-4]
    dst = os.path.join(disk, name)
    with open(src, "rb") as f:
        data = f.read()
    with open(dst, "wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    if hasattr(os, "sync"):
        os.sync()
    print("Copied %d bytes to %s" % (len(data), dst))
    print("Waiting for the DS202 to rename it to %s.RDY ..." % stem)
    end = time.time() + timeout
    gone = False
    while time.time() < end:
        names = listing(disk)
        if names is None:               # the unit drops off USB while it programs
            if not gone:
                print("Disk disconnected, waiting for it to come back ...")
            gone = True
            time.sleep(0.5)
            continue
        if stem + ".RDY" in names:
            print("Done. Restart the DS202.")
            return 0
        if stem + ".ERR" in names:
            print("The DS202 rejected the file (%s.ERR). Check that the hex is "
                  "for the DS202 APP." % stem, file=sys.stderr)
            return 1
        if gone:
            print("Disk is back with no %s.RDY. Files: %s" % (stem, ", ".join(sorted(names)) or "none"))
            return 2
        time.sleep(0.5)
    print("No .RDY after %d s. If the DS202 screen shows the upgrade as done, "
          "restart it." % timeout, file=sys.stderr)
    return 1


# ---- raw mode (same method as the LA104 dfuload) ----------------------------

def win_lock(fd):
    import ctypes
    import msvcrt
    h = msvcrt.get_osfhandle(fd)
    n = ctypes.c_ulong(0)
    for code, what in ((0x00090018, "lock"), (0x00090020, "dismount")):
        if not ctypes.windll.kernel32.DeviceIoControl(
                h, code, None, 0, None, 0, ctypes.byref(n), None):
            raise SystemExit("Cannot %s the volume. Close Explorer windows "
                             "and programs using the drive." % what)


def open_disk(path, tries=50):
    flags = os.O_RDWR | getattr(os, "O_BINARY", 0)
    if os.name == "nt" and len(path) == 2 and path[1] == ":":
        path = "\\\\.\\" + path.upper()
    err = None
    for _ in range(tries):
        try:
            fd = os.open(path, flags)
            if os.name == "nt" and path.startswith("\\\\.\\"):
                win_lock(fd)
            return fd
        except OSError as e:
            err = e
            time.sleep(0.05)
    raise SystemExit("Failed to open '%s': %s" % (path, err))


def read_at(fd, off, size):
    start = off - off % SECTOR
    end = -(-(off + size) // SECTOR) * SECTOR
    os.lseek(fd, start, os.SEEK_SET)
    buf = b""
    while len(buf) < end - start:
        chunk = os.read(fd, end - start - len(buf))
        if not chunk:
            break
        buf += chunk
    if len(buf) < end - start:
        raise IOError("short read at 0x%x" % off)
    return buf[off - start:off - start + size]


def write_at(fd, off, data):
    start = off - off % SECTOR
    end = -(-(off + len(data)) // SECTOR) * SECTOR
    buf = bytearray(read_at(fd, start, end - start))
    buf[off - start:off - start + len(data)] = data
    os.lseek(fd, start, os.SEEK_SET)
    if os.write(fd, bytes(buf)) != len(buf):
        raise IOError("short write at 0x%x" % off)


def raw_flash(dev, src):
    fd = open_disk(dev)
    try:
        s = read_at(fd, 0, SECTOR)
        if not (s[0] == 0xE9 or (s[0] == 0xEB and s[2] == 0x90)):
            raise SystemExit("Not a FAT boot sector")
        bps, spc, res, fats, rootents, sectors, _m, fatsecs = struct.unpack_from(
            "<HBHBHHBH", s, 11)
        if bps != 512 or spc != 1 or sectors not in (4096, 1024):
            raise SystemExit("Geometry %d/%d/%d is not what dfuload expects, "
                             "use copy mode" % (bps, spc, sectors))
        root = bps * (res + fats * fatsecs)
        label = read_at(fd, root, DIRENT)[:8]
        if not is_dfu(label.decode("ascii", "replace")):
            raise SystemExit("Unsupported label %r, use copy mode" % label)
        slot = None
        for i in range(rootents):
            if read_at(fd, root + i * DIRENT, 1)[0] == 0:
                slot = root + i * DIRENT
                break
        if slot is None:
            raise SystemExit("No empty directory entry")
        with open(src, "rb") as f:
            data = f.read()
        for i in range(0, len(data), 4 * SECTOR):
            write_at(fd, RAW_OFFSET + i, data[i:i + 4 * SECTOR])
            sys.stdout.write(".")
            sys.stdout.flush()
        ent = bytearray(DIRENT)
        ent[0:8] = b"A       "
        ent[8:11] = b"HEX"
        ent[11] = 0x20
        struct.pack_into("<H", ent, 26, 1)
        write_at(fd, slot, bytes(ent))
        print("\nWrote %d bytes. Restart the DS202 when it shows the upgrade "
              "as done." % len(data))
    finally:
        os.close(fd)
    return 0


def main(argv):
    ap = argparse.ArgumentParser(description="Flash a Miniware DS202 APP hex.")
    ap.add_argument("hex", nargs="?", help="APP hex file")
    ap.add_argument("--disk", help="mount point or drive letter of the DFU disk")
    ap.add_argument("--raw", metavar="DEV", help="raw FAT12 write (default on Windows)")
    ap.add_argument("--copy", action="store_true", help="copy mode instead of raw on Windows")
    ap.add_argument("--list", action="store_true", help="list DFU disks and exit")
    ap.add_argument("--timeout", type=int, default=30, help="seconds to wait for .RDY")
    a = ap.parse_args(argv[1:])
    if a.list:
        for label, mnt in find_disks():
            print("%s  %s" % (label, mnt))
        return 0
    if not a.hex:
        ap.error("hex file required")
    lo, hi = check_hex(a.hex)
    print("%s: 0x%08X-0x%08X, %d bytes of code" % (a.hex, lo, hi, hi - lo))
    if a.raw and a.copy:
        ap.error("--raw and --copy exclude each other")
    if a.raw:
        return raw_flash(a.raw, a.hex)
    disk = pick_disk(a.disk)
    if os.name == "nt" and not a.copy:
        return raw_flash(disk.rstrip("\\"), a.hex)
    return copy_flash(disk, a.hex, a.timeout)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
