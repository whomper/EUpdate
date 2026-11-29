#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 AERA | Erez Yaary
"""make itest: eupd-cli (EUpdate's core on this computer) against
tests/server.py, once over HTTP and once over TLS with a certificate
authority of the test's own: finding repositories and owners, an
owner's list, the latest release, no release, no repository, the hour's
limit, a wrong token, and a download unpacked into a folder; and over
TLS, servers it must refuse before anything is sent (a certificate of
an authority it doesn't know, one for another name)."""
import os
import shutil
import subprocess
import sys
import time

H = os.path.dirname(os.path.abspath(__file__))
CLI = os.path.abspath(sys.argv[1])
W = os.path.join(H, "..", "build", "itest")
fails = 0
GATE = []                   # ["-g", "127.0.0.1:18764"]: through updategate


def check(cond, what):
    global fails
    print(("ok   " if cond else "FAIL ") + what)
    fails += not cond


def cli(base, ca, *args, token=None, env=None):
    cmd = [CLI, "-b", base, "-c", ca, "-l", os.path.join(W, "EUPDATE.LOG")] + GATE
    if token:
        cmd += ["-t", token]
    r = subprocess.run(cmd + list(args), capture_output=True, text=True, errors="replace", timeout=60,
                       env=dict(os.environ, **(env or {})))
    return r.returncode, r.stdout, r.stderr


def certs():
    def ossl(*a):
        subprocess.run(["openssl"] + list(a), check=True, capture_output=True)
    ossl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=EUpdate test CA",
         "-keyout", "ca.key", "-out", "ca.pem", "-addext", "basicConstraints=critical,CA:TRUE",
         "-addext", "keyUsage=critical,keyCertSign,cRLSign")
    ossl("req", "-newkey", "rsa:2048", "-nodes", "-subj", "/CN=localhost", "-keyout", "srv.key", "-out", "srv.csr")
    open("ext.cnf", "w").write("subjectAltName=DNS:localhost\nbasicConstraints=CA:FALSE\n")
    ossl("x509", "-req", "-in", "srv.csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial",
         "-days", "2", "-out", "srv.pem", "-extfile", "ext.cnf")
    # an authority EUpdate isn't given
    ossl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=Someone else's CA",
         "-keyout", "other.key", "-out", "other.pem", "-addext", "basicConstraints=critical,CA:TRUE",
         "-addext", "keyUsage=critical,keyCertSign,cRLSign")


def refused():
    """a server EUpdate must not trust: the connection ends after the
    handshake, before the request, so the token never reaches it (the
    chain is checked after the handshake, tls.c)"""
    auth = os.path.join(W, "auth.log")
    rc, out, err = cli("https://localhost:18732", os.path.join(W, "other.pem"), "latest", "whomper/EUpdate",
                       token="good-token")
    check(rc == 1 and "certificate" in err.lower(), "an authority it doesn't know: refused (%s)" % err.strip().splitlines()[-1])
    rc, out, err = cli("https://127.0.0.1:18732", os.path.join(W, "ca.pem"), "latest", "whomper/EUpdate",
                       token="good-token")
    check(rc == 1 and "server name" in err.lower(), "a certificate for another name: refused (%s)" % err.strip().splitlines()[-1])
    sent = open(auth).read() if os.path.exists(auth) else ""
    check("good-token" not in sent, "and the token reached neither")


def first_fails(ca):
    """a job's first connection fails, and the rows after it work (31
    Oct 2026): the request is made once more, on a new connection"""
    print("-- the first connection fails")
    rc, out, err = cli("https://localhost:18733", ca, "latest", "whomper/EUpdate")
    check(rc == 0 and out.startswith("v1.1\t"), "no answer to the first request: asked once more (%s)" %
          (err.strip().splitlines() or ["ok"])[-1])
    rc, out, err = cli("https://localhost:18733", ca, "latest", "whomper/EUpdate", env={"EUPD_OPEN_FAILS": "1"})
    check(rc == 0 and out.startswith("v1.1\t"), "the first connection not opened: opened once more (%s)" %
          (err.strip().splitlines() or ["ok"])[-1])
    rc, out, err = cli("https://localhost:18733", ca, "latest", "whomper/EUpdate", env={"EUPD_OPEN_FAILS": "2"})
    check(rc == 1 and "can't find" in err, "and not a third time")
    log = open(os.path.join(W, "EUPDATE.LOG"), errors="replace").read()
    check("once more, on a new connection" in log, "the log says why")


