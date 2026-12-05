#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""One click, one step: the window's arrows and track on the Following and
Find lists (common's gem_emu.c, 5 Dec 2026: TOS 4.04 on a fast Falcon
repeated a click's scroll every 20 ms, so a click moved two pages).

    scroll_test.py WORK [MACHINE]     (Falcon-4:16, ST:mono through the Gateway)

On each list with nothing running, and again while a check runs (the
server answers each repository late, SLOW_MS, so the check goes on under
the clicks; Find's own bar during a job since 5 Dec 2026, its slider
dragged too): one click on the down arrow moves one line; four short
clicks (30 to 150 ms, half a second apart) one line each; the arrow held
for 1.5 s several lines (the AES's repeat, after 250 ms, at most one each
60 ms); a click on the track one page. The lines moved are read off the
screen (the rows' pixels, shifted), and printed for each hold: with a
line a step, the count of WM_ARROWED the program acted on.
"""
import os
import shutil
import subprocess
import sys
import time

from PIL import Image
import rig
from rig import K
from machines import ci_path

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.normpath(os.path.join(HERE, "..", ".."))
work = os.path.abspath(sys.argv[1])
spec = sys.argv[2] if len(sys.argv) > 2 else "Falcon-4:16"
ST = spec.startswith("ST")
PORT = int(os.environ.get("PORT", "18771"))
GATE = PORT + 1
NREPOS = 60
SHORTS = [int(v) for v in os.environ.get("SHORTS", "30,60,100,150").split(",")]
fails = 0
results = []


def check(ok, what):
    global fails
    fails += not ok
    print("%s %s" % ("ok  " if ok else "FAIL", what), flush=True)


def wait_port(port):
    import socket
    for _ in range(100):
        try:
            socket.create_connection(("127.0.0.1", port), 0.2).close()
            return
        except OSError:
            time.sleep(0.1)


def drive_c():
    hd = os.path.join(work, "hd")
    os.makedirs(hd, exist_ok=True)
    shutil.copy(os.environ.get("PRG", os.path.join(TOP, "binary", "eupdate.prg")), os.path.join(hd, "eupdate.prg"))
    if not ST:
        for f in ("tls.ovl", "cacert.pem", "roots.dat"):
            shutil.copy(os.path.join(TOP, "binary", f), hd)
    net = ("APIBASE=https://127.0.0.1:%d\r\nGATE=127.0.0.1\r\nGATEPORT=%d\r\n" % (PORT, GATE) if ST
           else "APIBASE=http://127.0.0.1:%d\r\n" % PORT)
    with open(os.path.join(hd, "eupdate.inf"), "w", newline="") as f:
        f.write("[OPTIONS]\r\nNATFEATS=1\r\nCHECK=0\r\nLOG=1\r\n" + net + "FOLDER=C:\\NET\r\n")
        for i in range(NREPOS):
            f.write(("[REPO]\r\nREPO=whomper/Digits-0123456789" if i == 0 else "[REPO]\r\nREPO=whomper/Repo%02d" % i) +
                    "\r\nFOLDER=C:\\NET\\REPO%02d\r\nUNZIP=1\r\n"
                    "HAVE=v1.%d\r\nHAVEDATE=2026-10-01\r\nLATEST=v1.%d\r\nLATESTDATE=2026-10-20\r\n" % (i, i, i))
    return hd


def certs():
    def ossl(*a):
        subprocess.run(["openssl"] + list(a), check=True, capture_output=True, cwd=work)
    ossl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=EUpdate scroll test CA",
         "-keyout", "ca.key", "-out", "ca.pem", "-addext", "basicConstraints=critical,CA:TRUE",
         "-addext", "keyUsage=critical,keyCertSign,cRLSign")
    ossl("req", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=127.0.0.1", "-keyout", "srv.key", "-out", "srv.csr")
    open(os.path.join(work, "ext.cnf"), "w").write("subjectAltName=IP:127.0.0.1\nbasicConstraints=CA:FALSE\n")
    ossl("x509", "-req", "-in", "srv.csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial",
         "-days", "2", "-out", "srv.pem", "-extfile", "ext.cnf")


# where things are, the window full size (from its screenshots): the
# window's own arrow and track (the Following list's, the AES's) and the
# Find list's (common's panebar); each list's rows, 16 pixels high, the
# two digits of a row's name at x, its first row's top at y
if ST:      # 640x400
    LISTS = {"Following": dict(up=(628, 64), down=(628, 372), track=(628, 340), x=112, y=116, rows=7, first=0),
             "Find": dict(up=(606, 262), down=(606, 371), track=(606, 356), x=136, y=None, rows=None, first=3)}
else:       # 640x480
    LISTS = {"Following": dict(up=(628, 72), down=(628, 448), track=(628, 420), x=112, y=121, rows=10, first=0),
             "Find": dict(up=(606, 314), down=(606, 467), track=(606, 452), x=136, y=None, rows=None, first=3)}
SCREEN_H = 400 if ST else 480
DIGITS_X = 136         # whomper/Digits-0123456789, the first row: the digits' shapes
# the menu bar's empty end, straight above the window's arrows: the way
# there and back crosses no list (a WM_ARROWED goes to the list under the
# pointer when it is read, common's arrowed.c)
REST = (628, 8)
BAND = 90 if ST else 100                # below the toolbar and the status line
STOP = (548, 59, 594, 77) if ST else (548, 64, 594, 82)


def cell(img, x, y):
    """the 8x16 glyph at x, y as ink or not (a chosen row's inverted)"""
    bits = tuple(img.getpixel((x + i, y + j)) < 128 for j in range(16) for i in range(8))
    return tuple(not b for b in bits) if sum(bits) > 64 else bits


class Reader:
    """the number in each row's name (whomper/RepoNN, someone/eftp-NN):
    which row is at the top of a list"""

    def __init__(self, start):
        img = Image.open(start).convert("L")
        y = LISTS["Following"]["y"]
        self.glyph = {cell(img, DIGITS_X + 8 * d, y): d for d in range(10)}

    def number(self, img, x, y):
        t, u = self.glyph.get(cell(img, x, y)), self.glyph.get(cell(img, x + 8, y))
        return None if t is None or u is None else t * 10 + u

    def top(self, path, name):
        """the index of the list's first row shown (None: unread)"""
        L = LISTS[name]
        img = Image.open(path).convert("L")
        if L["y"] is None:             # Find's first rows: at its top, eftp-00 the fourth
            for y0 in range(240, SCREEN_H - 16):
                if self.number(img, L["x"], y0) == 0:
                    L["y"] = y0 - 16 * L["first"]
                    break
            else:
                return None
        for k in range(L["rows"] or 6):
            n = self.number(img, L["x"], L["y"] + 16 * k)
            if n is not None:
                return n + L["first"] - k
        return None


def busy(path, idle):
    """the toolbar's Stop button not as it is with nothing running"""
    a, b = (Image.open(p).convert("L").crop(STOP) for p in (path, idle))
    return a.tobytes() != b.tobytes()


def pointer_at(at, before, x, y, reach=64, top=0):
    """the pointer's hotspot in shot at (None: not found): the pieces of
    what differs from before near x, y joined when 3 pixels apart or less,
    and of those 7 to 17 wide and 10 to 17 high the nearest; the arrow's
    hotspot is its tip, the busy bee's (14 wide or more) its middle; none
    above top; one cut by the screen's foot taken (a busy ST's drifts there)"""
    from PIL import ImageChops
    box = (max(x - reach, 0), max(y - reach, 0), min(x + reach, 640), min(y + reach, SCREEN_H))
    d = ImageChops.difference(Image.open(at).convert("L").crop(box), Image.open(before).convert("L").crop(box))
    w, h = d.size
    px = d.load()
    on = {(i, j) for j in range(h) for i in range(w) if px[i, j]}
    best = None
    while on:
        todo = [on.pop()]
        x0 = x1 = todo[0][0]
        y0 = y1 = todo[0][1]
        while todo:
            i, j = todo.pop()
            x0, x1, y0, y1 = min(x0, i), max(x1, i), min(y0, j), max(y1, j)
            for di in range(-3, 4):
                for dj in range(-3, 4):
                    q = (i + di, j + dj)
                    if q in on:
                        on.remove(q)
                        todo.append(q)
        bw, bh = x1 - x0 + 1, y1 - y0 + 1
        cut = box[1] + y1 >= SCREEN_H - 1      # gone off the screen's foot: its top is whole
        if 7 <= bw <= 17 and (10 <= bh <= 17 or cut and bh >= 3):
            hot = 8 if bw >= 14 else 0
            p = (box[0] + x0 + hot, box[1] + y0 + hot)
            far = abs(p[0] - x) + abs(p[1] - y)
            if p[1] < top:
                continue
            if best is None or far < best[0]:
                best = (far, p)
    return best and best[1]


def main():
    global fails
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    drive_c()
    env = dict(os.environ, SEARCH_MANY="60", SLOW_MS=os.environ.get("SLOW_MS", "4000"))
    procs = []
    if ST:
        certs()
        procs.append(subprocess.Popen([sys.executable, os.path.join(TOP, "tests", "server.py"), str(PORT),
                                       os.path.join(work, "srv.pem"), os.path.join(work, "srv.key")],
                                      stdout=subprocess.DEVNULL, env=env))
        glog = open(os.path.join(work, "updategate.log"), "w")
        procs.append(subprocess.Popen([sys.executable, os.path.join(TOP, "gate", "updategate.py"), "--port", str(GATE),
                                       "--bind", "127.0.0.1", "--host", "127.0.0.1", "--allow-local",
                                       "--cafile", os.path.join(work, "ca.pem")],
                                      stderr=glog, env=dict(os.environ, PYTHONPATH=os.path.join(TOP, "gateway"))))
        wait_port(GATE)
    else:
        procs.append(subprocess.Popen([sys.executable, os.path.join(TOP, "tests", "server.py"), str(PORT)],
                                      stdout=subprocess.DEVNULL, env=env))
    wait_port(PORT)
    m = rig.machine(spec, work)
    r = rig.Rig(work, m, extra=m.network(), display=os.environ.get("XDISPLAY", ":97"))
    print("on", m.describe(), flush=True)
    n = [0]

    def shot(what):
        n[0] += 1
        return r.shot("%03d-%s" % (n[0], what), wait=0.3)

    def press(ms):
        r.xdo("mousedown", "1")
        time.sleep(ms / 1000)
        r.xdo("mouseup", "1")

    def aim(where, before):
        """the pointer onto where, as the Atari has it: found on the screen
        (of what differs within 64 pixels of where from a shot with it
        away, the blob of a pointer's size nearest where: the status line
        and the Stop button change too while a job runs), and moved by
        what it is off (a busy machine loses some of the mouse's packets,
        and a press short of an arrow is its track's)"""
        x, y = where
        for _ in range(5):
            at = shot("at")
            # further off (a busy Falcon's pointer lost 160 pixels on the way,
            # 5 Dec 2026): the whole screen below the toolbar (its Stop button
            # and the status line change while a job runs)
            spot = pointer_at(at, before, x, y) or pointer_at(at, before, x, y, 700, top=BAND)
            if not spot:
                return False
            dx, dy = x - spot[0], y - spot[1]
            if abs(dx) <= 2 and abs(dy) <= 2:
                return True
            print("     the pointer %+d,%+d off: moved again" % (-dx, -dy), flush=True)
            r.xdo("mousemove_relative", "--", str(dx), str(dy))
            time.sleep(1.0)
        return False

    def place(name, where, before, secs=0.8):
        """the pointer onto where, seen there: from REST again when it isn't
        (only a press seen on its target measures the program)"""
        for i in range(3):
            if i:
                print("     the pointer not seen on its target: from the corner again", flush=True)
                r.move(*REST, secs=0.4)
                time.sleep(0.8)
            r.move(*where, secs=secs)
            time.sleep(0.8)
            if aim(where, before):
                return True
        check(False, "%s: the pointer placed on %d,%d (the rig's own)" % ((name,) + tuple(where)))
        return False

    def moved(name, what, where, act, want, settle=1.5, lossy=False, end_off=(0, 0), reset=None):
        """the list's top before and after act at where, against want (a
        number or a (low, high) range); returns the lines moved. lossy: on
        an ST while a check runs, fewer lines than clicks is known, not a
        fault (TOS 1.04's AES drops a press that begins and ends while
        EUpdate is busy reading a reply, 50 to 150 ms on an 8 MHz ST; the
        release notes' Known line, decided 5 Dec 2026). end_off: where
        the act leaves the pointer, from where (a drag's); reset: before
        a second try (the slider back at the top)"""
        for i in range(3):
            if i and reset:
                reset()
            r.move(*REST, secs=0.2)
            time.sleep(0.5)
            before = shot(name + "-before")
            a = reader.top(before, name)
            # slowly, and a moment there: Hatari's pointer lags the host's, and
            # a press short of the arrow is the track's, a page (WA_DNPAGE)
            if not place(name, where, before):
                r.move(*REST, secs=0.2)
                return None
            act()
            time.sleep(1.0)                    # read before the pointer leaves
            done = shot(name + "-done")
            r.move(*REST, secs=0.2)
            time.sleep(settle)
            after = shot(name + "-after")
            b = reader.top(after, name)
            # still where it was pressed (against the shot without it): a busy
            # machine's late packets can carry it off during the act, and a
            # press then isn't the one measured
            end = (where[0] + end_off[0], where[1] + end_off[1])
            spot = pointer_at(done, after, end[0], end[1], 24)
            if spot and abs(spot[0] - end[0]) <= 3 and abs(spot[1] - end[1]) <= 3:
                break
            print("     the pointer off its target after the act (%s): again" % (spot,), flush=True)
        got = None if a is None or b is None else b - a
        lo, hi = want if isinstance(want, tuple) else (want, want)
        if lossy and ST and got is not None and 0 <= got < lo:
            print("known %s, %s: %d line(s) (%s): TOS 1.04 drops a press shorter than a busy stretch"
                  % (name, what, got, want), flush=True)
            results.append((name, what, got))
            return got
        check(got is not None and lo <= got <= hi,
              "%s, %s: %s line(s) (%s)%s" % (name, what, "?" if got is None else got,
                                            "%d to %d" % want if isinstance(want, tuple) else want,
                                            "" if got is not None else " the rows unread: %s %s" % (a, b)))
        results.append((name, what, got))
        return got

    def series(name, during):
        L = LISTS[name]
        to_top(name)
        rows = L["rows"]
        tag = " (a check running)" if during else ""
        lossy = during and name == "Find"      # its own bar: idle()'s press, not the AES's message
        moved(name, "one click on the down arrow" + tag, L["down"], lambda: press(80), 1, lossy=lossy)
        moved(name, "four short clicks, 30 to 150 ms, half a second apart" + tag, L["down"],
              lambda: [(press(ms), time.sleep(0.5), os.environ.get("DIAG") and shot("%s-%dms" % (name, ms)))
                       for ms in SHORTS], len(SHORTS), lossy=lossy)
        held = moved(name, "the arrow held 1.5 s" + tag, L["down"], lambda: press(1500), (3, 22), 2.0)
        print("     WM_ARROWED acted on while held 1.5 s: %s" % held, flush=True)
        moved(name, "one click on the track" + tag, L["track"], lambda: press(80), (rows - 2, rows))
        if name == "Find":                     # its own bar's slider, from the top, 30 pixels down
            to_top(name)
            moved(name, "its slider dragged 30 pixels down" + tag, (L["up"][0], L["up"][1] + 20), drag, (3, 40),
                  end_off=(0, 30), reset=lambda: to_top(name))


    def to_top(name):
        """the list at its top: its up arrow held until it reads so (a busy
        ST scrolls slower than the hold)"""
        for _ in range(4):
            r.move(*REST, secs=0.4)
            time.sleep(0.5)
            away = shot(name + "-away")
            if not place(name, LISTS[name]["up"], away):
                continue
            press(5000)
            time.sleep(1.0)
            r.move(*REST, secs=0.4)
            time.sleep(0.5)
            if reader.top(shot(name + "-top"), name) == 0:
                return
        check(False, "%s: back at its top" % name)

    def drag():
        r.xdo("mousedown", "1")
        time.sleep(0.3)
        for _ in range(10):
            r.xdo("mousemove_relative", "0", "3")
            time.sleep(0.06)
        time.sleep(0.3)
        r.xdo("mouseup", "1")

    try:
        time.sleep(float(os.environ.get("BOOT", "50" if ST else "40")))
        r.move(*REST)
        idle = shot("start")
        reader = Reader(idle)
        check(len(reader.glyph) == 10, "the digits' shapes read off whomper/Digits-0123456789")
        # Find's list: 63 repositories
        r.ctrl("f")
        time.sleep(1.5)
        r.type("eftp")
        r.key(K["RETURN"])
        for _ in range(40):
            time.sleep(2)
            if reader.top(shot("found"), "Find") is not None:
                break
        f = LISTS["Find"]
        check(f["y"] is not None, "Find: 63 repositories found, its rows read")
        f["rows"] = ((370 if ST else 466) - f["y"]) // 16
        # BUSY_ONLY=1: only the run under a check (a fault's hunt)
        for during in ((True,) if os.environ.get("BUSY_ONLY") else
                       (False,) if os.environ.get("IDLE_ONLY") else (False, True)):
            if during:
                r.move(*REST)
                r.move(*LISTS["Following"]["up"])
                r.move(328, LISTS["Following"]["y"] + 8)
                r.click()                      # the Following list's,
                r.ctrl("a")                    # all of it
                r.ctrl("r")                    # Check for releases: each repository answered late
                time.sleep(3)
                check(busy(shot("checking"), idle), "a check of the 60 repositories running")
            # while a job runs, the window's arrows (the Following list's, the
            # AES's messages) and Find's own bar (ui/main.c's idle(), the
            # owner's decision of 5 Dec 2026; 2.20 and older: no click taken)
            for name in ("Following", "Find"):
                series(name, during)
            if during:
                check(busy(shot("still-checking"), idle), "the check still running at the end")
        r.ctrl("q")
        time.sleep(3)
        check(not os.path.exists(ci_path(os.path.join(work, "hd"), "crash.log")), "no CRASH.LOG")
    finally:
        r.stop()
        m.stop()
        for p in procs:
            p.kill()
    print("%d failed" % fails)
    sys.exit(fails != 0)


if __name__ == "__main__":
    main()
