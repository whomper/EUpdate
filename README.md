# EUpdate

<img src="docs/icon.png" width="96" align="right" alt="EUpdate icon: a floppy disk, git's mark and a green arrow down">

Your Atari, always up to date. Follow the programs you use on GitHub, and EUpdate brings every new release home:
downloaded, unpacked and put where it belongs, with a click or by itself, on anything from an 8 MHz ST to a CT60, a V4SA or a FireBee.

**Highlights**

- **Updates in one click, or none at all:** follow a program once, and **Update** (^D) fetches its new release; set a check at start, iconify the window, and its icon tells you how many have news.
- **GitHub straight from your Atari, no PC in between:** a TT, a Falcon, a CT60, a CT63 or the FireBee talks to GitHub securely by itself; an ST or STE through the AERA Gateway.
- **The whole AERA family, ready on the first start:** EMail, EWeb, EPDF and the rest are already followed, each into its own folder under `C:\AERA\`.
- **Find anything on GitHub:** search by name or by owner, see the stars and when each last changed, and double-click to follow; or drop a link from a web page on the window.
- **Every file in its place:** zips unpacked, accessories to `C:\`, an ST edition left out on a Falcon, long names made 8+3; rules like `*.ACC -> C:\` for the rest.
- **The right edition for your machine:** on a FireBee, the FireBee's own package of each AERA program, and the standard one everywhere else, without you choosing.
- **Safe, even if the power goes:** every file is written under a name of its own and only then renamed over the old one, so a reset never leaves half a program.
- **What's new... before you update** (^L): the release notes from GitHub, in the window, newest first.

![EUpdate on a Falcon: the AERA programs followed, four new releases waiting, and EUpdate's release notes below](docs/screenshot.png)

## Getting started

Download the **[latest release](https://github.com/whomper/EUpdate/releases/latest)**: `eupdate-x.y.zip`
for an ST, STE, TT, Falcon, CT60, CT63 or V4SA, `eupdate-x.y-firebee.zip` for the FireBee:

| File | What it is |
|---|---|
| `EUPDATE.PRG` | the program |
| `TLS.OVL` | its TLS, for a Direct connection (68020 or better) |
| `TLS060.OVL` | the same TLS for a 68060 (CT60, CT63), from the next release |
| `CACERT.PEM`, `ROOTS.DAT` | the root certificates |
| `EUPDATE.HYP` | the user guide; the Help key opens it |
| `DEFAULTS.INF` | what it follows on its first start |
| `icons/` | the desktop icon |

1. Copy the files into a folder of their own; EUpdate keeps its settings there.
2. Load STinG (or run MiNT with MiNTnet).
3. Start EUpdate: **Check** (^R), then **Update** (^D). **Help** opens the guide.

**Needs:** any Atari from a 1 MB ST, a screen 640 pixels wide, STinG or MiNTnet; on an ST, the Gateway.

## How it reaches GitHub

A 68020 or better talks to GitHub over TLS itself (`TLS.OVL`, a Direct connection). An ST or STE goes
through the [AERA Gateway](https://github.com/whomper/AERA-Gateway) (1.66 or later) on the home network: its
update service makes the secure connection to GitHub's hosts alone and answers in plain HTTP. Settings > Gateway
chooses either.

## Building

```sh
sudo apt install gcc-m68k-linux-gnu python3
make            # binary/eupdate.prg, tls.ovl, tlsfb.ovl, tls060.ovl, cacert.pem, roots.dat
make dist       # dist/eupdate-x.y.zip, as on the Releases page
```

More: [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Source

```
src/        the core: JSON, GitHub's API, zips, updating
ui/         the GEM side: window, lists, dialogs, menus
common/     the code the AERA programs share (from AERA-Atari), HTTP and TLS among it
gate/       updategate, the Gateway's service for an ST
```

## Tests

EUpdate is tested on a real Falcon and in daily use there, and on the family's emulated machines
(the ST, the TT, the FireBee and a 68060). `make test` runs the core on this computer; the rest is in
[docs/DEVELOPING.md](docs/DEVELOPING.md).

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

Part of **AERA** for Atari: [ECal](https://github.com/whomper/ECal) · [EContact](https://github.com/whomper/EContact) · [EMail](https://github.com/whomper/EMail) · [EFTP](https://github.com/whomper/EFTP) · [EHypView](https://github.com/whomper/EHypView) · [ClaudeST](https://github.com/whomper/ClaudeST) · [EWeb](https://github.com/whomper/EWeb) · [EUpdate](https://github.com/whomper/EUpdate) · [EPDF](https://github.com/whomper/EPDF) · [EBackup](https://github.com/whomper/EBackup) · [EPlay](https://github.com/whomper/EPlay) · [EVideo](https://github.com/whomper/EVideo) · 8-bit: [EDOS](https://github.com/whomper/EDOS) · [EFTP_XL](https://github.com/whomper/EFTP_XL) · Gateway: [AERA-Gateway](https://github.com/whomper/AERA-Gateway)