def run(base, ca):
    print("--", base)
    rc, out, err = cli(base, ca, "repos", "eftp")
    check(rc == 0 and out.startswith("whomper/EFTP\t12\t"), "repositories by name")
    check("whomper/EFTP_XL\t3" in out and "someone/eftp-tools" in out, "all three, a long description cut")
    rc, out, err = cli(base, ca, "owners", "whomper")
    check(rc == 0 and "whomper\tperson" in out and "atari-org\torganisation" in out, "owners")
    rc, out, err = cli(base, ca, "owner", "someone")
    check(rc == 0 and out.count("someone/R") == 40, "an owner's 40 repositories, chunked and gzip'ed")
    rc, out, err = cli(base, ca, "owner", "nobody")
    check(rc == 1 and "no one called nobody" in err, "no such owner")
    rc, out, err = cli(base, ca, "latest", "whomper/EUpdate")
    check(rc == 0 and out.startswith("v1.1\t2026-10-21\tEUpdate 1.1") and "EUpdate-1.1.zip" in out, "the latest release")
    rc, out, err = cli(base, ca, "latest", "whomper/EDOS")
    check(rc == 0 and "no release yet" in out, "no release")
    rc, out, err = cli(base, ca, "latest", "whomper/Nothing")
    check(rc == 0 and "no such repository" in out, "no repository")
    # no full release: its newest pre-release; none at all: its newest tag (decided 22 Nov 2026)
    rc, out, err = cli(base, ca, "latest", "someone/Beta")
    check(rc == 0 and out.startswith("v0.2-beta\t") and "BETA.PRG" in out, "pre-releases only: the newest")
    rc, out, err = cli(base, ca, "latest", "someone/u6e")
    check(rc == 0 and out.startswith("v0.9.10-beta\t") and "v0.9.10-beta.zip" in out, "tags only: the newest by version")
    rc, out, err = cli(base, ca, "notes", "someone/Beta")
    check(rc == 0 and out.startswith("2\n") and "the second beta" in out and "v0.3" not in out, "a beta's notes")
    rc, out, err = cli(base, ca, "notes", "someone/u6e")
    check(rc == 0 and "only tags" in out + err, "no notes for tags")
    src = os.path.join(W, "src")
    shutil.rmtree(src, ignore_errors=True)
    rc, out, err = cli(base, ca, "get", "someone/u6e", src, token="good-token")
    check(rc == 0 and "have v0.9.10-beta" in out, "a tag's source downloaded (chunked, its size not said)")
    check(sorted(os.listdir(src)) == ["GAME.PRG", "docs"] and
          open(os.path.join(src, "docs", "README.TXT"), "rb").read() == b"u6e v0.9.10-beta",
          "unpacked into the folder itself, its top folder dropped")
    rc, out, err = cli(base, ca, "latest", "whomper/Limit")
    check(rc == 1 and "limit" in err, "the hour's limit")
    # What's new...: the releases newer than the one had, no draft or pre-release, Markdown made plain
    rc, out, err = cli(base, ca, "notes", "whomper/EUpdate", "v1.0")
    check(rc == 0 and out.startswith("2\n\fv1.1 - EUpdate 1.1 (2026-10-21)\nWhat is new: ") and
          "\fv1.0.1 - EUpdate 1.0.1 (2026-10-10)\nFixes\n\n- Faster unzip\n- ^D again\n" in out and
          "v9.9" not in out and "beta" not in out and "v1.0 (" not in out, "what is new since v1.0")
    rc, out, err = cli(base, ca, "notes", "whomper/EUpdate")
    check(rc == 0 and out.startswith("3\n") and "\fv1.0 (2026-10-01)\n(no notes)\n" in out, "all of them, none had")
    rc, out, err = cli(base, ca, "notes", "whomper/EUpdate", "v1.1")
    check(rc == 0 and out.startswith("1\n\fv1.1 - EUpdate 1.1") and "v1.0.1" not in out, "the latest had: its own notes")
    rc, out, err = cli(base, ca, "notes", "whomper/Nothing")
    check(rc == 1 and "no such repository" in err, "what is new of no repository")
    rc, out, err = cli(base, ca, "latest", "whomper/EUpdate", token="bad-token")
    check(rc == 1 and "token" in err, "a wrong token")
    dest = os.path.join(W, "dest")
    shutil.rmtree(dest, ignore_errors=True)
    rc, out, err = cli(base, ca, "get", "whomper/EUpdate", dest, token="good-token")
    check(rc == 0 and "have v1.1" in out, "downloaded with a token (not sent on to the file's host)")
    check(sorted(os.listdir(dest)) == ["EUPDATE.PRG", "icons"] and
          os.path.getsize(os.path.join(dest, "icons", "README.TXT")) == 4400, "the zip unpacked, 8+3 names as they came (6.6)")
    rc, out, err = cli(base, ca, "get", "whomper/EUpdate", dest, "*.HYP")
    check(rc == 0 and os.path.getsize(os.path.join(dest, "EUPDATE.HYP")) == 5124, "the files a pattern names")


