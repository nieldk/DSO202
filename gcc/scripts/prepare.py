#!/usr/bin/env python3
"""Generate GCC inputs from a local checkout of the DS202 APP 1.37 tree.

usage: prepare.py SRC OUT
SRC: path to DS202-APP-1.37 (nieldk/DS202-APP-1.37, not part of this repo)
OUT: output directory for generated files
"""
import os, re, sys

src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)


def read(path):
    return open(path, encoding="latin1").read().replace("\r", "")


def convert_display(text):
    res = [".syntax unified", ".thumb", ".cpu cortex-m4", ".fpu fpv4-sp-d16"]
    for line in text.split("\n"):
        code, sep, cmt = line.partition(";")
        cmt = ("@" + cmt) if sep else ""
        c = code.rstrip()
        st = c.strip()
        if not st:
            res.append(cmt)
            continue
        if st.startswith("RSEG"):
            res += ['.section .text.view,"ax",%progbits', ".balign 8"]
            continue
        if st in ("PRESERVE8", "END"):
            continue
        m = re.match(r"(IMPORT|EXTERN)\s+(\w+)$", st)
        if m:
            res.append(".extern " + m.group(2))
            continue
        m = re.match(r"EXPORT\s+(\w+)$", st)
        if m:
            res.append(".global " + m.group(1))
            continue
        m = re.match(r"^(\w+)\s*=\s*(.+)$", c)
        if m and not c[0].isspace():
            res.append(".equ %s, %s %s" % (m.group(1), m.group(2), cmt))
            continue
        m = re.match(r"^(\w+)\s*$", c)
        if m and not c[0].isspace():
            res.append(".thumb_func")
            res.append(m.group(1) + ": " + cmt)
            continue
        res.append(c + cmt)
    lines, i, n, fixed = [], 0, 0, []
    while i < len(res):
        if (re.match(r"\s*ITT\s+EQ\s*$", res[i]) and i + 2 < len(res)
                and re.match(r"\s*BLEQ\s+\w+", res[i + 1])
                and re.match(r"\s*BEQ\s+\w+", res[i + 2])):
            x = res[i + 1].split()[1]
            y = res[i + 2].split()[1]
            x = re.sub(r"@.*", "", x)
            y = re.sub(r"@.*", "", y)
            fixed += ["    BNE     .Lskip%d" % n, "    BL      " + x,
                      "    B       " + y, ".Lskip%d:" % n]
            n += 1
            i += 3
        else:
            fixed.append(res[i])
            i += 1
    text = "\n".join(fixed)
    text = re.sub(
        r"^(\s*)(ADD|SUB)(EQ|NE|CS|CC|HI|LS|GE|LT|GT|LE|MI|PL)(\s+R\d+,\s*R\d+,\s*#(?:C_BUF|A_BUF|B_BUF|P_BUF|P_TAB))",
        r"\1\2W\3\4", text, flags=re.M)
    return text + "\n"


