#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""EUPDATE.PRG on an ST (decided 29 Nov 2026: one 68000 program for every
Atari, the guidelines 7.4): on an 8 MHz 68000 it has no Direct connection
and reaches GitHub through the Gateway's update service (gate/updategate.py
on this computer, in front of tests/server.py over TLS), in plain HTTP.

    st_test.py WORK [MACHINE]     (MACHINE: ST:mono; ST:med, ST-1:mono, STE;
                                   ST:low, TT:ttlow: the alert of the guidelines' 5.2)

On ST:low it says it needs a screen 640 pixels wide, and the desktop comes
back. Elsewhere, from the keyboard alone (every resolution the same):
the check at the start through the Gateway, ^A and ^D downloading the
release and unpacking it, EUPDATE.LOG showing the requests in proxy form and
no TLS.OVL, the Gateway's own log naming the host, and ^Q back to the desktop.

The screen is read by its look: the desktop is green on a colour ST and a
dither on a mono one; an alert is a light box in the middle of it; EUpdate's
window, EmuTOS's crash screen and a white screen are neither.
"""
import os
import shutil
import socket
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rig  # noqa: E402
from machines import ci_path  # noqa: E402
from PIL import Image  # noqa: E402

TOP = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
work = os.path.abspath(sys.argv[1])
spec = sys.argv[2] if len(sys.argv) > 2 else "ST:mono"
PORT = 18743            # tests/server.py, the tests' GitHub
GATE = 18762            # updategate, the Gateway's service
failed = 0


def check(ok, what):
    global failed
    print("%s %s" % ("ok  " if ok else "FAIL", what), flush=True)
    failed += not ok


def desktopish(box):
    """the desktop's look in a region: some colour (ST low and medium: green,
    solid or a dither), or the mono desktop's dither, half its pixels black"""
    px = list(box.getdata())
    chroma = sum(1 for r, g, b in px if max(r, g, b) - min(r, g, b) > 60)
    black = sum(1 for r, g, b in px if r + g + b < 200)
    return chroma > 0.3 * len(px) or 0.35 < black / float(len(px)) < 0.65


