FIRST DESCENT 1.0
by Solar Dragon

A vertical shooter for the Amiga 1200. Fly a mech down the crystal caves,
the abandoned mines and the Voidborn hive of Veridia, as far and with as
high a score as you can.


THE STORY

The year is 2347. On Kepler-186 the mines of Veridia have gone silent.
Something is moving below, and those who have seen it call it the Voidborn.
There is one mech and one way down. This is the First Descent.

First Descent is a prelude to Cyber Siege.


WHAT YOU NEED

  * Amiga 1200 (AGA) with Kickstart 3.0 or newer
  * 2 MB of chip RAM; booting from the game's floppy needs no fast RAM
  * to start the game from Workbench, fast RAM (4 MB) is recommended
  * a PAL display
  * a joystick in port 2 with one button, or the keyboard


STARTING FROM THE FLOPPY

Put the disk in DF0: and switch on or reset the Amiga. The game starts by
itself. After a few seconds a window says that it is loading. The title
picture comes after about half a minute, with LOADING under it; when that
changes to PRESS FIRE, a little over a minute after the start, it is ready.

Leave the disk write enabled (the little window in its corner closed), or
your best scores cannot be saved. The game runs from a write protected
disk too, and says NOT SAVED under the table.


STARTING FROM A HARD DISK

Unpack the archive; it makes one drawer, First Descent, and the drawer's
icon. Keep the two together. In the drawer are the program First Descent,
its data file data.pak and this text.

On Workbench open the drawer and double click the icon of First Descent. A
double click on the icon of this text shows it in MultiView. Or open a
Shell and start the program, from whatever directory you are in:

  "Work:Games/First Descent/First Descent"

(Write your own path, in quotes because of the space.) Keep data.pak in the
same drawer as the program; if it is missing or damaged, the program says
so and ends. The table of best scores is saved in that drawer too.

Fast RAM is recommended when starting from Workbench. Without it the game
needs almost all of the 2 MB; if it says that there is not enough memory,
close other programs and windows, boot without startup-sequence or use the
floppy. Started from Workbench it says such things in a window.


CONTROLS

                        Joystick port 2       Keyboard
  fly left and right    left, right           cursor left, right
  faster                up                    cursor up
  slower                down                  cursor down
  shoot (hold)          fire                  space bar
  pause                 second button         Esc, P or another key
  music on and off                            M

You cannot stop: let go of up and down and the mech returns to its cruising
speed.


TITLE, STORY AND GAME OVER

On the title press fire to start. The first game after starting the program
opens with three short screens of story, and one more follows the first
boss of every game. A screen goes on by itself after 8 seconds; fire or a
key goes on sooner, Esc skips the rest.

The title picture takes turns with the table of best scores. To leave the
game and return to AmigaDOS press Esc twice there.

On Game Over press fire to play again, or Esc for the title. A score good
enough for the table first asks for your name.


PAUSE

Esc, P or most other keys pause the game, as does a joystick's second button
if it has one. (Shift, Ctrl, Alt and the Amiga keys do nothing.)

Choose CONTINUE or QUIT TO TITLE with up and down, confirm with fire or the
space bar. P or the second button continues at once. A second press of Esc,
not too quickly after the first, quits to the title. A score good enough for
the table is not lost when you quit: you are asked for your name.


ENERGY AND LIVES

You have 3 lives. A life is lost when you hit the rock, a closed gate, an
enemy, its shot or the flame of a boss, or when your energy runs out.

The bar of energy empties as you fly; a full one lasts about 25 seconds.
Fly over the crystal energy cells to refill a quarter of it. Your shots can
destroy a cell too: you get points, but not its energy. Below a quarter the
alarm sounds and the mech turns red.


CAPSULES

Shoot down a whole formation of three or more enemies and it leaves a
capsule for a few seconds. Catch it for a better shot: there are three
levels, and the third flies on through the drones. At the third level a
capsule gives a little energy instead. A lost life takes one level away.


GATES

Three gates close every sector. Only the lock in the middle can be damaged,
and only once the whole gate is on the screen. A destroyed gate gives points
and energy and is your checkpoint: after a lost life you start again just
past it.


BOSSES

Each sector ends in a cavern with a boss. Some of its helpers leave energy
cells when you shoot them down. Lose a life and you fight on, the boss as
damaged as you left it. Beat it and the next, harder sector begins.


SCORE

Points come from distance, enemies, whole formations, turrets, gates and
bosses, and from destroyed energy cells. The faster you fly, the more the
distance is worth.


BEST SCORES

The ten best results are kept in the file scores.dat, with three characters
of your name and the sector you reached. BEST on the Game Over screen is the
first place of this table, or your score if it is higher.

To enter your name, type it, or choose each letter with up and down and go
on with fire or right; left or Backspace goes back. After the third
character press fire, right or Return. Esc takes the name as it is shown.

Saving takes a few seconds. Do not switch off or take out the disk while
SAVING is on the screen or the drive light is on.


CREDITS

First Descent is by Solar Dragon: program, graphics, music and sounds.
It takes place in the world of Cyber Siege.

It is built with ACE, the Amiga C Engine, licensed under the Mozilla Public
License 2.0. The source code of ACE (commit 9dbe71d, unchanged) is at

  https://github.com/AmigaPorts/ACE

and the text of the license at https://mozilla.org/MPL/2.0/

ACE's module player is based on ptplayer by Frank Wille (public domain).