def through_gateway():
    """an ST's way (the guidelines 7.3): plain HTTP to the Gateway's
    update service (gate/updategate.py, with gateway/'s aeragate.py), which
    makes the TLS connection and checks the certificate; the same run, and
    the token still not past a redirect"""
    global GATE
    gw = subprocess.Popen([sys.executable, os.path.join(H, "..", "gate", "updategate.py"), "--port", "18764",
                           "--bind", "127.0.0.1", "--host", "localhost", "--allow-local",
                           "--cafile", os.path.join(W, "ca.pem"), "-v"],
                          stderr=subprocess.PIPE, text=True,
                          env=dict(os.environ, PYTHONPATH=os.path.join(H, "..", "gateway")))
    try:
        gw.stderr.readline()                     # "updategate 1.0 listening..."
        GATE = ["-g", "127.0.0.1:18764"]
        os.remove(os.path.join(W, "auth.log")) if os.path.exists(os.path.join(W, "auth.log")) else None
        # the Atari's CACERT.PEM isn't needed: the Gateway checks (a wrong one given)
        run("https://localhost:18732", os.path.join(W, "other.pem"))
        rc, out, err = cli("https://example.org", os.path.join(W, "ca.pem"), "latest", "whomper/EUpdate")
        check(rc == 1 and "The Gateway: goes to GitHub only, not to example.org" in err, "the Gateway goes to GitHub alone, and says so")
    finally:
        GATE = []
        gw.kill()
    rc, out, err = cli("https://localhost:18732", os.path.join(W, "ca.pem"), "latest", "whomper/EUpdate",
                       token="good-token")
    rc, out, err = subprocess.run([CLI, "-g", "127.0.0.1:18764", "-b", "https://localhost:18732", "latest",
                                   "whomper/EUpdate"], capture_output=True, text=True).returncode, "", ""
    check(rc == 1, "no Gateway there: an error, not a hang")


def main():
    shutil.rmtree(W, ignore_errors=True)
    os.makedirs(W)
    os.chdir(W)
    certs()
    plain = subprocess.Popen([sys.executable, os.path.join(H, "server.py"), "18731"], stdout=subprocess.PIPE)
    tls = subprocess.Popen([sys.executable, os.path.join(H, "server.py"), "18732", "srv.pem", "srv.key"],
                           stdout=subprocess.PIPE, env=dict(os.environ, AUTH_LOG=os.path.join(W, "auth.log")))
    # the first request it is sent gets no answer
    flaky = subprocess.Popen([sys.executable, os.path.join(H, "server.py"), "18733", "srv.pem", "srv.key"],
                             stdout=subprocess.PIPE, env=dict(os.environ, DROP_FIRST="1"))
    try:
        plain.stdout.readline()
        tls.stdout.readline()
        flaky.stdout.readline()
        run("http://127.0.0.1:18731", os.path.join(W, "ca.pem"))
        os.remove(os.path.join(W, "auth.log")) if os.path.exists(os.path.join(W, "auth.log")) else None
        refused()
        run("https://localhost:18732", os.path.join(W, "ca.pem"))
        log = open(os.path.join(W, "EUPDATE.LOG"), errors="replace").read()
        check("good-token" not in log, "the token is not in the log")
        first_fails(os.path.join(W, "ca.pem"))
        through_gateway()
    finally:
        plain.kill()
        tls.kill()
        flaky.kill()
    print("%d failed" % fails)
    sys.exit(fails != 0)


if __name__ == "__main__":
    main()