def gen_startup(text):
    dcd, started = [], False
    for l in text.split("\n"):
        if l.strip().startswith("__vector_table"):
            started = True
            continue
        if not started:
            continue
        if "DFU" in l and "//" in l:
            break
        m = re.match(r"\s*DCD\s+(\S+)", l)
        if m:
            dcd.append(m.group(1))
    names = []
    alias = {}
    if os.environ.get("FAULT") == "1":     # fault reporter in dec_ui.c
        alias = {n: "dso_" + n for n in ("HardFault_Handler", "MemManage_Handler",
                                          "BusFault_Handler", "UsageFault_Handler")}
    o = [".syntax unified", ".cpu cortex-m4", ".fpu fpv4-sp-d16", ".thumb", "",
         '.section .isr_vector,"a",%progbits', ".global __vector_table",
         "__vector_table:"]
    for d in dcd:
        if d == "sfe(CSTACK)":
            o.append("    .word _estack")
        else:
            o.append("    .word " + alias.get(d, d))
            if d not in ("0", "Reset_Handler") and d not in names:
                names.append(d)
    o += ["", '.section .text.startup,"ax",%progbits', ".thumb_func",
          ".global Reset_Handler", ".type Reset_Handler,%function",
          "Reset_Handler:",
          "    ldr r0, =0xE000ED88", "    ldr r1, [r0]", "    orr r1, r1, #0xF00000",
          "    str r1, [r0]", "    dsb", "    isb",
          "    ldr r0, =_sdata", "    ldr r1, =_edata", "    ldr r2, =_sidata",
          "1:  cmp r0, r1", "    bcs 2f", "    ldr r3, [r2], #4",
          "    str r3, [r0], #4", "    b 1b",
          "2:  ldr r0, =_sbss", "    ldr r1, =_ebss", "    movs r2, #0",
          "3:  cmp r0, r1", "    bcs 4f", "    str r2, [r0], #4", "    b 3b",
          "4:  ldr r0, =SystemInit", "    blx r0", "    ldr r0, =main",
          "    bx r0", "", ".thumb_func", "Default_Handler:",
          "    b Default_Handler", ""]
    for n in names:
        o += [".weak " + n, ".thumb_set " + n + ", Default_Handler"]
    return "\n".join(o) + "\n"


def gen_bios(text):
    ents = re.findall(r"EXPORT\s+(\w+)\s*\n\w+\s*\n\s*B\.W\s+(0x[0-9A-Fa-f]+)", text)
    o = [".syntax unified", ".thumb", '.section .text.bios,"ax",%progbits']
    for n, a in ents:
        o += [".thumb_func", ".global " + n, n + ":",
              "    ldr.w pc, =" + hex(int(a, 16) | 1), ""]  # IP must survive: Display.S keeps R12
    o.append(".ltorg")
    return "\n".join(o) + "\n"


def mkshim(shim):
    os.makedirs(shim, exist_ok=True)
    allf = {}
    for d, _, fs in os.walk(src):
        for f in fs:
            if f.lower().endswith(".h"):
                allf.setdefault(f.lower(), []).append(os.path.join(d, f))
    need = set()
    for d, _, fs in os.walk(src):
        for f in fs:
            if f.endswith((".c", ".h", ".s", ".S")):
                for l in open(os.path.join(d, f), encoding="latin1", errors="replace"):
                    m = re.match(r'\s*#\s*include\s*[<"]([^>"]+)[>"]', l)
                    if m:
                        need.add(m.group(1).replace("\\", "/"))
    for inc in sorted(need):
        base = os.path.basename(inc)
        c = allf.get(base.lower())
        link = os.path.join(shim, base)
        if c and not os.path.lexists(link):
            os.symlink(os.path.abspath(c[0]), link)
    open(os.path.join(shim, "Math.h"), "w").write("#include_next <math.h>\n")
    open(os.path.join(shim, "stdio.h"), "w").write(
        "#define FILE LIBC_FILE\n#include_next <stdio.h>\n#undef FILE\n")


s = os.path.join(src, "ALL", "Src")
open(os.path.join(out, "Display.S"), "w", encoding="utf-8").write(
    convert_display(read(os.path.join(s, "Display.s"))))
open(os.path.join(out, "startup.S"), "w").write(gen_startup(read(os.path.join(s, "Startup.s"))))
open(os.path.join(out, "dfu_bios.S"), "w").write(gen_bios(read(os.path.join(s, "DFU_Bios.s"))))
mkshim(os.path.join(out, "inc_shim"))

# Default capture depth (index into DEPTH: 0..3 = 1K..8K). The stock default
# is 2 (4K). Menu.c is copied with the default changed in both value tables.
d = os.environ.get("DEPTH_IDX", "3")
m = read(os.path.join(s, "Menu.c"))
m, k = re.subn(r"(\n\s*0,\s+)2(,\s+0,\s+0,\s+//\s*Win\s+POSI\s*\|DEPTH\| EN\s*\n)",
               lambda x: x.group(1) + d + x.group(2), m)
