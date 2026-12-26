# Notes for working on EUpdate

EUpdate is one of the AERA Atari apps (ECal, EContact, EMail, EFTP, EHypView, ClaudeST, EWeb, EPDF). They are meant to
look and behave as one family.

## For every AERA app

These come from AERA-Atari's repo template and are the same in every app's CLAUDE.md.

- **Follow the AERA Atari app guidelines** ([ATARI-APP-GUIDELINES.md](https://github.com/whomper/AERA-Atari/blob/main/standards/ATARI-APP-GUIDELINES.md)). Pay most
  attention to:
  - About box
  - family shortcuts
  - PRG/ACC rules
  - context menus
  - VA_START, help, alerts
  - INF location

  When a change touches one of these, do it the guideline's way, even if the old code here did it
  differently.
- **Speed is set by the stock machines** (decided 26 Oct 2026; the guidelines' "Speed"): an 8 MHz ST
  and a stock Falcon (`ST`, `ST-1`, `Falcon-4`), not the DFB1. Design and code for them: draw only
  what changed, keep the 68000's slow operations out of inner loops, do work once. A change to
  drawing, a loop over the data or the start gives its `AESGAP` stretches on `ST` and `Falcon-4`,
  before and after, in its commit message. A GEM release passes the speed rig within the
  guidelines' times.
- **Shared code lives in [AERA-Atari](https://github.com/whomper/AERA-Atari).** Files under `common/` come from it. Change them
  there, not here, and pull them in with `tools/sync-common.sh`. A fix made only in this repo will drift
  again.
- **Build and test before every push:** `make` with no warnings and `make test`, plus this repo's
  own checks (below): `make itest` when network code changed, the Hatari rigs in `tests/hatari/` when
  the GEM side changed.
- **Versions and releases:** `VERSION` changes only in a release commit. A release: `tools/bump.py`,
  commit, push, then run the Release workflow on `main` with the notes (or push a tag `vX.Y` made with
  `git tag -a`); it tests, builds, tags vX.Y and publishes each file and the zip as a GitHub Release.
  A build must leave every tracked file unchanged and shows the version in `VERSION` as it is (there is
  no `-dev` label). Don't
  commit built programs, help files or certificates (`binary/`, `dist/`). Never reuse a number.
- **Only formal releases leave the build machine.** The owner gets vX.Y releases made by the Release workflow from
  `main`, nothing else: no test builds, no CI artifacts, no builds from a branch.
  Work lands on `main`; to try a fix on real hardware, release it. If a release doesn't work, roll back
  with a release: revert on `main`, release the next number, and run the Withdraw workflow
  (`.github/workflows/withdraw.yml`) on the bad one: it puts "Withdrawn: use vX.Y" at the top of its notes.
- **Fewer releases, each carrying more** (decided 26 Nov 2026; guidelines 1.2, AERA-Atari 9da7632): no
  release for every single fix or feature. Changes gather on `main` and go out together when a body of
  work is complete, as one candidate through the gate and the AERA Orchestrator's family check. Only a data-loss,
  security or crash/breakage fault that stops users working goes out on its own at once, with only that
  fix, its notes saying why. A reported fault is fixed with its rig case and rides the next release;
  docs and rig changes need no release; the AERA Orchestrator's shared fixes ride the next release unless the AERA Orchestrator
  names one as the exception. This replaces 23 Oct's "as soon as the work is done".
- **A feature ships whole** (decided 6 Dec 2026; guidelines 1.2, AERA-Atari fc654ca): a body of work is
  never split across releases to get part of it out sooner, and no session proposes such a split; a
  feature goes out complete, with the fixes made meanwhile, in one release. Only a data-loss, security or
  crash fault still goes out on its own, as before.
- **Nothing known is left in a queue behind a release** (decided 26 Nov 2026; guidelines 1.2,
  AERA-Atari bf0b8d5, c8429a7): before a candidate goes to the gate, it takes every known fault and
  pending item of EUpdate's that can be finished within a few days; the candidate's message to the AERA Orchestrator
  lists what was left out and why, and the AERA Orchestrator checks that list before its go. A reported fault that
  is waiting goes into the release being prepared, not the one after. In maintenance this decides
  what a release carries, not whether there is one.
- **Releases go out without asking the owner** (decided 23 Oct 2026; guidelines 1.2), through
  **the regression gate** (decided 17 Nov 2026: the software has users, so every configuration is
  tested and no speed is lost; guidelines 1.2, AERA-Atari a22574e). Every code candidate, in order:
  1. this repo's checks;
  2. the rigs on **the core six** of `standards/TEST-MATRIX.md` (decided 30 Nov 2026, AERA-Atari
     cf6a516), on the reference TOS images and NVDI (EmuTOS is no evidence for a release), each named
     by `describe()`, a row that can't run said with why. EUpdate's five (no accessory): the reference
     configuration (Falcon-4:256, TOS 4.04, NVDI); `Falcon-4:16` without NVDI; `ST:mono` through the
     Gateway (`st_test.py`); `TT:ttmed`; MiNT + XaAES on a 32-bit screen (decided 8 Dec 2026,
     AERA-Atari 5ee1613; was `xaaes_test.py` on Hatari's TT): common's `tests/aranym/run.py WORK
     EUPDATE.PRG --copy TLS.OVL ... --steps "..."` (ARAnyM, a 68040, EmuTOS 1.4, FreeMiNT 1.17.0,
     XaAES, fVDI at 800x600x32; EmuTOS is this row's exception to the real-TOS rule; `apt install
     aranym`), and `--depth 16` and `--depth 24` too, for the About box's path past 8 planes in
     common. A bus error under MiNT is only an XaAES alert, in no log (common 915b6cd), so a pass
     needs the clean quit: EUpdate logs it to `EUPDATE.LOG`, not NatFeats, so with an INF of
     `LOG=1` in `--copy`, `--expect-in EUPDATE.LOG "quit: out of the AES"` (common 64b52ee; before
     that sync, the same check by hand on `WORK/out/EUPDATE.LOG`, as `xaaes_test.py` made); one boot with NatFeats off folded into one of them. The other rows only when the change touches what they test,
     the report naming the trigger and the rows left out (where in doubt, the row runs):
     - the FireBee stand-in (`family_test.py FireBee:16`, `firebee_test.py`): the ColdFire build;
     - the network paths (Direct with TLS.OVL and tlsfb.ovl, the Gateway's update service, STinG and
       MiNTnet: `family_test.py`, `resident_test.py`, `make itest`): network code, `gate/`,
       `gateway/`, TLS.OVL;
     - `ST:med`, `ST:low`'s alert, `STE`, `ST-1:mono` (and its family update): drawing on a 68000,
       memory or the start;
     - `Falcon:65536`, `TT:ttlow`, TT with NVDI: drawing, colors or the palette;
     - a 68060 (`xaaes_test.py ct60`) and ext2: 68030-specific code, the overlays, file names or
       file access (`appdir_test.py`, `noovl_test.py` with them).
     A sync of `common/` alone triggers no row beyond them (AERA-Atari 5a6a5ad). Each rig runs once
     (decided 30 Nov 2026, AERA-Atari 2bbd3ef, TEST-MATRIX's "How deep each rig runs"): one boot a rig
     a configuration, a second only to confirm a failure; long rigs (`family_test.py ST-1:mono`'s
     1 MB run and its like) once, and only when their code changes; nothing run again for a commit
     that changes only docs or rigs;
  3. the paired speed run against the last release (`make prof`, at the shipped layout by
     common's `profpad.py`) on the reference configuration, `Falcon-4:16` and `ST:mono`, one
     interleaved pair each (a second and third only for a row the first flags): no row slower
     beyond a tick on any; fix it first, and only the owner accepts one;
  4. the candidate commit and the results to the AERA Orchestrator, who runs the family check (the real programs
     together) and answers go or the faults;
  5. only then the release.

  A fault a user reports becomes a case in the rigs, in the release that carries its fix. Then give the owner the link in one line, with anything to do, and send the AERA Orchestrator the link. Roll
  back a bad release the same way. Decisions that are the owner's still go to the owner first.
- **Who decides what** (decided 31 Oct 2026; the guidelines' "Who decides what"). The owner's part, put
  to the owner before the work as a decision with a short context:
  - new programs and ideas, their core capabilities, and how they work with the other programs;
  - the user experience: the look, the layout, the way through a task, the words, the icons, the
    defaults;
  - phases: work stays inside the approved phase; at its end, one phase report (what it set out
    to do, what was done with the release links, what is left, the next phase as a proposal), and
    the next phase starts when the owner says so;
  - priorities and conflicts between programs or sessions (through the AERA Orchestrator, with its options and
    recommendation);
  - packages on the Pi and ports.

  How it is made is the team's, without asking: code, structure, shared code, tests, measurements,
  fixes, docs and releases inside an approved phase.
- **No test uses another AERA program or accessory** (decided 8 Nov 2026; the guidelines 1.2): EUpdate's
  tests run it alone, with nothing of the family loaded beside it, started by it or fetched for it
  (no `getrelease.py`). What it does with the others' releases is tested against stand-ins this repo
  makes; the real programs together are the AERA Orchestrator's family checks.
- **Every new source file starts with the SPDX line and copyright** (see any `.c` file); a generator
  writes them into the files it makes.
- **The name** reads "AERA | Erez Yaary" wherever it is given: copyright lines
  (`Copyright (C) 2026 AERA | Erez Yaary`), the About box, the help file's `@author`, the docs, and as
  the author of every commit: `git commit --author="AERA | Erez Yaary <yaary@me.com>"`, with Claude as
  the signing committer, so GitHub shows the commits as Verified (AERA-Atari,
  `standards/GITHUB-IDENTITY.md`).
- **Never commit:**
  - real addresses from the owner's network: use `192.168.1.x`, `PI_IP`, `ATARI_IP`
  - passwords, session keys, `.KEY` / `.INF` files from a test run
  - photos that still carry EXIF/GPS data
  - anything the owner provides: his files, logs, screenshots, share links or file IDs, his words
    (`standards/GITHUB-IDENTITY.md`, Commits; a reported fault becomes a case made from scratch)
- **README:** keep the section order from the template (Highlights, Getting started, How it reaches the
  servers, Building, Source, Tests, License, family footer). Use US English (guidelines 1.8).

## Talking with the owner

The family's rule (18 Oct 2026): no progress or in-between messages; write to the owner only
when there is something to decide, with a short context and the decision. Findings: the
information, your assessment and what to do, nothing more.
- **Messages to the owner** (decided 12 Dec 2026; the guidelines' "Messages to the owner"): only when a
  milestone is reached (a release out, a phase done, a body of work finished), an analysis has reached its
  conclusion, or the owner has a decision to make. No intermediate steps or progress logs; work between
  milestones goes to the hub. A turn that reaches none of these (a rig ended, a message read) ends with no
  text at all: no "still running" or "nothing needs your decision" line, never the same status twice.

## Maintenance mode (decided 1 Nov 2026; what it means since 17 Nov 2026)

EUpdate is in maintenance mode while EWeb, EPDF and EPlay go to 1.0 (AERA-Atari,
ATARI-APP-GUIDELINES.md, section 8, as of 8ddb463). Until the owner ends it:
- No new features and no speed rounds of its own.
- **Every family rule holds for it as for the focus apps** (decided 17 Nov 2026: every app
  follows the family's rules and is told of them, whether that needs a release is reviewed, and
  maintenance doesn't mean an app has faults). The AERA Orchestrator
  notifies EUpdate of each new or changed rule and each shared fix; EUpdate adopts it, with the
  shared code it needs (a sync of `common/` with `tools/sync-common.sh`), and its row in the
  guidelines' table is checked. Its ✗, ~ and ? there are work for EUpdate.
- Whether such a change needs a release is reviewed with the owner through the AERA Orchestrator; since 26 Nov
  2026 (guidelines 1.2) it rides the next release with the rest. A release of its own at once only
  for a security or data-loss fault, a crash or breakage that stops users working (something outside
  that stops it working counts: a certificate, GitHub's API), with only that fix; something EWeb,
  EPDF or EPlay need from it is put to the owner through the AERA Orchestrator. The release notes say why.
- Work on `main` that isn't released stays unreleased until that review.
- Nothing runs in the background of its own accord; the session waits for the owner or the AERA Orchestrator.
- Only the owner's explicit word ends this mode; the AERA Orchestrator passes it on.
- Lifted for one speed fix (19 Nov 2026, the About box at 210 ms against its 150 on
  `Falcon-4:256` with NVDI): the About box within its time on the reference configuration, with no
  other row slower beyond a tick; done in 2.11 (130 ms; the close 50 -> 120 accepted), and
  maintenance is back on.
- Lifted for one feature (21 Nov 2026: a release's changes from GitHub for a row of the list;
  the choices made: a hint in the row's tip, since a tip is two lines of 60 (guidelines
  3.4), and **What's new...** (^L, Get info's button, the row's menu) showing the notes in the
  lower pane, Backspace back to Find's): `gh_whats_new`, `found_show_notes`. Done in 2.13
  (the AERA Orchestrator's go, 21 Nov 2026), and maintenance is back on.
- Lifted for one item (22 Nov 2026: the AERA programs native on the FireBee, as two zips, one
  per platform, with the same file names, the FireBee's handling for AERA programs alone;
  guidelines 7.4, AERA-Atari 8c94c08). For a `whomper/` repository (`up_aera`),
  `up_chosen` takes the `-firebee.zip` alone where `_CF_` is set (`up_firebee`) and never
  elsewhere, and a release of zips alone is unpacked whatever UNZIP says; every other repository
  as before. `retire()` removes EUPDFB.PRG, EWEBFB.PRG, EPLAYFB.PRG and TLSFB.OVL once the
  standard name is written and the release no longer has them, with an alert on the FireBee.
  EUpdate's own release is two zips, the FireBee's uploaded first (2.14 and older unpack every zip
  in the release's order). **2.15 is the bridge** (decided 22 Nov 2026): its standard zip carries EUPDFB.PRG and TLSFB.OVL
  once more, so a FireBee on 2.14's EUPDFB.PRG (which unpacks both zips) becomes 2.15; built on
  common 173309d0, whose ColdFire build loads TLSFB.OVL. 2.16, on common 50cf160 (its ColdFire build
  loads tls.ovl, c184d49), drops them, with the tags feature in the same release (the AERA Orchestrator, 22 Nov 2026).
  Rig: `family_test.py WORK FireBee:16` (`make cftest`; plain HTTP, the stand-in runs no TLS) and
  on a Falcon; the stand-ins are zips only.
- Lifted for one feature (22 Nov 2026: repositories with tags alone, such as slaapliedje/u6e,
  and a way to fetch source; the choices made: every tag counts, betas too; a pre-release only when there is no full release; the source zip into
  the folder itself, its top folder dropped): `gh_latest` falls back to `newest_release` (the
  releases list, pre-releases taken) and then `newest_tag` (`/tags`, `gh_vercmp`; the one file
  `TAG.zip`, id 0, size -1, from `/zipball/TAG`), `inst.strip` in `file_begin`; What's new takes
  pre-releases when there is no full release. Rig: `make itest` (someone/u6e, someone/Beta).
- Lifted for one phase (29 Nov 2026: EUpdate on an ST, with a Gateway service to connect with,
  the family's guidelines kept; chosen the same day: a new small service of its
  own, `update` on port 8680, GitHub's hosts alone, not EWeb's webgate). Done the guidelines' way
  (7.4: one program for every Atari, no NAMEST edition): EUPDATE.PRG is 68000 code; a Direct
  connection (TLS.OVL) on a 68020 or better, else through the Gateway (`http_gate`: every request
  in proxy form); Settings' Gateway page (Secure until 2 Dec 2026) and Options > Direct connection (7.3, 7.4); FALCON=,
  GATE=, GATEPORT=. The service is `gate/updategate.py` (+ `test_updategate.py`, `make
  gatetest`), on `gateway/`'s aeragate.py (`tools/sync-gateway.sh`, read-only), handed to
  AERA-Gateway's session as EPlay's radiogate is (its `tools/sync-update.sh`, the installer's
  `update` recipe); EUpdate's release that needs it names that Gateway release and goes after it.
  Rigs: `make itest` (the whole run through updategate), `tests/hatari/st_test.py WORK MACHINE`.
- Lifted for one release (2 Dec 2026: the Settings rule of that day, the Gateway page and a row of air
  above the buttons, with 2.17's `page_tab` fault, where a click on Advanced closed Settings): done in 2.18
  (the AERA Orchestrator's go, 2 Dec 2026), and maintenance is back on.
- Lifted for one release (3 Dec 2026: every app released with its latest code): 2.19, with the Settings
  rule of 3 Dec 2026 (no page headings, no explanations, no Advanced page; AERA-Atari 980d6ab), the
  AERA Orchestrator's go the same day; maintenance is back on.
- Lifted for one release (5 Dec 2026: every app released with the scroll fix): 2.20, common's
  `gem_emu.c` linked last (one click, one step on TOS's own AES and EmuTOS; a held arrow repeats
  after 250 ms, at most once each 60 ms), its rig `tests/hatari/scroll_test.py`; the AERA
  Orchestrator's go the same day; maintenance is back on.
- Lifted for one release (6 Dec 2026: the remaining apps released): 2.21, Find's scroll bar while a
  check or a download runs, as Following's does (decided 5 Dec 2026; `win_job_press` from `idle()`,
  rig `scroll_test.py`), on common ecdd4b4 (panebar's repeat pause), `make test` running common's
  `basereg.py` over both ELFs; its notes' Known line: on an 8 MHz ST during a check, a short click on
  Find's arrow can be lost (TOS 1.04's AES drops a press shorter than EUpdate's busy stretch; a press
  latch in common is the AERA Orchestrator's to weigh). The AERA Orchestrator's go the same day;
  maintenance is back on.
- Lifted for one release (10 Dec 2026: every app released with its pending work): 2.22, W24, C11
  and C12 (common's `click.c`, `dlg_do`, `eye.c`), common's `http.c`, TLS060.OVL in the standard zip;
  the About box at 160 ms on `ST:mono` accepted (10 Dec 2026); the press latch stays the AERA
  Orchestrator's, its Known line kept. The AERA Orchestrator's go the same day; maintenance is back on.
- Lifted for one release (12 Dec 2026: every released app with its help file up to date): 2.23, the
  guide brought up to 2.22 (the help-file audit, 53bb2f29), text only (the guidelines 1.2, "Text-only
  changes": make help, make, make test, no rigs); maintenance is back on. From then, a release's
  candidate says the guide was checked against it (AERA-Atari f2caf18).
- A fault fix (14 Dec 2026): 2.24, drawing over other windows under MyAES after a menu or a dialog
  (common 2bfdd980: FMD_START only with its FMD_FINISH; the window's button and divider drawn
  through its rectangle list), rig `tests/hatari/overlap_test.py`; tested with a small set decided
  that day (make test, overlap_test on MyAES and XaAES, one boot on the reference configuration and
  `ST:mono`), no speed pairs; the AERA Orchestrator's go the same day; maintenance is back on.
- Lifted for one release (15 Dec 2026: every app released with its backlog cleared): 2.25, common
  07ca9be8 (`cpu_is_080`: no TLS060.OVL on a Vampire's 68080, the probe last in tos.o); tested with
  make test, one boot on the reference configuration and `ST:mono`, one speed pair; the AERA
  Orchestrator's go the same day; maintenance is back on.
- Speed: a change ships only if no row of the paired run (`make prof`, padded to the shipped
  places by common's `profpad.py`) is slower by more than one tick (AERA-Atari 098183d); a
  change that moves code gets a pad round first (`tools/objpad.py`, `atari/pads.txt` against the
  last release's map), and a row still slower goes to the owner through the AERA Orchestrator.

## EUpdate

- **What it is:** `EUPDATE.PRG`, a program only (no accessory: its work is TLS to GitHub, which an
  accessory may not do in the background, guidelines 2.2), one 68000 program for every Atari
  (29 Nov 2026; guidelines 7.4). With a Direct connection (`opt.falcon`, FALCON=; at first where
  `_CPU` is 20 or more) TLS on the Atari in the family's `TLS.OVL` (decided 27 Oct 2026; guidelines
  7.4: `atari/tls_ovl.c`, `src/ovl.c`, `ui/dsp_ovl.c`; RSA and the curves on the DSP), loaded at
  the first job (`job_begin`), its error in an alert; the host builds keep `src/tls.c`. Without
  one, through the Gateway's update service (`gate/updategate.py`, GATE=, GATEPORT=, 8680):
  common's `http.c`'s `http_gate`, plain HTTP in proxy form. In ST low, common's `screen_check` alert.
- **Light:** every file is built with `-ffunction-sections -fdata-sections` and
  linked with `--gc-sections`, so of `common/` only what EUpdate calls is in the program. Don't
  add code nothing calls, nor settings nobody asked for; take what `common/` has before writing
  your own. Results of searches live in the heap (TT RAM), not the BSS.
- **The core** is `src/` and builds on this computer too (`tests/host/plat_posix.c`), on
  common's `http.c` (since 8 Dec 2026, EUpdate's own before: GET, redirects, chunked, gzip, two
  kept connections; the token only to the API's host and never past a redirect), with `json.c` (a pull reader: nothing built in memory), `gh.c`
  (GitHub's REST API), `store.c` (`EUPDATE.INF`: `[OPTIONS]`, then a `[REPO]` part each, the
  token encrypted with `EUPDATE.KEY`), `unzip.c` (stored and deflated, CRC checked, on common's
  `inflate.c`), `update.c` (a check, the files chosen, the **rules** that send files elsewhere or
  leave them out and their suggestions, 8+3 names, safe writes through `pf_save`).
- **The GEM side** is `ui/`: `win.c` (EFTP's window: toolbar, two panes, divider, size box),
  `lists.c` (Following and Find), `dialogs.c` (EFTP's builder and form loop: Find, Follow/Get
  info, Settings, Keys), `main.c` (menus, jobs, the schedule, the event loop), and EFTP's
  `draw.c`, `font.c`, `theme.c`. Keep them looking and behaving as EFTP's.
- **Before pushing:** `make` (no warnings: EUpdate's own files are built with `-Werror`), `make
  test` and `make itest`; after a change to a parser, `make fuzz` for a while, and keep what it
  finds in `tests/fuzz/found/TARGET`. After a change to the GEM side, `tests/hatari/gui_test.py
  WORK` (Falcon:16; TT and Falcon:256 too for drawing) and look at its screenshots; when the
  window changes, `make shots` for the README's picture (on a branch `shots` for the owner first, the guidelines 1.5), `tests/hatari/screenshots.py WORK` for `docs/follow.png` and `helpfront.py thumb` for
  `docs/help/WINDOW.IMG`. After a change to the start (common's `cpucheck.c`, `app_main()`, crt0, the
  Makefile's flags), `tests/hatari/st_test.py WORK MACHINE`: on an ST through the Gateway, and
  ST:low's alert; after
  a change to where EUpdate finds its files, `tests/hatari/appdir_test.py WORK` (on the reference TOS 4.04
  where the session has it: EmuTOS hides the bug). After a change to how TLS.OVL
  is loaded, `tests/hatari/noovl_test.py WORK`.
- **Speed:** its slow machines are `Falcon-4:16`, with and without NVDI, and `ST:mono` (8 MHz,
  through the Gateway). `make prof && tests/hatari/speed.py WORK` times what the user does (the window
  drawn, rows, scrolling, the dialogs); `PRG=build/prof/eupdate.prg tests/hatari/family_test.py
  WORK Falcon-4:16` times the check, the downloads and the unzip (the `AESGAP` lines in
  `WORK/hatari.log`).
- **The rigs mimic the reference machine as closely as they can** (decided 22 Oct 2026): before a release,
  `tests/hatari/family_test.py WORK` updates stand-ins of the AERA family
  (`tests/github/standin_family.py`: each app's file names, sizes like the real ones', made-up
  bytes), served by `tests/family_server.py` as GitHub serves them: TLS with a chain like GitHub's,
  the files from a second host at signed addresses of 900 characters and more, idle connections
  closed; at a NetUSBee's pace, EUpdate on its own, the suggested rules on; under the reference TOS 4.04
  and NVDI where this machine has them. What it can't mimic (STinG with a NetUSBee, GitHub itself,
  the real programs) is said in the report; the real family is the AERA Orchestrator's acc_all.
- **The tests' GitHub** is `tests/server.py` (its repository is `tests/github/repo.json`, a real
  one as the API gave it): `APIBASE=` points EUpdate at it, as at a GitHub Enterprise server.
  GitHub's real API isn't asked by any test.
- **The FireBee edition** (18 Nov 2026, from a FireBee where 2.08's and 2.09's
  EUPDATE.PRG froze: 68030 code doesn't run reliably on the ColdFire, and the 68060 stand-in
  can't show it): `EUPDFB.PRG`, `make binary/eupdfb.prg`, common's `tools/mkfirebee.py` (AERA-Atari b89dd31; EUpdate's own until 2.15) running
  EUPDATE.PRG's own rules again as `-mcpu=5475` code into `build/cf/` (EWeb's way:
  `cpucheck_cf.S` its first code, `ll64.c` for libgcc). EUPDATE.PRG on a FireBee names it in
  an alert (`cpu_cf_alert`), it on any other machine names EUPDATE.PRG (`cpu_alert` under
  `__mcoldfire__`); `tests/hatari/firebee_test.py WORK wrong|falcon` checks both. EUpdate
  updates itself from its zip, so a FireBee gets EUPDFB.PRG too. Its own code on a ColdFire is
  common's `tests/coldfire` (qemu-m68k -cpu cfv4e) and a real one: 2.10's EUPDFB.PRG runs on
  a real FireBee (18 Nov 2026), which
  closes 2.08's and 2.09's freeze. A second FireBee crashed the system when EUpdate started
  with HypView open from the boot (21 Nov 2026); the suspected cause, common's cache push after an
  overlay's load without a nop to drain the ColdFire's store buffer, is fixed in common (AERA-Atari
  aa30896), and `tests/hatari/resident_test.py WORK plain|ct60|ct60-prot` (`hold.c`, a viewer's
  stand-in resident from boot; MiNTnet through common's `run.py --inet`) is its rig case. A FireBee's reference in the tests is made from scratch,
  never from a log someone sent.
- **TLSFB.OVL for the FireBee** (the guidelines' rule of 15 Nov 2026, AERA-Atari a99ea65; for
  EUpdate 17 Nov 2026: every program with TLS carries both builds):
  `tlsfb.ovl`, TLS.OVL's ColdFire build, ships beside `tls.ovl`, both copied from the same
  common commit and of one version; common's `tls_ovl.c` loads it where the `_CF_` cookie is
  set, and `update.c` carries it with a program as it carries TLS.OVL. The program is built
  `-mtune=68020-60`: 68030 code without the 64-bit `mulu.l`/`divu.l` a 68060 and a ColdFire
  lack (the 68060's, since EUPDFB.PRG is the FireBee's). On the FireBee, EUPDFB.PRG loads
  tlsfb.ovl (common's `tests/firebee` checks that choice); the stand-in, a 68060, runs no
  ColdFire code (an illegal instruction at once: AERA-Atari's `common/tests/coldfire` runs
  common's under qemu).
- **A release** is two zips from `make dist` (the guidelines 7.4): `eupdate-x.y.zip` with
  `EUPDATE.PRG`, `TLS.OVL` and `TLS060.OVL` (common's, copied; TLS060.OVL, the 68060's, from the
  release after 2.21: guidelines 7.4 and 1.1, AERA-Atari 093e5bd, 8 Dec 2026), and `eupdate-x.y-firebee.zip` with the ColdFire
  `EUPDATE.PRG` and `TLS.OVL`, both ColdFire builds (TLSFB.OVL in 2.15); the standard one, in 2.15 only, `EUPDFB.PRG` and `TLSFB.OVL` too (the bridge); both with `EUPDATE.HYP`,
  `CACERT.PEM`, `ROOTS.DAT`, `DEFAULTS.INF` and the icon (`icons/`, `make icons`). `DEFAULTS.INF` (24 Oct 2026) is
  what a first start follows, with no `EUPDATE.INF` yet: the AERA programs into `C:\AERA\NAME`,
  accessories to `C:\`, EUpdate in its own folder (`.`) at the release's version
  (`HAVE=v@VERSION@`, filled in by make). A new AERA program is added there.

## UI alignment (decided 9 and 10 Nov 2026; released in 2.03)

Done in 2.03 (maintenance lifted for it, then back on 11 Nov): D8, D14 and Copy, D15, D18, D23, D24,
D30, D35, D37, D41 (bold drawn as plain text twice: the VDI's bold cost a stock Falcon 55-95 ms),
D42, D43, D44, D50, D51, W1, W2, W6, W7. The last three, for the release after 2.21 (10 Dec 2026):
- W24: the window's lists on common's `click.c` (`list_press` in `win.c`): the event loop asks
  for one click (0x101), the row selected on press (drawn under `press_update_begin`), the double
  click's action on its second release over the row (`press_double`, `press_track`).
- C11: the dialogs on common's `dlg_do` (EUpdate's own `form_loop` gone): `flush_keys`, the bell
  outside the box, Cancel by role; F10's badge on the band (`dlg_badge`), the toolbar's at the close.
- C12: the token's field `LFIELD.secret` with common's eye (`eye.c`): never copied or cut, shown
  or not; `gui_test.py`'s case "the eye shows the token, ^C and ^X copy and cut nothing of it".

## Testing configuration (decided 10 Nov 2026; AERA-Atari 148df17, TEST-MATRIX.md)

From the next release made anyway: the speed rig's NVDI run on `Falcon-4:16` becomes the reference
configuration, `Falcon-4:256` with `AERA_WITH_NVDI=1` (`machines.ERZ_MACHINE`, `machines.erz_env()`);
the plain `Falcon-4:16` run stays only for a drawing change. A replacement, not an extra run. Since
the regression gate (17 Nov 2026) `Falcon-4:16` without NVDI is paired for speed too, and every rig
runs on the reference TOS images and NVDI: a row without them is named as not run, not run on EmuTOS.
