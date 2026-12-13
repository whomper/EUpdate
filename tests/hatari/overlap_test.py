#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""EUpdate's window with another program's window over it, under FreeMiNT and
XaAES through common's tests/xaaes/run.py (a tester's, 13 Dec 2026: under a
multitasking AES on EmuTOS's VDI, the State and Folder cells of the Following
list showed on top of a desktop's folder window lying over them).

WINBOX.PRG (winbox.c) opens a window of one colour over the toolbar's right
part, the Following list's State column and the divider, then moves itself
60 pixels left five times, 4 s apart: each move a redraw for EUpdate of what
it uncovers. Every screenshot with the window in it: the window's work area
wholly its colour, nothing of EUpdate's on it, and EUpdate's rows beside it.
A press on EUpdate's toolbar or divider (button_invert, divider_drag, drawn
through the rectangle list since 13 Dec 2026) can't be tried here: XaAES
tops the window it is pressed in.

    overlap_test.py WORK [falcon|ct60] [--nvdi]

falcon: a Falcon's 68030 on EmuTOS's own VDI (the tester's VDI); ct60: a 68040
with _CPU 60; --nvdi with the reference NVDI under it. What it can't be: MyAES
(the tester's AES; run.py's --aes myaes once its folder is on the machine), a
68000 under MiNT. Needs make base in common/tests/xaaes, as xaaes_test.py.
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.normpath(os.path.join(HERE, "..", ".."))
XA = os.path.join(TOP, "common", "tests", "xaaes")
sys.path.insert(0, os.path.join(TOP, "common", "tools"))
import machines  # noqa: E402

work = os.path.abspath(sys.argv[1])
how = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith("--") else "falcon"
nvdi = "--nvdi" in sys.argv
fails = 0
FILES = ("eupdate.prg", "tls.ovl", "cacert.pem", "roots.dat")
# five followed, checked once: "Current" in its colour, each with a folder
REPOS = (("whomper/EMail", "C:\\AERA\\EMAIL"), ("whomper/ECal", "C:\\AERA\\ECAL"),
         ("someone/Thing", "U:\\NFS3\\ATARI\\THING"), ("whomper/EWeb", "C:\\AERA\\EWEB"),
         ("other/Tool", "U:\\NFS3\\ATARI\\TOOLS\\X"))
INF = "[OPTIONS]\r\nNATFEATS=1\r\nLOG=1\r\n" + "".join(
    "[REPO]\r\nREPO=%s\r\nFOLDER=%s\r\nHAVE=v1.%d\r\nHAVEDATE=2026-10-01\r\nLATEST=v1.%d\r\n"
    "LATESTDATE=2026-10-01\r\n" % (n, f, i, i) for i, (n, f) in enumerate(REPOS))
# 50 s after it starts (EUpdate's window is up), at 470,40, 160x260: its
# work area over Stop, the State column and the divider; then 60 left five
# times, 4 s apart (over Find... at its last place)
WINBOX = "50 470 40 160 260 60 5 4\r\n"


def check(cond, what):
    global fails
    print(("ok   " if cond else "FAIL ") + what, flush=True)
    fails += not cond


def find(top, name):
    """a file under top, its name in any case"""
    for d, _, fs in os.walk(top):
        for f in fs:
            if f.lower() == name:
                return os.path.join(d, f)
    return None


def winbox_prg(out):
    """WINBOX.PRG from winbox.c, on the objects of common's xaaes rig (make)"""
    b = os.path.join(XA, "build")
    subprocess.run(["make", "-s", "-C", XA], check=True)
    cc = "m68k-linux-gnu-gcc"
    inc = subprocess.run([cc, "-print-file-name=include"], capture_output=True, text=True).stdout.strip()
    a = os.path.join(TOP, "common", "atari")
    obj, elf = os.path.join(work, "winbox.o"), os.path.join(work, "winbox.elf")
    subprocess.run([cc, "-m68000", "-Os", "-fomit-frame-pointer", "-ffreestanding", "-fno-builtin", "-fno-pic",
                    "-fno-pie", "-fno-tree-loop-distribute-patterns", "-fno-asynchronous-unwind-tables", "-Wall",
                    "-Werror", "-nostdinc", "-isystem", inc, "-I" + os.path.join(a, "include"), "-I" + a,
                    "-c", "-o", obj, os.path.join(HERE, "winbox.c")], check=True)
    subprocess.run([cc, "-m68000", "-nostdlib", "-static", "-no-pie", "-Wl,--emit-relocs",
                    "-Wl,-T," + os.path.join(a, "link.ld"), "-Wl,--build-id=none", "-Wl,-z,noexecstack",
                    "-Wl,--no-warn-rwx-segments", "-o", elf, os.path.join(b, "crt0.o"), obj,
                    os.path.join(b, "gem.o"), os.path.join(b, "tos.o"), os.path.join(b, "libc.o"),
                    os.path.join(b, "nf.o"), "-lgcc"], check=True)
    subprocess.run([sys.executable, os.path.join(TOP, "common", "tools", "elf2tos.py"), elf, out],
                   check=True, capture_output=True)


def box_in(path):
    """the window's work area in a screenshot (the bounding box of its
    colour, pen 3's green), and how many pixels in it are another colour;
    None when the window isn't there"""
    from PIL import Image
    im = Image.open(path).convert("RGB")
    w, h = im.size
    px = im.load()
    green = [[1 if px[x, y][1] > 200 and px[x, y][0] < 80 and px[x, y][2] < 80 else 0 for x in range(w)]
             for y in range(h)]
    # its rows and columns: those with more than 40 of its pixels (EUpdate's
    # own green, its title bar's gadgets and size box, are smaller)
    cols = [x for x in range(w) if sum(green[y][x] for y in range(h)) > 40]
    rows = [y for y in range(h) if sum(green[y]) > 40]
    if not cols or not rows:
        return None
    box = (min(cols), min(rows), max(cols) + 1, max(rows) + 1)
    if (box[2] - box[0]) * (box[3] - box[1]) < 5000:
        return None
    other = sum(1 for y in range(box[1], box[3]) for x in range(box[0], box[2]) if not green[y][x])
    return box, other


def main():
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    rel = os.path.join(work, "release")
    os.makedirs(rel)
    for f in FILES:
        shutil.copy(os.path.join(TOP, "binary", f), rel)
    with open(os.path.join(rel, "eupdate.inf"), "w", newline="") as f:
        f.write(INF)
    winbox_prg(os.path.join(rel, "WINBOX.PRG"))
    with open(os.path.join(rel, "WINBOX.TXT"), "w", newline="") as f:
        f.write(WINBOX)
    args = [sys.executable, os.path.join(XA, "run.py"), os.path.join(work, "w"), machines.emutos(),
            os.path.join(rel, "eupdate.prg"),
            "--copy"] + [os.path.join(rel, f) for f in FILES[1:] + ("eupdate.inf", "WINBOX.PRG", "WINBOX.TXT")]
    args += ["--cnf", "run c:\\WINBOX.PRG"]
    if nvdi:
        args += ["--nvdi"]
    if how == "ct60":
        args += ["--machine", "ct60"]
    moves = "; ".join(["wait 4; shot"] * 5)
    args += ["--wait", "30", "--steps",
             "move 5 470; until WINBOX opened; wait 3; shot; %s; until WINBOX moved, the last; wait 3; shot"
             % moves]
    print("on", "FreeMiNT 1.17.0 + XaAES,", "the reference NVDI," if nvdi else "EmuTOS's own VDI,",
          "EmuTOS 1.4,", {"falcon": "a Falcon's 68030, VGA", "ct60": "a 68040, _CPU 60 (a CT60's stand-in)"}[how],
          "; WINBOX.PRG's window over EUpdate's", flush=True)
    r = subprocess.run(args, capture_output=True, text=True, timeout=1200)
    print(r.stdout[-600:], r.stderr[-800:], flush=True)
    check(r.returncode == 0, "the rig's steps ran")
    hl = os.path.join(work, "w", "hatari.log")
    htext = open(hl, errors="replace").read() if os.path.exists(hl) else ""
    check(htext.count("WINBOX moved") == 5, "WINBOX.PRG's window opened and moved five times")
    shots = os.path.join(work, "w", "shots")
    g = sorted(os.listdir(shots)) if os.path.isdir(shots) else []
    seen = 0
    for name in g:
        b = box_in(os.path.join(shots, name))
        if b is None:
            continue
        seen += 1
        check(b[1] == 0, "%s: the window's work area %s wholly its own (%d pixels of another colour)"
              % (name, b[0], b[1]))
        if name == g[-1]:
            # EUpdate's State cells beside it, at their place: drawn where
            # uncovered (its colour, not the window's, right of the window)
            from PIL import Image
            im = Image.open(os.path.join(shots, name)).convert("RGB")
            cells = sum(1 for x in range(b[0][2] + 4, im.size[0] - 40) for y in range(120, 200)
                        if im.getpixel((x, y)) not in ((255, 255, 255), (0, 255, 0)))
            check(cells > 200, "%s: EUpdate's rows drawn again beside the window (%d pixels of text)" % (name, cells))
    check(seen == 7, "the window in every screenshot after it opened (%d of %d)" % (seen, len(g)))
    out = os.path.join(work, "w", "out")
    log = find(out, "eupdate.log")
    text = open(log, errors="replace").read() if log else ""
    check(find(out, "crash.log") is None, "no CRASH.LOG")
    check("Panic" not in htext and "Exception number" not in htext, "no unhandled exception or panic")
    if fails and text:
        print(text[-1200:])
    print("%d failed" % fails)
    sys.exit(fails != 0)


if __name__ == "__main__":
    main()
