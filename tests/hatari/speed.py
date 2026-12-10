#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""The speed rig (the guidelines' "Speed: the stock machines set it"):
build/prof/eupdate.prg (make prof: -DAES_PROFILE=20) on a stock Falcon,
the longest stretch between event calls of each thing the user does,
from the AESGAP lines on the emulator's console. Fails when one is over
its time.

    make prof && speed.py WORK [MACHINE]     (MACHINE: the reference configuration)

By default the reference configuration (decided 10 Nov 2026): machines.ERZ_MACHINE,
a stock Falcon with TOS 4.04 and NVDI in 256 colours (erz_env()); where this
computer has no TOS images or NVDI, the same machine on EmuTOS, a stand-in
(common/tools/machines.py says which). Falcon-4:16 for a drawing change. The check and the
downloads are timed by family_test.py with PRG=build/prof/eupdate.prg.
"""
import os
import re
import shutil
import sys
import time

import rig
from rig import K
from machines import ci_path, ERZ_MACHINE, erz_env   # ci_path: EUpdate writes lowercase names (6.6)

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.normpath(os.path.join(HERE, "..", ".."))
work = os.path.abspath(sys.argv[1])
spec = sys.argv[2] if len(sys.argv) > 2 else ERZ_MACHINE
if spec == ERZ_MACHINE:
    os.environ.update(erz_env())
NREPOS = int(os.environ.get("NREPOS", "40"))   # another number moves the start against the 5 ms clock
fails = 0
results = []


def drive_c():
    hd = os.path.join(work, "hd")
    os.makedirs(hd, exist_ok=True)
    shutil.copy(os.path.join(TOP, "build", "prof", "eupdate.prg"), hd)
    for f in ("tls.ovl", "cacert.pem", "roots.dat"):
        shutil.copy(os.path.join(TOP, "binary", f), hd)
    # more repositories than the window shows, as they are after a check
    with open(os.path.join(hd, "eupdate.inf"), "w", newline="") as f:
        f.write("[OPTIONS]\r\nNATFEATS=1\r\nCHECK=0\r\nLOG=1\r\nAPIBASE=http://127.0.0.1:1\r\nFOLDER=C:\\NET\r\n")
        for i in range(NREPOS):
            f.write("[REPO]\r\nREPO=whomper/Repo%02d\r\nFOLDER=C:\\NET\\REPO%02d\r\nUNZIP=1\r\n"
                    "HAVE=v1.%d\r\nHAVEDATE=2026-10-01\r\nLATEST=v1.%d\r\nLATESTDATE=2026-10-20\r\n" %
                    (i, i, i, i + i % 3))
    return hd


# where things are on the 640x480 screen: EUpdate's window full size,
# the Following pane's slider the AES's at the right
ARROW_DOWN = (628, 445)
TRACK = (628, 400)
DESK = (40, 9)
ABOUT = (60, 27)
REST = (300, 420)            # an empty part of the Find pane: no tip
ST = spec.startswith("ST")   # an 8 MHz ST (through the Gateway, 29 Nov 2026)
if ST and spec.endswith(":mono"):      # 640x400: the window's arrow and track lower down
    ARROW_DOWN = (628, 372)
    TRACK = (628, 300)
    REST = (300, 330)
# the guidelines' Speed: on an 8 MHz ST a dialog over half the screen (Settings) 300 ms
BIG_DIALOG = 300 if ST else 150
# accepted rows: the About box on ST:mono at 160 ms against its 150
# (decided 10 Dec 2026; the same in 2.21, no speed round)
ABOUT_LIMIT = 160 if spec == "ST:mono" else 150


class Console:
    """the AESGAP lines Hatari has written since the last look"""

    def __init__(self, path):
        self.path, self.at = path, 0

    def lines(self):
        with open(self.path, errors="replace") as f:
            f.seek(self.at)
            text = f.read()
            self.at = f.tell()
        return text.split("\n")

    def gaps(self, lines=None):
        return [(int(m.group(1)), m.group(2).strip()) for m in
                (re.match(r"AESGAP (\d+) ms (.*)", l) for l in (self.lines() if lines is None else lines)) if m]


def report(what, worst, limit):
    global fails
    over = worst[0] > limit
    fails += over
    results.append((what, worst[0], limit))
    print("%s %-46s %5d ms (%d)%s" % ("FAIL" if over else "ok  ", what, worst[0], limit,
                                      "  " + worst[1] if worst[1] else ""), flush=True)


def measure(con, what, limit, wait=2.0, need=False):
    """the longest stretch since the last look. need: the action draws
    more than 20 ms (a dialog, the window), so no stretch at all means it
    didn't happen (a key or click lost) and the row fails, not 0 ms"""
    global fails
    time.sleep(wait)
    gaps = con.gaps()
    if need and not gaps:
        fails += 1
        results.append((what, 99999, limit))
        print("FAIL %-46s nothing measured: did it open?" % what, flush=True)
        return
    report(what, max(gaps or [(0, "")]), limit)


