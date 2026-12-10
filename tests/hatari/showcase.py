#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""The README's picture (the guidelines 1.5, decided 10 Dec 2026): EUpdate
at its best on the reference configuration (a Falcon in 640x480 with 256
colours, TOS 4.04 and NVDI), following the AERA family after a check, the
newer releases waiting, and a release's notes in the lower pane (What's
new). Its content is made for it: tests/github/showcase.json, served by
tests/server.py as GitHub. Saved as a palette PNG, the pointer out of the
way, no metadata.

    make shots         (showcase.py WORK: Xvfb, xdotool)
"""
import os
import shutil
import subprocess
import sys
import time

from PIL import Image

import rig
from gui_test import wait_port, TOP
from machines import ERZ_MACHINE, erz_env

work = os.path.abspath(sys.argv[1])
DOCS = os.path.join(TOP, "docs")
PORT = 18743
# what the picture follows, and the release each one has: the rest have
# the latest already
HAVE = (("ECal", "v2.65"), ("EContact", "v2.21"), ("EMail", "v2.42"), ("EFTP", "v2.22"),
        ("EHypView", "v2.15"), ("ClaudeST", "v2.25"), ("EWeb", "v1.40"), ("EPDF", "v2.60"),
        ("EPlay", "v1.74"), ("EUpdate", "v2.21"))


def palette_png(src, dst):
    """256 colours at most, as a palette PNG, nothing but the pixels"""
    im = Image.open(src)
    if im.mode != "P":
        im = im.convert("RGB").quantize(256)
    out = Image.new("P", im.size)
    out.putpalette(im.getpalette())
    out.frombytes(im.tobytes())
    out.save(dst, optimize=True)


def main():
    shutil.rmtree(work, ignore_errors=True)
    hd = os.path.join(work, "hd")
    os.makedirs(hd)
    for f in ("eupdate.prg", "tls.ovl", "cacert.pem", "roots.dat"):
        shutil.copy(os.path.join(TOP, "binary", f), hd)
    with open(os.path.join(hd, "eupdate.inf"), "w", newline="") as f:
        f.write("[OPTIONS]\r\nCHECK=1\r\nAPIBASE=http://127.0.0.1:%d\r\nFOLDER=C:\\AERA\r\n" % PORT)
        for name, have in HAVE:
            f.write("[REPO]\r\nREPO=whomper/%s\r\nFOLDER=C:\\AERA\\%s\r\nUNZIP=1\r\nHAVE=%s\r\n"
                    "HAVEDATE=2026-11-20\r\n" % (name, name.upper(), have))
    env = dict(os.environ, SHOWCASE=os.path.join(TOP, "tests", "github", "showcase.json"))
    srv = subprocess.Popen([sys.executable, os.path.join(TOP, "tests", "server.py"), str(PORT)],
                           stdout=subprocess.DEVNULL, env=env)
    wait_port(PORT)
    os.environ.update(erz_env())
    m = rig.machine(ERZ_MACHINE, work)
    print("on", m.describe(), flush=True)
    r = rig.Rig(work, m, display=os.environ.get("XDISPLAY", ":99"), extra=m.network())
    try:
        time.sleep(float(os.environ.get("BOOT", "50")))    # the start, and the check it makes
        r.key(0x47, shift=True)                            # Shift+ClrHome: the last row,
        time.sleep(1)                                      # whomper/EUpdate, its new release
        r.ctrl("l")                                        # What's new: its notes below
        time.sleep(6)
        r.move(*[int(v) for v in os.environ.get("REST", "636,477").split(",")])   # the pointer out of the way
        time.sleep(1.5)
        shot = r.shot("showcase")
        palette_png(shot, os.path.join(DOCS, "screenshot.png"))
        print("docs/screenshot.png from", shot, flush=True)
    finally:
        r.stop()
        m.stop()
        srv.kill()


if __name__ == "__main__":
    main()
