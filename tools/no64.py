#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""no64.py PROGRAM.elf: fails where the program's code holds a 64-bit
mulu.l/muls.l or divu.l/divs.l (Dh:Dl), which a 68060 and a ColdFire
lack (exception 61 on the FireBee stand-in: 2.08 stopped there at its
first log line, 17 Nov 2026). GCC's -m68030 divides by a constant with
one; the Makefile tunes the objects that had them for the 68020-60
(TUNE64). Run after each link: a new one names its function here.

It reads the code as objdump disassembles it, up to the read-only data
after it (the map's "*(.rodata .rodata.*)" line, PROGRAM.elf.map): an
instruction mulul, mulsl, divul or divsl with three operands (objdump's
Dl,Dh pair; mulul with two and divull/divsll are the 32-bit forms). Not
a word at a time, as until 7 Dec 2026: an address in the code such as
jsr 0x24c14 followed by the opcode 0x2400 read as a 64-bit multiply."""
import re
import subprocess
import sys

LONG = ("mulul", "mulsl", "divul", "divsl")


def operands(s):
    """the operands of an instruction, split at the commas outside ()"""
    out, depth, cur = [], 0, ""
    for ch in s:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        if ch == "," and not depth:
            out.append(cur)
            cur = ""
        else:
            cur += ch
    return out + [cur] if cur else out


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    f = sys.argv[1]
    m = re.search(r"\*\(\.rodata \.rodata\.\*\)\s*\n\s*\S*\s+0x([0-9a-f]+)", open(f + ".map").read())
    if not m:
        sys.exit("no64: no read-only data line in %s.map" % f)
    end = int(m.group(1), 16)
    dis = subprocess.run(["m68k-linux-gnu-objdump", "-d", "-j", ".text", "--stop-address=%#x" % end, f],
                         capture_output=True, text=True, check=True).stdout
    sym, at, found = None, 0, []
    for ln in dis.splitlines():
        h = re.match(r"([0-9a-f]+) <([^>]+)>:$", ln)
        if h:
            at, sym = int(h.group(1), 16), h.group(2)
            continue
        p = ln.split("\t")
        if len(p) < 3 or not p[0].strip().endswith(":"):
            continue
        ins = p[2].split(None, 1)
        if ins and ins[0] in LONG and len(ins) > 1 and len(operands(ins[1].split("<")[0].strip())) == 3:
            a = int(p[0].strip()[:-1], 16)
            found.append("%s+%#x" % (sym, a - at) if sym else hex(a))
    if found:
        print("no64: %d 64-bit multiplies or divides a 68060 and a ColdFire lack: %s (add the object to TUNE64)"
              % (len(found), ", ".join(found[:12])))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
