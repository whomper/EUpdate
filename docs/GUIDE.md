# EUpdate user guide

EUpdate brings the latest releases of GitHub repositories straight to
your Atari: an ST, STE, TT, Falcon or FireBee. Find repositories by name, or find an owner (a
person or an organization) and look through their repositories; follow
the ones you want, each into a folder of your choice. EUpdate shows
which release you have, which is the latest, and whether you are
current. Update one, several or all of them with a click, or let
EUpdate check by itself when it starts and every few hours while it
runs.

## What you need

- Any Atari from an ST with 1 MB. It reaches GitHub one of two ways
  (Options > Settings > Gateway):
  - **Direct connection**, on a TT, a Falcon or any 68020 or better:
    EUpdate talks to GitHub over TLS itself (`TLS.OVL`); on a Falcon the
    DSP does the handshake's sums. This is how it starts on those.
  - **Through the Gateway**, on an ST or STE: an 8 MHz 68000 would take
    minutes over each handshake, so the AERA Gateway, on your home
    network, makes the secure connection to GitHub and EUpdate talks to
    it in plain HTTP. Install its service on the AERA Gateway
    with `sudo aera-gateway install update --allow ATARI_IP` (the ST's
    address), and give its address in Settings > Gateway (the port is 8680)
- TOS, EmuTOS, MagiC or MiNT, and a screen 640 pixels wide: ST high or
  medium, a TT or Falcon mode (the Falcon's 640×480 shows more of each
  list); in ST low it says so and quits
- About 500 KB free when EUpdate starts, and room for the biggest file
  you download: a release's file is held in memory until it is whole,
  then written in one go (TT RAM when there is some)
- A TCP/IP stack: **STinG** on plain TOS, or **MiNTnet** under FreeMiNT
- Under TOS, Atari's `FOLDR100.PRG` first in your `AUTO` folder,
  renamed for more room (`FOLDR400.PRG`): TOS keeps an entry in a small
  pool for every folder a program has looked into, and halts with "OUT
  OF INTERNAL MEMORY" when it runs out
- With STinG, its Delay in `STING.CPX` set to 10 on a Falcon or TT:
  STinG looks at the network card that often, and downloads are about
  twice as fast as with its default

## Installing

The latest release on EUpdate's GitHub page
(github.com/whomper/EUpdate/releases) is two zips: `eupdate-x.y.zip` for
an ST, an STE, a TT or a Falcon, and `eupdate-x.y-firebee.zip` for the FireBee, the same
files built for its ColdFire. Unpack the one for your machine into a
folder of its own, on any drive:

```
EUPDATE.PRG   the program
TLS.OVL       its TLS for a Direct connection, loaded when EUpdate first
              talks to GitHub (an ST through the Gateway needs it not)
TLS060.OVL    the same, built for a 68060 (CT60, CT63): loaded there
              instead of TLS.OVL when it is beside EUPDATE.PRG
EUPDATE.HYP   this guide, for EHypView or ST-Guide (the Help key opens it)
DEFAULTS.INF  what EUpdate follows on its first start
CACERT.PEM    the root certificates GitHub's are checked against
ROOTS.DAT     the same, decoded ahead of time
EUPDATE.INF   settings and the repositories followed (a note above each)
EUPDATE.KEY   the key your GitHub token is encrypted with
EUPDATE.LOG   the log, when switched on
CRASH.LOG     what happened, if EUpdate ever crashes
SEED.DAT      randomness kept for the next start
SIGS.DAT      certificates' signatures already checked (quicker next time)
```

You copy the first seven; EUpdate makes the others when it needs them.
The zip's `ICONS` folder has EUpdate's desktop icon: `EUPDATE.RSC`, and
`EUPDNV.RSC` to rename to it under NVDI's own palette.

### The first start