def same(a, b):
    """two screenshots alike: PIL's difference has no box"""
    from PIL import Image, ImageChops
    return ImageChops.difference(Image.open(a).convert("RGB"), Image.open(b).convert("RGB")).getbbox() is None


def closed(con, r, what, limit, before):
    """a dialog's close whose redraw can come under the profile's 20 ms
    (Find's on Falcon-4:16: 20 ms, logged in some runs and not in others):
    the screenshot says it closed (the window as it was before the dialog),
    the stretches how long it took; nothing logged then counts as under 20"""
    global fails
    time.sleep(2.0)
    gaps = con.gaps()
    if not same(r.shot(what.split(" ")[0].lower() + "-closed"), before):
        fails += 1
        results.append((what, 99999, limit))
        print("FAIL %-46s still open: the key lost?" % what, flush=True)
        return
    report(what, max(gaps or [(0, "under 20 ms")]), limit)


def each(con, what, limit, do, times, pace=0.6):
    """an action done several times, its longest stretch"""
    con.gaps()
    for _ in range(times):
        do()
        time.sleep(pace)
    measure(con, what, limit, 1.0)


def hold(r, ms):
    """the button held down where the pointer is"""
    r.xdo("mousedown", "1")
    time.sleep(ms / 1000)
    r.xdo("mouseup", "1")


def main():
    global fails
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    drive_c()
    m = rig.machine(spec, work)
    r = rig.Rig(work, m, display=os.environ.get("XDISPLAY", ":98"))
    print("on", m.describe(), flush=True)  # after Rig(): NVDI is on the disk by then
    print("the case: %d followed repositories after a check (typical; docs/DEVELOPING.md)" % NREPOS, flush=True)
    con = Console(os.path.join(work, "hatari.log"))
    try:
        time.sleep(float(os.environ.get("BOOT", "50")))
        r.move(*REST)
        r.shot("start")
        lines = con.lines()
        # common's AESSTART: appl_init to the first event call; the window
        # is drawn in the first redraw after it
        start = [int(m.group(1)) for m in (re.match(r"AESSTART (\d+) ms", l) for l in lines) if m]
        drawn = max([g for g in con.gaps(lines) if g[1] == "redraw"] or [(0, "")])
        report("the program started: its window drawn", (start[0] + drawn[0] if start else 99999, ""), 2000)
        report("the window drawn whole (opened)", drawn if drawn[0] else (99999, "no redraw seen"), 300)
        if os.environ.get("EXPLORE"):
            return
        r.key(K["DOWN"])                       # the first row
        time.sleep(1)
        each(con, "a row selected (Down), the list scrolled by it", 50, lambda: r.key(K["DOWN"]), 14)
        each(con, "a line scrolled (the AES's arrow)", 50, lambda: r.click(*ARROW_DOWN), 6)
        # the AES's repeats while an arrow is held (common's gem_emu.c, 5 Dec
        # 2026: after 250 ms, one each 60 ms at most), each a line drawn
        each(con, "an arrow held 1.5 s (the AES's repeats)", 50, lambda: hold(r, 1500), 1)
        r.move(*REST)
        each(con, "a page scrolled (a click in the track)", 150, lambda: r.click(*TRACK), 3, 1.0)
        r.move(*REST)
        scrolled = r.shot("scrolled")
        con.gaps()
        r.click(*DESK)
        time.sleep(1)
        r.click(*ABOUT)
        measure(con, "the About box opened", ABOUT_LIMIT, need=True)
        r.shot("about")
        r.key(K["RETURN"])
        measure(con, "the window uncovered (the About box closed)", 300, need=True)
        r.key(0x33, ctrl=True)                 # ^,
        measure(con, "Settings opened (^,)", BIG_DIALOG, need=True)
        r.shot("settings")
        r.key(K["UNDO"])
        measure(con, "Settings closed (Undo), the window uncovered", 300, need=True)
        r.ctrl("f")
        measure(con, "Find opened (^F)", 150, need=True)
        each(con, "a letter typed in Find's field", 50, lambda: r.type("e", 0), 6, 0.4)
        r.shot("find")
        r.move(*REST)                          # the pointer where it was in "scrolled"
        time.sleep(0.5)
        con.gaps()
        r.key(K["UNDO"])
        closed(con, r, "Find closed (Undo), the window uncovered", 300, scrolled)
        r.move(60, 129)                        # a row: its tip
        measure(con, "a row's tip shown", 150, 2.5)
        r.move(*REST)
        r.shot("end")
        r.ctrl("q")                            # quit: the longest waits in EUPDATE.LOG
        time.sleep(4)
        log = open(ci_path(os.path.join(work, "hd"), "eupdate.log"), errors="replace").read()
        line = [l for l in log.split("\n") if "the longest waits:" in l]
        print("%s EUPDATE.LOG at quit: %s" % ("ok  " if line else "FAIL", line[-1].split(" -- ")[-1] if line
                                              else "no line of the longest waits"), flush=True)
        fails += not line
    finally:
        r.stop()
        m.stop()
    print("%d over" % fails)
    sys.exit(fails != 0)


if __name__ == "__main__":
    main()
