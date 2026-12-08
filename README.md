# EUpdate

<img src="docs/icon.png" width="96" align="right" alt="EUpdate icon: a floppy disk, git's mark and a green arrow down">

The latest releases of GitHub repositories, straight to any Atari: a GEM program that finds repositories on
GitHub, follows the ones you choose into folders of your choice, and updates them with a click or on a schedule.

**Highlights**

- **Every Atari, the ST and STE too:** the Gateway's update service makes GitHub's TLS for it, on any machine.
- **Or TLS on the Atari itself** on any 68020 or better: a TT, a Falcon (the handshake on its DSP), a CT60, the FireBee.
- **The AERA programs, ready to follow** on its first start, each into `C:\AERA\`.
- **Find on GitHub** repositories or owners; a GitHub token is optional, kept encrypted, for more an hour.
- **Follow** a repository into a folder and see at a glance whether you are current.
- **What's new...** (^L): a release's notes from GitHub before you update.
- **Update** one, several or all with a click, or on a schedule.
- **Tags and pre-releases too:** a repository with no full release is followed, its source unpacked.
- **The right edition by itself:** the FireBee's package on a FireBee, the ST editions on an ST.
- **Every file where it belongs:** zips unpacked, accessories to `C:\`, 8+3 names; about 295 KB.

![EUpdate on a Falcon: the AERA programs followed above, repositories found below](docs/screenshot.png)

## Getting started

Download the **[latest release](https://github.com/whomper/EUpdate/releases/latest)**: `eupdate-x.y.zip`
for an ST, STE, TT or Falcon, `eupdate-x.y-firebee.zip` for the FireBee:

| File | What it is |
|---|---|
| `EUPDATE.PRG` | the program |
| `TLS.OVL` | its TLS, for a Direct connection (68020 or better) |
| `TLS060.OVL` | the same TLS built for a 68060 (CT60, CT63), loaded there instead |
| `CACERT.PEM`, `ROOTS.DAT` | the root certificates |
| `EUPDATE.HYP` | the user guide; the Help key opens it |
| `DEFAULTS.INF` | what it follows on its first start |
| `icons/` | the desktop icon |

1. Copy the files into a folder of their own; EUpdate keeps its settings there.
2. Load STinG (or run MiNT with MiNTnet).
3. Start EUpdate: **Check** (^R), then **Update** (^D). **Help** opens the guide.

**Needs:** any Atari from a 1 MB ST, a screen 640 pixels wide, STinG or MiNTnet; on an ST, the Gateway. The
guide has the rest.

## How it reaches GitHub

A 68020 or better talks to GitHub over TLS itself (`TLS.OVL`). An ST or STE can't do GitHub's TLS, so it
goes through [AERA-Gateway](https://github.com/whomper/AERA-Gateway) (1.66 or later), a Raspberry Pi on the home
network: its update service makes the secure connection to GitHub's hosts alone, and EUpdate gets the answers in
plain HTTP. A 68020 or better can use either: TLS on the Atari (a Direct connection) or the Gateway's (Settings > Gateway).

## Building

```sh
sudo apt install gcc-m68k-linux-gnu python3
make            # binary/eupdate.prg, tls.ovl, tlsfb.ovl, tls060.ovl, cacert.pem, roots.dat
make dist       # dist/eupdate-x.y.zip, as on the Releases page
```

More: [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Source

```
src/        the core: HTTP, JSON, GitHub's API, zips, updating
ui/         the GEM side: window, lists, dialogs, menus
common/     the code the AERA programs share (from AERA-Atari)
gate/       updategate, the Gateway's service for an ST
```

## Tests

`make test` runs the core on this computer; the rest is in [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Licence

EUpdate is free software under the GNU General Public License, version 2 or (at your option) any
later version, WITHOUT ANY WARRANTY; see [COPYING](COPYING). Copyright (C) 2026 AERA | Erez Yaary.

The AERA name and logos are not covered by the GPL (see
[AERA-Atari](https://github.com/whomper/AERA-Atari#licence)). GitHub is a trademark of GitHub, Inc.;
EUpdate is not affiliated with it.

It includes, under their own licences (compatible with the GPL):

- [BearSSL](common/third_party/bearssl) by Thomas Pornin: MIT licence
  ([LICENSE.txt](common/third_party/bearssl/LICENSE.txt))
- `CACERT.PEM`, the root certificates, from Mozilla's CA list (Mozilla Public License 2.0)
- the icon's mark: the Git logo by Jason Long, under the
  [Creative Commons Attribution 3.0](https://creativecommons.org/licenses/by/3.0/) licence (CC BY 3.0)

---

Part of **AERA** for Atari: [ECal](https://github.com/whomper/ECal) · [EContact](https://github.com/whomper/EContact) · [EMail](https://github.com/whomper/EMail) · [EFTP](https://github.com/whomper/EFTP) · [EHypView](https://github.com/whomper/EHypView) · [ClaudeST](https://github.com/whomper/ClaudeST) · [EWeb](https://github.com/whomper/EWeb) · [EUpdate](https://github.com/whomper/EUpdate) · [EPDF](https://github.com/whomper/EPDF) · 8-bit: [EDOS](https://github.com/whomper/EDOS) · [EFTP_XL](https://github.com/whomper/EFTP_XL) · Gateway: [AERA-Gateway](https://github.com/whomper/AERA-Gateway)