assert k == 2, "depth default not found in Menu.c (%d)" % k

# STYLE=1: popups, dialogs and the right menu use the dark look of the
# decoder popup (DAR background, WHT text). Stock is white boxes and bars.
style = os.environ.get("STYLE", "1") == "1"
if style:
    m, k = re.subn(r"PopColor\(WHT,\s*DAR\)", "PopColor(DAR, WHT)", m)
    assert k == 3, "popup colors not found in Menu.c (%d)" % k
    m, k = re.subn(r"if\(menu\.menu_index\[menu\.current\]==n\)Background=GRN;\s*else\s+Background=WHT;\s*Foreground=BLK;",
                   "if(menu.menu_index[menu.current]==n){ Background=GRN; Foreground=BLK; }\n      else { Background=DAR; Foreground=WHT; }", m)
    assert k == 1, "menu row colors not found in Menu.c (%d)" % k
    m, k = re.subn(r'Pop_STR\(Px,Py,INV, " No "\)', 'Pop_STR6x8(Px,Py,INV, " No ")', m)
    assert k == 1, "No label not found in Menu.c (%d)" % k
# SRSAVE=1: the .CSV save entry writes a PulseView .SR file (same label width)
if os.environ.get("SRSAVE", "1") == "1":
    for a, b in (('"Save File  .CSV"', '"Save File  .SR "'), ('"Save   .CSV "', '"Save   .SR  "')):
        assert m.count(a) == 1, "label %s not found in Menu.c" % a
        m = m.replace(a, b)
open(os.path.join(out, "Menu.c"), "w", encoding="latin1").write(m)

# Experimental FAST20=1: sample timer for 20 us/div at PSC 2 (2.48 MHz) instead
# of PSC 4 (1.24 MHz). Process.c is copied with the fifth PSC entry changed.
if os.environ.get("FAST20") == "1":
    m = read(os.path.join(s, "Process.c"))
    m, k = re.subn(r"(uc16 PSC\[\]\s*=\{\s*2 ,\s+2 ,\s+2 ,\s+2 ,\s+)4( ,)", r"\g<1>2\2", m)
    assert k == 1, "PSC table not found in Process.c (%d)" % k
    open(os.path.join(out, "Process.c"), "w", encoding="latin1").write(m)

# SLOT=B: the stock APP2 variant (vector table 0x20000, .PA2 parameter file,
# APP2 title). Main.c, Files.c and Draw.c are copied with the slot selected.
slot_b = os.environ.get("SLOT", "A") == "B"


def slot(m):
    m, k1 = re.subn(r"defined\s*\(APP1\)", "0", m)
    m, k2 = re.subn(r"defined\s*\(APP2\)", "1", m)
    return m, k1, k2


if slot_b:
    for name, n in (("Main.c", 2), ("Files.c", 8), ("Draw.c", 1)):
        m = read(os.path.join(s, name))
        m, k1, k2 = slot(m)
        assert k1 == k2 == n, "APP slot switches not found in %s (%d %d)" % (name, k1, k2)
        if name == "Draw.c" and style:
            m, k = re.subn(r"PopColor\(WHT,\s*DAR\)", "PopColor(DAR, WHT)", m)
            assert k == 4, "popup colors not found in Draw.c (%d)" % k
        open(os.path.join(out, name), "w", encoding="latin1").write(m)
elif style:
    m = read(os.path.join(s, "Draw.c"))
    m, k = re.subn(r"PopColor\(WHT,\s*DAR\)", "PopColor(DAR, WHT)", m)
    assert k == 4, "popup colors not found in Draw.c (%d)" % k
    open(os.path.join(out, "Draw.c"), "w", encoding="latin1").write(m)
