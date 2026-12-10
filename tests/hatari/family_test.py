#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""EUPDATE.PRG updating the AERA family as on the reference Falcon, on its own:
stand-in releases of the family (tests/github/standin_family.py: each
app's file names, sizes like the real ones', made-up bytes), served by
tests/family_server.py as GitHub serves them (TLS with a chain like
GitHub's, the files from a second host at signed addresses, idle
connections closed), the network at a NetUSBee's pace through FAKESTNG,
and the rules EUpdate suggests: the ST editions left out, the accessories
into C:\\. The check at the start downloads all that is new (FETCH=1).
Each release is two zips (name-x.y.zip and name-x.y-firebee.zip, the same
names; the guidelines 7.4): on a Falcon the FireBee's is never taken; on
FireBee:16 (machines.py's stand-in, the _CF_ cookie) it alone is. There EUPDATE.PRG is make cftest's (without its FireBee alert),
over plain HTTP, PLAIN=1 for tests/family_server.py: the stand-in, a 68060
without the 060 package, runs neither TLSFB.OVL's ColdFire code nor
TLS.OVL's 64-bit multiplies (exception 61 at the first handshake).
2.10-2.14's EUPDFB.PRG beside the EUPDATE.PRG written goes, and on the
FireBee an alert says which to start.
No other AERA program is fetched or loaded (decided 8 Nov 2026; the
guidelines 1.2): the real ones together, as accessories too, are the
hub's family checks (AERA-Atari, common/tests/family/acc_all.py).

    family_test.py WORK [MACHINE]      (MACHINE: Falcon:16, FireBee:16, ST-1:mono; Xvfb, xdotool)

On an ST (ST-1:mono: 1 MB, the family's smallest) EUPDATE.PRG has no Direct
connection: the same releases come through the Gateway's update service,
the rules an ST's (the Falcon editions left out), and a release bigger than
the ST's memory (EWeb's, some 4.8 MB) goes to the disk as it comes.

the reference TOS 4.04 and NVDI are used when this machine has them
(machines.py: ~/.aera/tos, AERA_WITH_NVDI=1); EmuTOS otherwise.
"""
import os
import socket
import shutil
import subprocess
import sys
import time

import rig
from machines import ci_path      # EUpdate writes lowercase names (6.6); Hatari keeps the case
from gui_test import wait_port, check, TOP

work = os.path.abspath(sys.argv[1])
spec = sys.argv[2] if len(sys.argv) > 2 else "Falcon:16"
FB = spec.startswith("FireBee")
ST = spec.startswith("ST")  # an 8 MHz ST: through the Gateway (gate/updategate.py), 29 Nov 2026
GATE = 18770
MARK = b"FireBee"           # a FireBee package's file starts so (standin_family.py)
PORT = 18760
FILES_HOST = "127.0.0.2"      # GitHub's files are on a host of their own
# the family as a first start follows it (defaults.inf): two current, the others not yet downloaded
FOLLOW = (("ECal", True), ("EContact", True), ("EMail", False), ("EFTP", False), ("EHypView", False),
          ("ClaudeST", False), ("EWeb", False), ("EPDF", False), ("EUpdate", False))
# the rules EUpdate suggests for them on a Falcon (update.c, up_suggest)
SKIP = {"ECal": "ECALST.ACC", "EContact": "ECONTST.ACC", "EMail": "EMAILST.PRG", "EFTP": "EFTPST.PRG",
        "EWeb": "EWEBST.PRG"}
ACCS = ("ECal", "EContact", "EHypView")   # their .ACC into C:\ by a rule
ROW1 = 127                  # the Following list's first row (ECal), on a 640 x 480 screen
PANE = (8, 320, 596, 470)   # the lower pane's rows


def changed(a, b, box):
    """the share of pixels in box that differ between two screenshots"""
    from PIL import Image, ImageChops
    x, y = Image.open(a).convert("RGB"), Image.open(b).convert("RGB")
    d = ImageChops.difference(x.crop(box), y.crop(box)).convert("L").point(lambda v: 255 if v else 0)
    return d.histogram()[255] / float((box[2] - box[0]) * (box[3] - box[1]))


def certs():
    """a chain like GitHub's: root, an RSA-4096 intermediate, the leaf"""
    def ossl(*a):
        subprocess.run(["openssl"] + list(a), check=True, capture_output=True, cwd=work)
    open(os.path.join(work, "ca.cnf"), "w").write("basicConstraints=critical,CA:TRUE\nkeyUsage=critical,keyCertSign,cRLSign\n")
    open(os.path.join(work, "leaf.cnf"), "w").write("subjectAltName=DNS:127.0.0.1,IP:127.0.0.1,DNS:127.0.0.2,IP:127.0.0.2\nbasicConstraints=CA:FALSE\n")
    ossl("req", "-x509", "-newkey", "rsa:4096", "-nodes", "-days", "2", "-subj", "/CN=Test Root", "-keyout", "root.key",
         "-out", "root.pem", "-addext", "basicConstraints=critical,CA:TRUE", "-addext", "keyUsage=critical,keyCertSign,cRLSign")
    ossl("req", "-newkey", "rsa:4096", "-nodes", "-subj", "/CN=Test Intermediate", "-keyout", "int.key", "-out", "int.csr")
    ossl("x509", "-req", "-in", "int.csr", "-CA", "root.pem", "-CAkey", "root.key", "-CAcreateserial", "-days", "2",
         "-out", "int.pem", "-extfile", "ca.cnf")
    ossl("req", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=127.0.0.1", "-keyout", "leaf.key", "-out", "leaf.csr")
    ossl("x509", "-req", "-in", "leaf.csr", "-CA", "int.pem", "-CAkey", "int.key", "-CAcreateserial", "-days", "2",
         "-out", "leaf.pem", "-extfile", "leaf.cnf")
    with open(os.path.join(work, "chain.pem"), "w") as f:
        f.write(open(os.path.join(work, "leaf.pem")).read() + open(os.path.join(work, "int.pem")).read())
    # and an ECDSA P-256 leaf, as GitHub has both: which one a hello gets
    # shows in the log (a stock Falcon, 1 Nov 2026: GitHub's ECDSA
    # signature took its DSP 5.5 s, and every handshake ran out of time)
    ossl("ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", "ecleaf.key")
    ossl("req", "-new", "-key", "ecleaf.key", "-subj", "/CN=127.0.0.1", "-out", "ecleaf.csr")
    ossl("x509", "-req", "-in", "ecleaf.csr", "-CA", "int.pem", "-CAkey", "int.key", "-CAcreateserial", "-days", "2",
         "-out", "ecleaf.pem", "-extfile", "leaf.cnf")
    with open(os.path.join(work, "ecchain.pem"), "w") as f:
        f.write(open(os.path.join(work, "ecleaf.pem")).read() + open(os.path.join(work, "int.pem")).read())


def port_taken(port):
    s = socket.socket()
    try:
        return s.connect_ex(("127.0.0.1", port)) == 0
    finally:
        s.close()


class StDone(Exception):
    """an ST's run has had its checks"""


def main():
    # another family_test's servers on these ports would answer with its
    # own CA's chain: every check then fails on the certificate
    taken = [p for p in (PORT, PORT + 1) if port_taken(p)]
    if taken:
        sys.exit("family_test: %s %s in use (another family_test running?)" %
                 ("ports" if len(taken) > 1 else "port", " and ".join(map(str, taken))))
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    cache = os.path.join(work, "releases")
    subprocess.run([sys.executable, os.path.join(TOP, "tests", "github", "standin_family.py"), cache], check=True)
    certs()
    hd = os.path.join(work, "hd")
    os.makedirs(hd)
    shutil.copy(os.environ.get("PRG", os.path.join(TOP, "build", "cft", "eupdate.prg") if FB else
                               os.path.join(TOP, "binary", "eupdate.prg")), os.path.join(hd, "eupdate.prg"))
    shutil.copy(os.path.join(TOP, "binary", "tls.ovl"), os.path.join(hd, "tls.ovl"))
    if FB:      # what common's tls_ovl.c loads where _CF_ is (at the first job; no handshake here)
        shutil.copy(os.path.join(TOP, "binary", "tls.ovl"), os.path.join(hd, "tlsfb.ovl"))
    # 2.10-2.14's FireBee edition, beside where EUpdate's package goes
    os.makedirs(os.path.join(hd, "NET", "EUPDATE"))
    with open(os.path.join(hd, "NET", "EUPDATE", "eupdfb.prg"), "wb") as f:
        f.write(b"2.14's")
    shutil.copy(os.path.join(work, "root.pem"), os.path.join(hd, "cacert.pem"))
    tags = {r: open(os.path.join(cache, r, "TAG")).read().strip() for r, _ in FOLLOW}
    # an ST edition copied by hand beside its program (the guidelines 7.4):
    # replaced once the release has TLS.OVL and no ST edition
    os.makedirs(os.path.join(hd, "NET", "EFTP"))
    with open(os.path.join(hd, "NET", "EFTP", "EFTPST.PRG"), "wb") as f:
        f.write(b"by hand")
    eftp = [n.upper() for n in os.listdir(os.path.join(cache, "EFTP", "ref"))]  # any case (6.6)
    one_for_all = "TLS.OVL" in eftp and "EFTPST.PRG" not in eftp
    with open(os.path.join(hd, "eupdate.inf"), "w", newline="") as f:
        f.write("[OPTIONS]\r\nNATFEATS=1\r\nCHECK=1\r\nFETCH=1\r\nLOG=1\r\nAPIBASE=%s://127.0.0.1:%d\r\n" % ("http" if FB else "https", PORT))
        if ST:
            f.write("FALCON=0\r\nGATE=127.0.0.1\r\nGATEPORT=%d\r\n" % GATE)
        for repo, have in FOLLOW:
            # EHypView's UNZIP off: an AERA release of zips alone is unpacked anyway
            f.write("[REPO]\r\nREPO=whomper/%s\r\nFOLDER=C:\\NET\\%s\r\nUNZIP=%d\r\nHAVE=%s\r\n" %
                    (repo, repo.upper()[:8], repo != "EHypView", tags[repo] if have else ""))
            if repo in SKIP:       # an ST leaves the other edition out (up_suggest)
                f.write("RULE=%s;-\r\n" % (SKIP[repo].replace("ST.", ".") if ST else SKIP[repo]))
            if repo in ACCS:
                f.write("RULE=*.ACC;C:\\\r\n")
    chain, key = os.path.join(work, "chain.pem"), os.path.join(work, "leaf.key")
    srv = [subprocess.Popen([sys.executable, os.path.join(TOP, "tests", "family_server.py"), str(port), str(PORT + 1),
                             cache, chain, key, os.path.join(work, "ecchain.pem"), os.path.join(work, "ecleaf.key")],
                            stdout=subprocess.DEVNULL, env=dict(os.environ, FILES_HOST=FILES_HOST, PLAIN="1" if FB else ""))
           for port in (PORT, PORT + 1)]
    if ST:      # the Gateway's update service: TLS to the stand-ins, checked against their root
        srv.append(subprocess.Popen([sys.executable, os.path.join(TOP, "gate", "updategate.py"), "--port", str(GATE),
                                     "--bind", "127.0.0.1", "--host", "127.0.0.1", "--host", FILES_HOST,
                                     "--allow-local", "--cafile", os.path.join(work, "root.pem")],
                                    stderr=subprocess.DEVNULL,
                                    env=dict(os.environ, PYTHONPATH=os.path.join(TOP, "gateway"))))
        wait_port(GATE)
    wait_port(PORT)
    wait_port(PORT + 1, FILES_HOST)
    os.environ["AERA_WITH_ACCS"] = ""         # EUpdate alone: no AERA accessory beside it (1.2)
    m = rig.machine(spec, work)
    r = rig.Rig(work, m, display=os.environ.get("XDISPLAY", ":99"),
                extra=m.network(rate=int(os.environ.get("RATE", "100000"))))   # a NetUSBee's pace
    print("on", m.describe(), flush=True)
    print("the case: the AERA family's releases, each app's files and sizes (heavy; docs/DEVELOPING.md)", flush=True)
    try:
        inf = ""
        for i in range(int(os.environ.get("WAIT", "150"))):
            time.sleep(10)
            inf = open(ci_path(hd, "eupdate.inf"), errors="replace").read()   # lines end "\n" here
            if inf.count("HAVE=v") == len(FOLLOW):
                break
        time.sleep(10)
        end = r.shot("end")
        if FB:
            # the alert: EUpdate is EUPDATE.PRG on the FireBee too
            r.key(rig.K["RETURN"])
            time.sleep(3)
            gone = changed(end, r.shot("end-ok"), (160, 160, 480, 320))
            check(gone > 0.05, "the alert (EUPDFB.PRG gone, start EUPDATE.PRG) answered (%.2f changed)" % gone)
        have = {}
        for part in inf.split("[REPO]")[1:]:
            lines = dict(l.split("=", 1) for l in part.split("\n") if "=" in l and not l.startswith(";"))
            have[lines.get("REPO", "")] = lines.get("HAVE", "")
        for repo, _ in FOLLOW:
            check(have.get("whomper/" + repo) == tags[repo], "%s %s downloaded" % (repo, tags[repo]))
        if ST:
            check(os.path.exists(ci_path(hd, "NET/EMAIL/emailst.prg")) and
                  not os.path.exists(ci_path(hd, "NET/EMAIL/email.prg")), "on an ST: EMAILST.PRG, not EMAIL.PRG")
            log = open(ci_path(hd, "eupdate.log"), errors="replace").read()
            check("TLS.OVL" not in log or " loaded" not in log, "no TLS.OVL loaded on the 68000")
            big = max(os.path.getsize(os.path.join(d, n)) for d, _, fs in os.walk(cache) for n in fs
                      if n.endswith(".zip"))
            check(os.path.exists(ci_path(hd, "NET/EWEB/eweb.hyp")) or os.path.exists(ci_path(hd, "NET/EWEB/ewebst.prg")),
                  "EWeb's release, %d KB, more than the ST's memory, through the disk" % (big // 1024))
            for l in log.split("\n"):
                if "free: ST RAM" in l:
                    print("     the machine:", l.split(" -- ")[-1][:160], flush=True)
                    break
            check(not os.path.exists(ci_path(hd, "crash.log")), "no CRASH.LOG")
            raise StDone()
        check(not os.path.exists(ci_path(hd, "NET/EMAIL/emailst.prg")), "the ST editions left out")
        check(FB or os.path.exists(ci_path(hd, "sigs.dat")), "the checked signatures kept in SIGS.DAT")
        # this machine's package, every file
        wrong = []
        for d, _, fs in os.walk(os.path.join(hd, "NET")):
            for n in fs:
                p = os.path.join(d, n)
                if n.lower() in ("eftpst.prg",):
                    continue
                if open(p, "rb").read(len(MARK)) == MARK and not FB or \
                        n.lower().endswith((".prg", ".acc", ".hyp")) and FB and open(p, "rb").read(len(MARK)) != MARK:
                    wrong.append(os.path.relpath(p, hd))
        for n in ("ehypview.acc", "ecal.acc", "econtact.acc"):
            p = ci_path(hd, n)
            if os.path.exists(p) and (open(p, "rb").read(len(MARK)) == MARK) != FB:
                wrong.append(n)
        check(not wrong, "every file from the %s package%s" % ("FireBee's" if FB else "standard",
                                                               (": not " + " ".join(wrong)) if wrong else ""))
        check(FB == (open(ci_path(hd, "NET/EMAIL/tls.ovl"), "rb").read(len(MARK)) == MARK),
              "EMail's TLS.OVL the %s" % ("FireBee's" if FB else "standard"))
        o60 = [a for a, repo in (("EMAIL", "EMail"), ("EUPDATE", "EUpdate"))
               if not os.path.exists(ci_path(hd, "NET/%s/tls060.ovl" % a)) or
               open(ci_path(hd, "NET/%s/tls060.ovl" % a), "rb").read() !=
               open(os.path.join(cache, repo, "ref", "tls060.ovl"), "rb").read()]
        check(len(o60) == 2 if FB else not o60,
              "TLS060.OVL, the 68060's, %s" % ("not in the FireBee's package" if FB else "unpacked beside TLS.OVL" +
                                               ((": not in " + " ".join(o60)) if o60 else "")))
        check(FB == (open(ci_path(hd, "NET/EPDF/econvert/econvert.prg"), "rb").read(len(MARK)) == MARK),
              "EPDF's ECONVERT\\ECONVERT.PRG from the zip's folder, the %s" % ("FireBee's" if FB else "standard"))
        check(not os.path.exists(ci_path(hd, "NET/EUPDATE/eupdfb.prg")) and
              os.path.exists(ci_path(hd, "NET/EUPDATE/eupdate.prg")),
              "2.14's EUPDFB.PRG gone, EUPDATE.PRG in its place")
        check(os.path.exists(ci_path(hd, "ehypview.acc")) and
              os.path.getsize(ci_path(hd, "ehypview.acc")) ==
              os.path.getsize(ci_path(os.path.join(cache, "EHypView", "ref"), "ehypview.acc")) +
              (len(MARK) if FB else 0),
              "EHYPVIEW.ACC into C:\\, by its rule")
        st = os.path.exists(ci_path(hd, "NET/EFTP/eftpst.prg"))
        if one_for_all:
            ovl = "NET/EFTP/tls.ovl"
            check(os.path.exists(ci_path(hd, ovl)) and
                  os.path.getsize(ci_path(hd, ovl)) ==
                  os.path.getsize(ci_path(os.path.join(cache, "EFTP", "ref"), "tls.ovl")) +
                  (len(MARK) if FB else 0),
                  "EFTP %s: %s beside EFTP.PRG" % (tags["EFTP"], os.path.basename(ovl).upper()))
            check(not st, "EFTP %s: the hand-copied EFTPST.PRG replaced" % tags["EFTP"])
            log = open(ci_path(hd, "eupdate.log"), errors="replace").read()
            check("eftpst.prg replaced by eftp.prg" in log.lower(), "and the log says so")
        else:
            check(st, "EFTP %s still has its ST edition: the hand-copied one kept" % tags["EFTP"])
        # the hello asks for RSA certificates, DSP or not: GitHub's ECDSA
        # signature took a stock Falcon's DSP 5.5 s (common's conn.c)
        log = open(ci_path(hd, "eupdate.log"), errors="replace").read()
        check(FB or ("RSA-2048 signature" in log and "ECDSA" not in log),
              "GitHub's RSA certificate asked for, not its ECDSA one")
        # What's new... (^L, 21 Nov 2026): ECal's row, its notes in the
        # lower pane from GitHub's list of releases, Backspace gives Find's
        # pane back as it was
        r.click(100, ROW1)
        time.sleep(2)
        before = r.shot("notes-before")
        # its tip, once the pointer has moved and rests: the hint on its second line
        r.move(140, ROW1)
        time.sleep(3)
        tip = changed(before, r.shot("notes-tip"), (140, ROW1 + 8, 640, ROW1 + 60))
        check(tip > 0.05, "the row's tip shown (%.2f under the pointer changed)" % tip)
        r.move(100, ROW1)
        time.sleep(2)
        r.ctrl("l")
        time.sleep(int(os.environ.get("NOTES_WAIT", "40")))
        notes = r.shot("notes")
        log = open(ci_path(hd, "eupdate.log"), errors="replace").read()
        check("GET /repos/whomper/ECal/releases?per_page=10 " in log, "What's new: GitHub's list of ECal's releases asked")
        moved = changed(before, notes, PANE)
        check(moved > 0.01, "What's new: the notes in the lower pane (%.3f of it changed)" % moved)
        r.key(rig.K["BACKSPACE"])
        time.sleep(3)
        back = changed(before, r.shot("notes-back"), PANE)
        check(back < 0.002, "Backspace: Find's pane as it was (%.4f differs)" % back)
        # the quit, each step in the log at once, and no crash after it
        # (EFTP's and EMail's bombs at quit, 10 Nov 2026: the catcher
        # left in a chain another program hooked over it)
        r.ctrl("q")
        time.sleep(8)
        log = open(ci_path(hd, "eupdate.log"), errors="replace").read()
        check("quit: out of the AES" in log and "quit: the crash catcher off" in log,
              "the quit's steps in EUPDATE.LOG, to the AES's end")
        check(not os.path.exists(ci_path(hd, "crash.log")), "no CRASH.LOG after the quit")
    except StDone:
        pass                # an ST's run: the Falcon's window checks don't apply
    finally:
        r.stop()
        m.stop()
        for s in srv:
            s.kill()
    print("%d failed" % __import__("gui_test").fails)
    sys.exit(__import__("gui_test").fails != 0)


if __name__ == "__main__":
    main()
