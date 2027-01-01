# Assets

The graphics, music, sounds and texts, and the names First Descent and Cyber
Siege, are (c) Solar Dragon, all rights reserved. The code is under the Mozilla
Public License 2.0 (`LICENSE`).

`tools/gen_art.py` fills `res/` with two palettes of 16 colours in 24 bits:
`tiles.gpl` for the tunnel, `drones.gpl` for the drones and the HUD. The HUD and
its pixel font are drawn by the script. The small pictures of sparks and of the
shots of the three levels are written as bit patterns in `src/shotgfx.c`; their
two colours are in the sprite palette. All of it is our own.

## Sound effects

`res/sfx/*.wav` are our own, synthesised from tones and seeded noise by
`tools/gen_sfx.py`; no recording, sample pack or other sound was used. The build
converts them with ACE's `audio_conv`. Volumes and priorities: `src/sfx.c`.

## Music

`res/music/` holds the title song, the flight song (ProTracker modules) and the
instruments both use (ACE's sample pack). `tools/music/gen_music.py` writes
them: our own composition, the instruments synthesised from tones and seeded
noise; no recording, sample pack, existing melody or other music was used. Style
A of issue #12, demos in `design/music/`. Master volumes: `src/music.c`.

## Tunnel

`res/tiles.png` (255 tiles of the crystal cave) and `res/tiles.gpl` are proposal
A of issue #8, taken from `design/tunnel/a_tiles.png` with the tiles reordered
for the game. Our own original art, computed by `design/tunnel/src/gen.py`; no
file of Cyber Siege or of anyone else was used.

After the pictures of the gates and turrets follow five of the energy cell, one
for each hit it survives in two looks (cracked, then also dimmed and with a
splinter off), and thirteen of the pipes of Veridie in the
rock (four pieces: a long one, a thin pair, a bend, an upright one). Both are
drawn by `tools/gen_art.py` over the cell and rock tiles above, in the colours
of the tunnel; where a pipe is laid is in `src/world.c`. Own original art.

## The mines and the hive

Sectors take turns with three looks of the tunnel (#31): the crystal cave, the
abandoned mines and the Voidborn hive. `res/mines.png`, `res/hive.png` and their
`.gpl` have the layout of `res/tiles.png`; `tools/gen_art.py` writes them with
`design/looks/src/tiles.py` (proposals "mines A" and "hive A" of
`design/looks/`), which computes the rock, the steel frames and lamps, the
vessels and egg sacs. The gate, turrets and cells are the crystal cave's
drawings in the colours of the look; the mines keep its conduits, the hive has
tendrils in their place. The pulsing, flash and low-energy colours are in
`src/veridie.c`. Own original art, computed by our scripts; nothing was
downloaded, generated online or taken from another game or from Cyber Siege.

## Gates

The last tiles of `res/tiles.png`, after the 255 of the tunnel, are the gate:
its parts closed, with the lock lit, damaged and the remains at the walls, look
A "Bulkhead" of `design/gate/`. `tools/gen_art.py` takes them from the drawing
code in `design/gate/src/` without changes to it, in the colours of the tunnel.
Our own original art; no file of Cyber Siege or of anyone else was used. The
CHECKPOINT text (in `res/boss_ui.png`) is drawn by `tools/gen_art.py` in the
way of the boss's warning. Its sound, `res/sfx/checkpoint.wav`, is our own
synthesis like the other effects.

## Turrets

The Voidborn turrets on the walls (32x32 pixels: idle, two steps of charging,
hit, wreck) are own original art, drawn by the script design/turret/src/turret.py
in the style of tunnel A and of the Bulkhead gate, in the 16 colours of the
tunnel. tools/gen_art.py cuts them into tiles together with the floor beside
them; the right wall is the mirror of the left one.

## Explosions and sparks

The medium explosion is that of the enemies' sheet below. The small one (a
Collector: three frames 32x28, appended to `res/drones.png`) and the large one
(a gate, a boss, the mech: three frames 64x56, `res/boom.png`) are own original
art, drawn by the script `design/explosion/src/explosion.py` in the drones'
colours. The sparks are single pixels computed by `src/effects.c`. No file or
art of anyone else was used.

## Enemies and the capsule

`res/drones.png` (Collector Drone, Dark Drone, their white hit frames and the
explosion, ten frames 32x28, then the two frames of the upgrade capsule, the
number of the formation bonus, the energy cell, the small explosion and its copy
in warm colours for a destroyed energy cell) and `res/drones.gpl` are proposal B of issue
#8, `design/enemies/b.png`, with two changes by `tools/gen_art.py`: the lit
colours of the Dark Drone are brighter, and the bonus number is drawn anew from
`src/config.h`. Our own original art, drawn by hand in
`design/enemies/src/art_b.py`: the drones only loosely recall those of Cyber
Siege, no file of it was used. The two pictures of an enemy shot are bit
patterns in `src/enemygfx.c`, in the mech's sprite colours 13-15.

## Bosses

`res/bulwark.png`, `res/matriarch.png` and `res/mantis.png` are the sheets of
BULWARK, MATRIARCH and MANTIS (proposals A, B and C of `design/boss/`): the
body, the pieces which make its poses, the name of the health bar, the warning,
the labels of the bonus, the engine glow and the shot. Each `.lay` file beside
them says where these lie and holds the lowest pixel of every column of the
body; the game puts the poses together at its start. `res/flame.png` (the flame
of all three) and `res/boss_ui.png` (health bar and the gates' CHECKPOINT) are
shared. All are written by `tools/gen_art.py` from the drawing code in
`design/boss/src/` without changes to it, in the colours of `res/drones.gpl`.
Our own original art; no file of Cyber Siege or of anyone else was used. The
energy cell which the bosses' minions leave is drawn by `tools/gen_art.py`. The
bosses' sounds are among the effects above (MANTIS announces its lunge with the
Dark Drone's charge): our own synthesis.

## Player's mech

`res/module.gpl` and the first five frames of `res/module.png` (idle, thrust,
explosion) are copies of `design/mech/mech.gpl` and `design/mech/mech_60.png`,
made by `tools/gen_art.py`, each below the one before it in a frame 44 lines
high. The last two frames, the mech short of energy (flaring lamps and long
flames, then dead thrusters and smoke; sparks in both), are made by the same
script from the idle one; with the first of them `src/game.c` turns the mech's
colours red.

Origin: our own renders of the model `BattleRobot.fbx` from Cyber Siege, a
model bought on the Unity Asset Store (#17): the renders may be published, the
model itself may not; it is not part of this repository, the floppy image or
the archive.

## Title picture

`design/title/final.png` and `design/title/press_fire.png` are our own pictures;
`tools/gen_art.py` turns them into `res/title.png`, `res/title_fire.png` and
`res/title.gpl` (256 colours). The mech in the picture is our own render of
`BattleRobot.fbx` from Cyber Siege, a model bought on the Unity Asset Store
(#17): only renders are published, never the model.

## Game Over picture

`design/gameover/b.png` is our own picture; `tools/gen_art.py` turns it into
`res/gameover.png`, `res/gameover_fire.png` (with the title's PRESS FIRE) and
`res/gameover.gpl`. The mech in the picture is our own render of
`BattleRobot.fbx` from Cyber Siege, a model bought on the Unity Asset Store
(#17): only renders are published, never the model. The letters of the two
printed lines are our own, `src/gameover.c`.

## Table of best scores

No picture was added: the screens for the initials and the table are drawn by
`src/hiscore.c` over the title picture. The 5x7 characters of `src/textgfx.c`
(those of the Game Over lines, completed to the whole alphabet, with two arrows)
are bit patterns drawn by us.

## Workbench icons

`dist/program.info` (the program), `dist/README.txt.info`, `dist/drawer.info` (the
drawer in the archive) and `dist/Disk.info` (the floppy) are written by
`tools/gen_icons.py`, which holds their pictures as patterns in the four colours
of Workbench. Our own pixel drawings; the mech is drawn after our own render
`design/mech/render/mech_60.png` of `BattleRobot.fbx` (#17), no part of the
model is in them.

## Story pictures

The four screens of the story (#14) show the chosen proposals 1a, 2a, 3b and 4a
of `design/story/`; `tools/gen_art.py` copies them to `res/story1.png` to
`story4.png` with their palettes (320x144, at most 32 colours, colour 0 black).
The words below them are drawn by the game. `tools/gen_art.py` also packs each
picture to `res/story1.pk` to `story4.pk` (an own simple LZ format, see
`src/unpack.h`); the game keeps them packed in memory and unpacks one only when
it is shown, so that the three looks of the tunnel fit a stock A1200 (#31). The
.png files are there to look at. The other proposals (1b, 2b, 3a,
4b) are not used; `sheet.png` shows all eight.

Our own pictures: `design/story/src/scenes.py` renders the planet, the mines,
the tunnels and the caverns in Blender (geometry computed by the script,
materials and rocks of the title scene), `compose.py` adds glows, flames, stars
and converts to indexed PNGs (`render.sh <dir>`, then `compose.py <dir>
design/story`; the renders stay outside the repository). The drones are the
pixels of `design/enemies/b.png`; the large ones of 2a and 2b are outlines after
them, drawn by `compose.py` at the picture's resolution. The wreck in 4a and 4b
is the damaged BULWARK drawn by `design/boss/src/`. The mech (3a, 3b, 4a, 4b) is
our own render of `BattleRobot.fbx` from Cyber Siege, a model bought on the
Unity Asset Store (#17): the renders may be published, the model itself may not
and is not part of this repository. No downloaded or generated art was used.

## Code linked into the program

- ACE, the Amiga C Engine (https://github.com/AmigaPorts/ACE), Mozilla Public
  License 2.0. Used unchanged, as the submodule `ACE`; release 1.0 is built
  from commit 9dbe71d. The licence asks that whoever gets the program is told where the
  source of ACE is: `dist/README.txt` does.
- ACE's module player is based on ptplayer by Frank Wille (public domain).
- The C library of the compiler (libnix, public domain) and GCC's support
  library (GCC Runtime Library Exception) of the `amigadev/crosstools`
  toolchain; neither asks for a notice.

## Release

`tools/release.sh` builds the floppy image and the archive. `tools/mkadf.py`,
which writes the image, is our own; the few bytes of its boot block are the
usual AmigaDOS boot code. Neither holds a Kickstart ROM, a Workbench file or
the mech's model.