def look(path):
    """'alert', 'desktop' or 'other' for a screenshot"""
    rgb = Image.open(path).convert("RGB")
    w, h = rgb.size
    if not desktopish(rgb.crop((w // 8, h * 4 // 5, w * 7 // 8, h * 19 // 20))):
        return "other"
    mid = rgb.crop((w // 3, h * 2 // 5, w * 2 // 3, h * 3 // 5))
    if desktopish(mid):
        return "desktop"
    light = sum(1 for r, g, b in mid.getdata() if r + g + b > 600)
    return "alert" if light > 0.4 * mid.width * mid.height else "other"


def gone(alert, after):
    """the alert's box no longer on the screen, the desktop around it: TOS 3
    and later may open a window of C: in the middle, which look() can't
    tell from an alert"""
    a = Image.open(alert).convert("RGB")
    b = Image.open(after).convert("RGB")
    w, h = a.size
    if b.size != a.size or not desktopish(b.crop((w // 8, h * 4 // 5, w * 7 // 8, h * 19 // 20))):
        return False
    box = (w // 8, h * 2 // 5, w * 7 // 8, h * 3 // 5)
    pa, pb = list(a.crop(box).getdata()), list(b.crop(box).getdata())
    return sum(1 for x, y in zip(pa, pb) if x != y) > 0.1 * len(pa)


def wait_port(port):
    for _ in range(50):
        try:
            socket.create_connection(("127.0.0.1", port), 0.2).close()
            return
        except OSError:
            time.sleep(0.1)


def drive_c():
    hd = os.path.join(work, "hd")
    os.makedirs(hd, exist_ok=True)
    shutil.copy(os.environ.get("PRG", os.path.join(TOP, "binary", "eupdate.prg")), os.path.join(hd, "eupdate.prg"))
    # no TLS.OVL, no CACERT.PEM: an ST needs neither through the Gateway
    with open(os.path.join(hd, "eupdate.inf"), "w", newline="") as f:
        f.write("[OPTIONS]\r\nNATFEATS=1\r\nCHECK=1\r\nLOG=1\r\nAPIBASE=https://127.0.0.1:%d\r\n"
                "GATE=127.0.0.1\r\nGATEPORT=%d\r\nFOLDER=C:\\NET\r\n"
                "[REPO]\r\nREPO=whomper/EUpdate\r\nFOLDER=C:\\NET\\EUPDATE\r\nUNZIP=1\r\nHAVE=v1.0\r\n"
                "HAVEDATE=2026-10-01\r\nRULE=README.TXT;-\r\n" % (PORT, GATE))
    return hd


def until(what, cond, seconds):
    end = time.time() + seconds
    while time.time() < end:
        if cond():
            return True
        time.sleep(1)
    return False


def inf(hd):
    try:
        return open(ci_path(hd, "eupdate.inf"), errors="replace").read()
    except OSError:
        return ""


def low():
    """ST low: the guidelines' 5.2 alert, then the desktop"""
    m = rig.machine(spec, work)
    os.makedirs(os.path.join(work, "hd"), exist_ok=True)
    shutil.copy(os.environ.get("PRG", os.path.join(TOP, "binary", "eupdate.prg")),
                os.path.join(work, "hd", "eupdate.prg"))
    print("on", m.describe(), flush=True)
    r = rig.Rig(work, m, display=os.environ.get("XDISPLAY", ":99"))
    try:
        seen, shot = "other", None
        for i in range(30):
            time.sleep(2)
            shot = r.shot("t%02d" % i)
            seen = look(shot)
            if seen == "alert":
                break
        check(seen == "alert", "on %s EUpdate says it needs a screen 640 pixels wide" % spec)
        r.key(rig.K["RETURN"])
        back = "other"
        for i in range(10):
            time.sleep(1.5)
            after = r.shot("after%02d" % i)
            back = look(after)
            if back != "desktop" and shot and gone(shot, after):
                back = "desktop"
            if back == "desktop":
                break
        check(back == "desktop", "OK: the desktop again")
    finally:
        r.stop()
        m.stop()


def certs():
    """the stand-in's certificate, of an authority of the test's own: the
    Gateway's service goes onward over TLS alone (7.3) and checks it"""
    def ossl(*a):
        subprocess.run(["openssl"] + list(a), check=True, capture_output=True, cwd=work)
    ossl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=EUpdate ST test CA",
         "-keyout", "ca.key", "-out", "ca.pem", "-addext", "basicConstraints=critical,CA:TRUE",
         "-addext", "keyUsage=critical,keyCertSign,cRLSign")
    ossl("req", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=127.0.0.1", "-keyout", "srv.key", "-out", "srv.csr")
    open(os.path.join(work, "ext.cnf"), "w").write("subjectAltName=IP:127.0.0.1\nbasicConstraints=CA:FALSE\n")
    ossl("x509", "-req", "-in", "srv.csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial",
         "-days", "2", "-out", "srv.pem", "-extfile", "ext.cnf")


def through_gateway():
    hd = drive_c()
    certs()
    srv = subprocess.Popen([sys.executable, os.path.join(TOP, "tests", "server.py"), str(PORT),
                            os.path.join(work, "srv.pem"), os.path.join(work, "srv.key")],
                           stdout=subprocess.DEVNULL)
    glog = open(os.path.join(work, "updategate.log"), "w")
    gw = subprocess.Popen([sys.executable, os.path.join(TOP, "gate", "updategate.py"), "--port", str(GATE),
                           "--bind", "127.0.0.1", "--host", "127.0.0.1", "--allow-local",
                           "--cafile", os.path.join(work, "ca.pem"), "-v"],
                          stderr=glog, env=dict(os.environ, PYTHONPATH=os.path.join(TOP, "gateway")))
    wait_port(PORT)
    wait_port(GATE)
    m = rig.machine(spec, work)
    r = rig.Rig(work, m, extra=m.network(), display=os.environ.get("XDISPLAY", ":99"))
    print("on", m.describe(), flush=True)
    try:
        check(until("the check", lambda: "LATEST=v1.1" in inf(hd), 120),
              "the check at the start, through the Gateway: v1.1 is the latest")
        r.shot("start")
        r.ctrl("a")
        time.sleep(1)
        r.ctrl("d")
        check(until("the update", lambda: "HAVE=v1.1" in inf(hd), 240), "^D: v1.1 downloaded, in EUPDATE.INF")
        r.shot("updated")
        dest = ci_path(hd, os.path.join("net", "eupdate"))
        names = sorted(n.upper() for n in os.listdir(dest)) if os.path.isdir(dest) else []
        check("EUPDATE.PRG" in names and "README.TXT" not in names, "unpacked into C:\\NET\\EUPDATE, the rule kept")
        log = open(ci_path(hd, "eupdate.log"), errors="replace").read()
        check("GET https://127.0.0.1:%d/repos/whomper/EUpdate" % PORT in log, "EUPDATE.LOG: the requests in proxy form")
        check("TLS.OVL" not in log or "loaded" not in log, "no TLS.OVL loaded on the 68000")
        glog.flush()
        gl = open(os.path.join(work, "updategate.log"), errors="replace").read()
        check("GET https://127.0.0.1" in gl and "/repos/" not in gl, "the Gateway's log: the host, never the path")
        r.ctrl("q")
        back = "other"
        for i in range(15):
            time.sleep(1.5)
            after = r.shot("after%02d" % i)
            back = look(after)
            if back != "desktop" and shot and gone(shot, after):
                back = "desktop"
            if back == "desktop":
                break
        check(back == "desktop", "^Q: the desktop again")
        check(not os.path.exists(ci_path(hd, "crash.log")), "no CRASH.LOG")
    finally:
        r.stop()
        m.stop()
        gw.kill()
        srv.kill()
        glog.close()


def main():
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    if spec.endswith(":low") or spec.endswith(":ttlow"):
        low()
    else:
        through_gateway()
    print("%d failed" % failed)
    sys.exit(1 if failed else 0)


main()
