#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""settings_test.py WORK [--depth 32]

Settings under MiNT + XaAES (ARAnyM, a 68040, EmuTOS 1.4, FreeMiNT 1.17.0, fVDI at
800x600): the dialog is one static tree that XaAES follows while it is open, so a
dialog that rewrote it in place (EMail 2.48's "PROCESS ... KILLED: MEMORY VIOLATION"
on Cancel or OK, 20 Dec 2026) would show here. Open Settings (^,), switch pages,
Cancel; open it again, switch a page, OK; quit.

Pass: EUPDATE.LOG has "quit: out of the AES" (LOG=1 in the INF), the kernel's log
has no KILLED or MEMORY VIOLATION, and common's run.py finds no CRASH.LOG.
Coordinates are the 800x600 screen's: the page tabs at x 210, Cancel and OK at y 385.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.normpath(os.path.join(HERE, "..", ".."))
work = os.path.abspath(sys.argv[1])
depth = sys.argv[sys.argv.index("--depth") + 1] if "--depth" in sys.argv else "32"

STEPS = ("wait 30; ctrl comma; wait 3; shot; click 210 250; wait 2; click 220 370; wait 2; shot; "
         "click 479 385; wait 3; shot; "
         "ctrl comma; wait 3; click 208 330; wait 2; click 575 385; wait 3; shot; "
         "ctrl q; wait 8")


def main():
    os.makedirs(work, exist_ok=True)
    inf = os.path.join(work, "eupdate.inf")
    with open(inf, "w", newline="") as f:
        f.write("[OPTIONS]\r\nLOG=1\r\n")
    b = os.path.join(TOP, "binary")
    cmd = [sys.executable, os.path.join(TOP, "common", "tests", "aranym", "run.py"), os.path.join(work, "run"),
           os.path.join(b, "eupdate.prg"), "--depth", depth, "--copy", os.path.join(b, "tls.ovl"),
           os.path.join(b, "tls060.ovl"), os.path.join(b, "cacert.pem"), os.path.join(b, "roots.dat"), inf,
           "--steps", STEPS, "--expect-in", "EUPDATE.LOG", "quit: out of the AES"]
    r = subprocess.run(cmd, cwd=TOP)
    log = open(os.path.join(work, "run", "aranym.log"), errors="replace").read()
    bad = [l for l in log.split("\n") if "KILLED" in l or "MEMORY VIOLATION" in l]
    for l in bad:
        print("FAIL the kernel: " + l)
    print("%s Settings under XaAES: pages, Cancel, OK, quit" % ("ok  " if not bad and r.returncode == 0 else "FAIL"))
    sys.exit(bool(bad) or r.returncode != 0)


if __name__ == "__main__":
    main()