With no `EUPDATE.INF` yet, EUpdate reads `DEFAULTS.INF` and follows the
AERA programs: ECal, EContact, EMail, EFTP, EHypView, ClaudeST, EWeb,
EPDF, EPlay, EVideo, each into its own folder in `C:\AERA` (`C:\AERA\ECAL` and so on), and
EUpdate itself in its own folder. The desk accessories go to `C:\`, where
TOS loads them, and EWeb's and EPlay's ST editions are left out. Nothing is downloaded
yet: **Check** shows their latest releases, and **Update** brings them
in. Change a folder with **Get info**, or **Unfollow** what you don't
want. From then on `EUPDATE.INF` holds it all, and `DEFAULTS.INF` isn't
read again; with no `DEFAULTS.INF`, EUpdate starts following nothing.

EUpdate can keep itself up to date: follow `whomper/EUpdate` into
EUpdate's own folder. The program running is in memory, so its file
can be written over; the new one starts next time.

## The window

One window, two lists, and a toolbar:

- **Check** asks GitHub for the latest release of each repository
  followed (of those selected, when some are).
- **Update** downloads the newer releases: of the repositories selected,
  or, with none selected, of all that have one. It is drawn in orange
  when there is something to download, and the toolbar says how much.
- **Find...** looks on GitHub.
- **Stop** (or Esc) ends what EUpdate is doing.

**Following**, the upper list, has a row for each repository followed:
its name, the release you have, the latest GitHub had at the last check,
and what that means:

| State | |
|---|---|
| Current | you have the latest release (teal) |
| New release | there is a newer one (orange): Update downloads it |
| Not downloaded | it has releases, and you have none of them yet |
| Not checked | EUpdate hasn't asked yet |
| No release | the repository has published no release and has no tags |
| Failed | the last check or update went wrong: the row's tip says why |

### Pre-releases and tags

A repository with no full release is still followed: EUpdate takes its
newest pre-release, with its files. With no release at all, it takes the
newest of its tags by version (v0.9.10 after v0.9.2, a -beta before its
release), and the one file is GitHub's zip of the source at that tag.
With **Unzip** on, its files go into the folder itself, without the
top folder GitHub puts them in. A tag has no notes, so What's new has
nothing to show for it.

The folder its files go to is in the last column, when there is room.
Rest the mouse on a row for when the release was published and when you
downloaded yours.

**Repository > What's new** (^L) shows the notes of the selected
repository's releases in the lower pane: those newer than the one you
have, the newest first, or the notes of the one you have when it is the
latest (the latest ten when you have none). Up, Down and the scroll bar
move through them; ^C copies them; Backspace gives the pane back to what
Find found. Get info's **What's new** button does the same.

Click a row to select it (it is selected as the button goes down),
Shift+click to add or drop another, Control+click
to add the rows from the last one clicked, ^A to select them
all. Double-click a row (or Return) for **Get info**: it opens as the
second click is let go over the row. Right-click a row,
or press Insert, for its menu.

**Find**, the lower list, shows what a search found. A check mark shows the
repositories you follow already.

The divider between the lists can be dragged; the window remembers its
place and size, and the divider, in `EUPDATE.INF`.

## Finding repositories

**Repository > Find on GitHub** (^F) asks what to look for, and where:

- **Names**: repositories with it in their names, GitHub's best matches, the
  most starred first, with their stars, when they last changed and what
  they are. GitHub gives the first 30.
- **Owners**: people and organizations whose login or name has it.
  Double-click one (or Return) for their repositories, the last changed
  first; Backspace goes back to the owners.

Double-click a repository to follow it. If you know its name,
**Repository > Follow** (^N) takes `owner/name`, or its address
(`https://github.com/whomper/EFTP`).

Text typed in Hebrew (F10) is looked for too.

## Following a repository

Before the Follow dialog opens, EUpdate asks GitHub for the repository's
latest release, so that it can say what it is and suggest where its
files go. The dialog has:

- **Folder**: where its files go (**Choose...** opens the file
  selector). It doesn't have to be there yet: EUpdate makes it, and the
  folders above it, at the first download. The first time it suggests a
  folder named after the repository; after that, one beside the last
  folder you chose.
- **Files**: which of a release's files to download. Empty means the
  `.zip` if the release has one, else all of them; or name them, with
  `*` and `?`, separated by commas: `*.PRG,*.HYP`.
- **Unpack a .zip into the folder**: a zip's files are written into the
  folder (its folders too), and the zip itself isn't kept. Off, the zip
  is written as it is.
- **These go elsewhere**: up to four rules, below.
- **Download the latest release now**.

**Get info** (^I) shows the same for a repository you follow, with the
release you have, and changes it; its **What's new** button closes it, as
OK does, and shows the releases' notes.

## Where the files go

