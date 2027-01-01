# First Descent

![Title screen](Docs/screenshots/1-title.png)

A vertical shooter for the Amiga 1200, by Solar Dragon. Fly a mech down the
crystal caves, the abandoned mines and the Voidborn hive of Veridia, as far
and with as high a score as you can. Written in C with ACE, the Amiga C
Engine.

| | |
|---|---|
| ![Crystal caves](Docs/screenshots/2-crystal-caves.png) | ![Abandoned mines](Docs/screenshots/3-mines.png) |
| ![A gate](Docs/screenshots/4-gate.png) | ![A boss in the hive](Docs/screenshots/5-hive-boss.png) |

## The story

![The planet](Docs/screenshots/story.png)

The year is 2347. On Kepler-186 the mines of Veridia have gone silent.
Something is moving below, and those who have seen it call it the Voidborn.
There is one mech and one way down. This is the First Descent.

First Descent is a prelude to Cyber Siege.

## What you need

It needs an Amiga 1200 (AGA), Kickstart 3.0 or newer, 2 MB of chip RAM and a
PAL display. Tried on a real Amiga, on NanoMig and in emulators.
The manual for players is [dist/README.txt](dist/README.txt).

## Controls

| | Joystick, port 2 | Keyboard |
|---|---|---|
| fly left and right | left, right | cursor left, right |
| faster, slower | up, down | cursor up, down |
| shoot (hold) | fire | space bar |
| pause | second button | Esc, P or another key |
| music on and off | | M |

Press Esc twice on the title to return to AmigaDOS.

## Building

The compiler runs in a container (`amigadev/crosstools`, for amd64 and
arm64), so nothing of the Amiga toolchain is installed. The game is built
into `build/` inside the repository. The first build downloads the container
image and two libraries of ACE's converters (fmt, freetype). On macOS it
also makes an image with a compiler for those converters (`apt-get` inside
the container).

### Linux

1. Install git, Podman (or Docker), Python 3, zip and unzip; CMake and g++
   for ACE's converters and the tests. On Debian or Ubuntu:

       sudo apt install git podman python3 zip unzip cmake g++ make

2. Get the sources, with the ACE submodule:

       git clone --recursive https://github.com/Solar-Dragon/first-descent.git
       cd first-descent

3. Build the game, run the tests and make the release:

       ./build.sh
       tests/run.sh
       tools/release.sh

### macOS

Not tried yet: the scripts use only what macOS has, but nobody has built the
game there.

1. Install the command line tools (git, Python 3, zip, a C compiler) and
   Podman:

       xcode-select --install
       brew install podman
       podman machine init
       podman machine start

   Docker Desktop works as well.

2. Continue with steps 2 and 3 of Linux.

### What you get

| Path | What |
|---|---|
| `build/play/` | boot directory with the game, for an emulator's hard disk; `scores.dat` survives a new build |
| `build/release/FirstDescent-1.0.adf` | bootable floppy |
| `build/release/FirstDescent-1.0.zip` | drawer for a hard disk |
| `build/autopilot/` | unattended test build (`./build.sh autopilot`) |

`BOOT_DIR` and `OUT_DIR` change where the boot directory and the release go,
`ACE_DIR` builds with another copy of ACE.

## Running

Install an emulator: [Amiberry](https://amiberry.com/) (recommended), or
[FS-UAE](https://fs-uae.net/).

- Linux: Amiberry from its packages, AppImage or Flatpak; FS-UAE from your
  distribution (`sudo apt install fs-uae`).
- macOS (not tried): `brew install --cask amiberry`, or FS-UAE from its site.

After `tools/release.sh`, one command starts the floppy:

    tools/run.sh

It needs no Kickstart: it then uses the AROS replacement built into the
emulator, with 4 MB of fast RAM added (with AROS 2 MB is not enough). With a
real Kickstart 3.0 or newer the Amiga has 2 MB of chip RAM only:

    tools/run.sh /path/to/kickstart.rom

Kickstart is not part of this repository. It can be had legally by reading it
from your own Amiga, or bought with
[Amiga Forever](https://www.amigaforever.com/).

If the emulator is an AppImage or lies elsewhere, name it:

    AMIBERRY=~/Apps/Amiberry.AppImage tools/run.sh

A Flatpak is not found by the script: add `build/release/FirstDescent-1.0.adf`
as the floppy of an A1200 in its window.

## In a web browser

Play it at <https://solardragongames.itch.io/first-descent>.

After cloning, one command plays the game in the browser:

    ./run-web.sh

It needs only Python 3: nothing is built or downloaded, the finished floppy and
the emulator (EmulatorJS 4.2.3 with PUAE and the AROS replacement ROM, no
Kickstart) are in `web/`. Ctrl+C ends it. After `tools/release.sh` it plays the
newly built floppy.

To put the game on a web site, copy the whole content of `build/web/` (about
11 MB, made by `run-web.sh` or `tools/web.sh`) into any of its directories. They
are plain files: the server needs no PHP, no database and no special settings.

On itch.io, `tools/itch.sh upload` publishes the browser version and the Amiga
files with [butler](https://itch.io/docs/butler/); without the word it only shows
what it would upload.

Press the start button on the page; PRESS FIRE comes in about a minute. The keys
differ from the Amiga's:

| | Keyboard | Gamepad, touch screen |
|---|---|---|
| fly, faster, slower | cursor keys | direction pad |
| shoot (hold), start | X | fire button |
| pause | Enter | Start |

Best scores are lost when the page is reloaded.

## From a hard disk

Unpack `build/release/FirstDescent-1.0.zip` on the Amiga and double click the
First Descent icon in the First Descent drawer; 4 MB of fast RAM is recommended when starting from Workbench.

![First Descent on Workbench](Docs/screenshots/6-workbench.png)

## More

- [dist/README.txt](dist/README.txt): the manual.
- [ASSETS.md](ASSETS.md): where every picture and sound comes from.
- [Docs/hra.md](Docs/hra.md): what is in the game and where in the code (Czech).

## Licence

The code is under the [Mozilla Public License 2.0](LICENSE). The graphics,
music, sounds and texts, and the names First Descent and Cyber Siege, are
(c) Solar Dragon, all rights reserved.

ACE is a submodule under its own licence (MPL 2.0). `web/data/` is an unchanged
copy of [EmulatorJS 4.2.3](https://github.com/EmulatorJS/EmulatorJS/tree/v4.2.3)
(GPLv3) with the [PUAE core](https://github.com/libretro/libretro-uae) (GPLv2),
which has the ROM of the [AROS project](https://github.com/aros-development-team/AROS)
(AROS Public License) built in.