A release often has files that don't all belong in one folder, or
aren't all for your machine: a desk accessory goes in the root of the
boot drive; a release may have an edition for the Falcon and one for the
ST (AERA's `ECAL.ACC` and `ECALST.ACC`). A rule says where some of the
files go instead of the repository's folder, or that they are left out:

```
*.ACC                   ->  C:\
ECALST.ACC,ECALST.PRG   ->  -
```

- On the left, the files' names, with `*` and `?`, separated by commas.
- On the right, a folder (**...** opens the file selector), or `-` to
  leave the files out: they aren't even downloaded.
- The first rule that names a file decides. A file no rule names goes
  into the repository's folder.
- The files inside a zip are named by their own names: `ICONS\ECAL.RSC`
  is `ECAL.RSC` to the rules. A file a rule sends elsewhere goes there
  by its name alone; the others keep their folders inside the
  repository's folder.

When you follow a repository, EUpdate suggests rules from its latest
release: when it has an edition and its ST twin (`ECAL.ACC` and
`ECALST.ACC`), the other machine's edition is left out: the ST edition on
a TT or Falcon, the other on an ST; desk accessories go to the root of
the boot drive. Change them as
you like.

### TLS.OVL and the end of the ST editions

The AERA programs now carry their TLS in `TLS.OVL`, beside the program,
and have one program for every Atari: `ECALST.ACC`, `ECONTST.ACC`,
`EMAILST.PRG` and `EFTPST.PRG` end with each one's next release. EUpdate
looks after both:

- `TLS.OVL` goes into the repository's folder with the program, and is
  written again whenever a release brings it. It comes even when
  **Files** names only some of the release's files, as the program can't
  connect without it; a rule with `-` still leaves it out. `TLS060.OVL`,
  its build for a 68060, goes with it in the same way.
- If one of those ST editions is on your disk beside the program that
  now takes its place (`ECALST.ACC` in `C:\` when `ECAL.ACC` is written
  there), EUpdate removes it once the new program is safely written,
  and says so. An accessory stays loaded until you restart the Atari;
  after the restart the Desk menu shows the app as before. An ST
  edition you switched off (`.ACX`, `.PRX`) is left as it is.

EUpdate's own TLS is in `TLS.OVL` too, beside `EUPDATE.PRG`, and comes
with each of its releases. It is loaded when EUpdate first talks to
GitHub, and written again like any other file: safely, so a reset never
leaves half of it. If it is ever missing or damaged, EUpdate says so;
copy it again from EUpdate's latest release.

### The FireBee's package

An AERA release is two packages: `NAME-x.y.zip`, for the ST, the TT and
the Falcon, and `NAME-x.y-firebee.zip`, the very same files built for
the FireBee's ColdFire. For AERA's repositories (`whomper/...`) EUpdate
takes the one for the machine it runs on, with no rule:

- On a FireBee it takes the FireBee's package alone, whatever **Files**
  says; on any other Atari, never. An AERA release without one (an
  older one) is taken as before.
- A release of zips alone is unpacked, even with **Unpack** off.
- Both packages have the same names, so either replaces the files in
  place.
- The FireBee editions of before (`EUPDFB.PRG`, `TLSFB.OVL` and the like)
  go once the file of the standard name is written beside them, and
  EUpdate says which program to start from now on.

Every other repository is taken exactly as its release has it.

## Checking and updating

- **Repository > Check for releases** (^R, or **Check**): asks GitHub
  for the latest release of each repository (of those selected, when
  some are). Nothing is downloaded.
- **Repository > Update** (^D, or **Update**): for each repository
  selected, or each that has a newer release when none is, asks for the
  latest release and downloads it if it is newer than yours.
- **Repository > Update all that are new** (Shift+^D).
- **Repository > Download again**: the latest release of those selected,
  whether you have it or not (after you deleted a file, or changed the
  rules).
- **Repository > Unfollow** (Delete): the repository goes from the list;
  its files stay where they are.

Every file is written safely: first under a name of its own
(`EUPDATE.PR$`), then renamed over the old one, so a reset in the middle
never leaves half a program. Long names are made 8+3 for TOS
(`EFTP-1.45.zip` becomes `EFTP-1_4.ZIP`; Settings > Files).

The info line says what EUpdate is doing, and how far a download has
come; Esc or **Stop** ends it.

## On a schedule

In **Settings > Checks**:

- **Never**: EUpdate checks only when you say (Check, ^R).
- **At start**: it checks every repository
  as it starts.
- **Every N hours**: as it starts, and again every N hours while it runs
  (1 to 168).
- **Download what is new, not only say so**: a check made by itself
  downloads the newer releases too, as Update would.

EUpdate checks only while it runs. To have it check every time the
Atari starts, install it as an application that starts with the desktop
(TOS 4: **Options > Install application**, Boot status **Auto**), and
iconify its window: the icon says how many repositories have a new
release.

Under MiNT with XaAES and BGEM.NG, what a check every N hours finds is
also a notification at the desktop's edge, "New releases" with their
names (or "Updated", when EUpdate downloads them): **Show** brings
EUpdate's window to the front, **Later** leaves it. The same news is
told once.

## Your GitHub token

Without a token GitHub answers 60 questions an hour from your address,
and 10 searches a minute; a check asks one question a repository. With
a token, 5,000 an hour and 30 searches a minute. On github.com: your
picture > **Settings > Developer settings > Personal access tokens**,
a fine-grained token with no rights at all (public repositories need
none). Type or paste it (^V) in **Settings > GitHub**: the field takes
up to 99 characters (a fine-grained token has 93) and scrolls as you
type; it shows stars, and the eye shows the token itself. ^C and ^X
never copy or cut the token, whether the eye shows it or not.

The token is kept in `EUPDATE.INF` encrypted with `EUPDATE.KEY`, goes
only to GitHub's API (never on to where a download is sent), and never
into the log. The About box says how many questions GitHub still allows
this hour.

## From other programs

A repository's name or address handed to EUpdate by the desktop or
another program (VA_START), or text dropped on its window, opens the
Follow dialog for it: drop a link from a web page or a text file on the
window.

## Settings

**Options > Settings** (^,):

- **Checks**: when EUpdate checks by itself, and whether it downloads
  what it finds (see [On a schedule](#on-a-schedule)).
- **Files**: **Shorten long names to 8+3**, for TOS's disks
  (`EFTP-1.45.zip` becomes `EFTP-1_4.ZIP`); off for MiNT or MagiC with
  long names.
- **GitHub**: your token (see [Your GitHub token](#your-github-token)).
- **Look**: **Use colors**: new releases in orange, current ones in
  teal, on screens with 16 colors or more. The Hebrew keyboard is F10 alone: it
  starts off each time, and its badge shows at the toolbar's right end
  while it is on (in a dialog, on its title band).
  The dialogs and alerts take the AES's own look: 3D where it has one
  (TOS 4, MagiC, XaAES, EmuTOS in color), flat elsewhere.
- **Gateway**: how EUpdate reaches GitHub. **Direct connection** (TLS on
  this Atari, a 68020 or better), the same as Options > Direct
  connection; or, with it off, **Through the Gateway**: its Address and
  Port (8680, the Gateway's `update` service). Checking Direct connection
  loads `TLS.OVL` at once, and says so if it can't. Under it, **Check
  certificates on the DSP**: the Falcon's DSP checks GitHub's
  certificates and does the key exchange (else the 68030 does it all).

In every dialog, keys typed before it opened don't answer it, and a
click outside it rings the bell.

**Options > Write a log** writes what EUpdate does to `EUPDATE.LOG`, in
its folder; the token never goes into it.

**Options > Font** chooses the font of the lists: the system font, or a
fixed-width GDOS font under NVDI or SpeedoGDOS.

## Keys

| Key | |
|---|---|
| ^F | find on GitHub |
| ^N | follow a repository by its name |
| ^R | check for releases |
| ^D | update (the selected ones, else all that are new) |
| Shift+^D | update all that are new |
| ^I | get info |
| ^L | what's new: the releases' notes, in the lower pane |
| Delete | unfollow |
| ^A | select all |
| ^C | copy the names selected (in dialogs ^C ^X ^V) |
| Return, double-click | get info; in Find, follow a repository or list an owner's |
| Backspace | in the lower pane, back to the owners, or from the notes to what Find found |
| Up, Down | the row above or below; with Shift, a page |
| Clr/Home | the first row; with Shift, the last |
| Tab | the other list |
| Insert | the row's menu |
| ^, | Settings |
| Left, Right | in a dialog's field, the cursor; with Shift, to the start or the end (ClrHome too) |
| F10 | the Hebrew keyboard |
| Esc | stops what EUpdate is doing; in a dialog's text field, empties it; in a dialog without one, Cancel |
| Undo | in a dialog, Cancel (so does the dialog window's closer) |
| Help | this guide, in the help viewer that runs; under MiNT or MagiC, `STGUIDE=` in the environment names yours, and EUpdate starts it when none runs (else EHypView or ST-Guide) |
| ^U, ^Q | quit (^U closes the window, and EUpdate has one) |
| ^W | the next window: EUpdate has only one, so nothing |

**Help > Keys...** shows the same, in short. **Help > EUpdate help** (the
Help key) opens this guide.

## When something goes wrong

- **"No network"**: STinG (or MiNTnet) isn't loaded.
- **"EUpdate needs the root certificates"**: copy `CACERT.PEM` and
  `ROOTS.DAT` next to `EUPDATE.PRG`.
- **"TLS.OVL is missing"** or **"damaged"**: copy `TLS.OVL` from
  EUpdate's latest release next to `EUPDATE.PRG`.
- **"EUpdate reaches GitHub through the Gateway on this Atari"**: an ST
  has no Direct connection; give the Gateway's address in Settings >
  Gateway.
- **"The Gateway doesn't answer: is it on?"**: the AERA Gateway is off, its
  address or port is wrong, or its `update` service isn't installed
  (`aera-gateway status` on the AERA Gateway says).
- **"The Gateway: ..."**: the Gateway's own reason, such as an address it
  doesn't let in (its `--allow`), or a server that isn't GitHub.
- **"EUPDATE.KEY is missing or new"**: the key your token was encrypted
  with is gone, so the token can't be read: type it again in Settings >
  GitHub.
- **"EUpdate follows 64 at most"**: unfollow one before you follow
  another.
- **"EUpdate can't open its screen"**: the VDI has no memory left for
  it; the accessories hold the rest. Load fewer, or add memory.
- **"EUPDATE.PRG is for the FireBee"** or **"... On the FireBee, install
  EUpdate's FireBee package"**: the zip unpacked is the other machine's;
  install `eupdate-x.y.zip` on an ST, TT or Falcon and
  `eupdate-x.y-firebee.zip` on a FireBee.
- **"Check every 1 to 168 hours"**, **"The Gateway's port is a number
  from 1 to 65535"**: Settings takes only those; the dialog comes back
  with what you typed.
- **"GitHub's limit is reached"**: 60 questions an hour without a
  token; wait, or add one (see [Your GitHub token](#your-github-token)).
- **"GitHub didn't take the token"**: it has expired or was mistyped:
  make a new one, or leave the field empty.
- **"No release"**: the repository has published no release and has
  no tags: it publishes its programs some other way.
- **"Can't make its folder"**, **"can't write"**: the drive is full or
  locked, or the path is too long for TOS.
- **"the file is too big for this Atari's memory"**: a release's file is
  held in memory until it is whole; quit other programs, or leave the
  big file out (Get info > Files).
- **A failed row**: rest the mouse on it for what went wrong.

For anything else, switch on **Options > Write a log**, try again, and
look at `EUPDATE.LOG`. It starts each job with a line about your Atari
(TOS, AES, NVDI, the free ST and TT RAM), then has every question
asked, how GitHub answered, and each step: what is downloaded, every
256 KB of it, each file's size, time and speed (KB/s) when it is whole,
every file written. Each step is written at once, so
after a crash its last line says where EUpdate was. The token never
goes into it.

If EUpdate crashes, `CRASH.LOG` in its folder says where. When TOS
itself shows the bombs, start EUpdate again: it finds TOS's record of
the crash and writes it into `CRASH.LOG`.

## EUPDATE.INF

EUpdate's settings and the repositories it follows, as text: the
options under `[OPTIONS]`, then a `[REPO]` part for each repository.
Each setting has a note above it and an empty line below, and most are
set in the dialogs. Two that aren't:

- `APIBASE=`, GitHub's API address, for a GitHub Enterprise server
  (`https://HOST/api/v3`);
- `HEBFONT=`, where a bitmap font keeps its Hebrew letters: 0 at the
  Atari's places (the default), 1 ISO-8859-8, 2 DOS 862.
