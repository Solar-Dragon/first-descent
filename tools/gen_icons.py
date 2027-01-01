#!/usr/bin/env python3
"""
Writes the Workbench icons of the release into dist/: gen_icons.py
The pictures are drawn here, in the four colours every Workbench 3.x has; the
mech is drawn after our own render design/mech/render/mech_60.png. A Workbench
pixel of 640x256 is about twice as high as it is wide, so the pictures are
squat. Only the standard library is needed.
"""
import pathlib
import struct

DIST = pathlib.Path(__file__).resolve().parent.parent / "dist"
# Pens of the Workbench: . grey, # black, w white, b blue
PENS = {".": 0, "#": 1, "w": 2, "b": 3}
NO_POSITION = 0x80000000
WBDISK, WBDRAWER, WBTOOL, WBPROJECT = 1, 2, 3, 4


def mirrored(half):
    return [row + row[::-1] for row in half.split()]


# The left half of the mech. The last rows are room for the flames of the
# thrusters, which burn while the icon is selected.
MECH = mirrored("""
............................
..######....................
..#ww.#..............#######
..#ww.#.......###...#wwwwwww
..#####......#www#.#wbbbbbbb
..#ww.#.......###..#wbb#####
..#ww.#...........#wbbb#w###
.########.........#wbbb#b###
#wwwwwww#....#####wbbbb#b###
#wbbbbbb#..##wwwwwbbbbb#bbbb
#wbbbbbb####wbbbbbbbbbb#####
###########wbbbb##bbbbbwwwww
.#wwwwww##wwbbb#ww#bbbbwbbb#
.#wbbbbb#..#wbbb##bbbbbwbbb#
.#wbbbbb#..#wbbbbbbbb##bwbbb
.########...##wbbbb#########
..............####bbbbbbbbbb
.........####.#########bbbbb
........#wbbb#.########.####
.......#wbbb##.########.....
.......#wbb#....######......
......#wbbb#....######......
......#wbb#.................
.......####.................
............................
............................
............................
............................
""")

# Added below the thruster (columns 16-21 of the half) when selected
FLAME = """
#bwwwwb#
#bwwwwb#
.#bwwb#.
.#bwwb#.
..#bb#..
...##...
""".split()


def burning(picture):
    rows = [list(row) for row in picture]
    width = len(rows[0])
    for i, line in enumerate(FLAME):
        for x, pen in enumerate(line):
            if pen != ".":
                rows[22 + i][15 + x] = rows[22 + i][width - 16 - x] = pen
    return ["".join(row) for row in rows]


# A drawer with the mech's canopy as its badge, closed and pulled open
DRAWER = mirrored("""
........................
...#####################
..#wwwwwwwwwwwwwwwwwwwww
.#w.....................
########################
#wwwwwwwwwwwwwwwwwwwwwww
#wbbbbbbbbbbbbbbbbbbbbbb
#wbbbbbbbbbbbbbbbbbbbbbb
#wbbbbbbbbbbbbbbbb######
#wbbbbbbbbbbbbbbbb#wwwww
#wbbbbbbbbbbbbbbbb######
#wbbbbbbbbbbbbbbbbbbbbbb
#wbbbbbbbbbbbbbbbbbbbbbb
#wbbbbbbbbbbbbbbbbbbbbbb
########################
""")
DRAWER_OPEN = mirrored("""
...#####################
..#w####################
.#w#####################
#w######################
########################
#wwwwwwwwwwwwwwwwwwwwwww
#wbbbbbbbbbbbbbbbbbbbbbb
#wbbbbbbbbbbbbbbbbbbbbbb
#wbbbbbbbbbbbbbbbb######
#wbbbbbbbbbbbbbbbb#wwwww
#wbbbbbbbbbbbbbbbb######
#wbbbbbbbbbbbbbbbbbbbbbb
#wbbbbbbbbbbbbbbbbbbbbbb
#wbbbbbbbbbbbbbbbbbbbbbb
########################
""")

# A floppy disk with a small mech on its label
DISK = mirrored("""
####################
#bbbbbb#wwwwwwwwwwww
#bbbbbb#wwwwwwwww##w
#bbbbbb#wwwwwwwww##w
#bbbbbb#wwwwwwwww##w
#bbbbbb#wwwwwwwwwwww
#bbbbbb#############
#bbbbbbbbbbbbbbbbbbb
#bbbb###############
#bbbb#wwwwwwwwwww###
#bbbb#w##wwwww##bbbb
#bbbb#w##ww####bb##b
#bbbb#w##ww##b#bb##b
#bbbb#w##ww####bbbbb
#bbbb#wwwwww##bbbbbb
#bbbb#wwwww##w##wwww
#bbbb#wwwww##wwwwwww
####################
""")

# A written page with a turned corner
PAGE = """
#########################.......
#wwwwwwwwwwwwwwwwwwwwwww##......
#wwwwwwwwwwwwwwwwwwwwwww#w#.....
#wwbbbbbbbbbbbbbwwwwwwww#ww#....
#wwwwwwwwwwwwwwwwwwwwwww#####...
#wwwwwwwwwwwwwwwwwwwwwwwwwww#...
#ww######w####w########wwwww#...
#wwwwwwwwwwwwwwwwwwwwwwwwwww#...
#ww####w########w######wwwww#...
#wwwwwwwwwwwwwwwwwwwwwwwwwww#...
#ww########w######w#wwwwwwww#...
#wwwwwwwwwwwwwwwwwwwwwwwwwww#...
#ww#####w#####w####w###wwwww#...
#wwwwwwwwwwwwwwwwwwwwwwwwwww#...
#ww######w########wwwwwwwwww#...
#wwwwwwwwwwwwwwwwwwwwwwwwwww#...
#############################...
""".split()


def selected_page(picture):
    return [row.translate(str.maketrans("w#b", "bww")) if 0 < y < len(picture) - 1
            else row for y, row in enumerate(picture)]


def selected_disk(picture):
    """The shell of the disk lights up, the label stays."""
    return [row.translate(str.maketrans("bw", "wb")) for row in picture]


def image(picture):
    """struct Image and its two bit planes."""
    width, height = len(picture[0]), len(picture)
    assert all(len(row) == width for row in picture), "uneven picture"
    data = bytearray()
    for plane in range(2):
        for row in picture:
            bits = "".join(str(PENS[pen] >> plane & 1) for pen in row)
            bits += "0" * (-width % 16)
            data += int(bits, 2).to_bytes(len(bits) // 8, "big")
    return struct.pack(">5HLBBL", 0, 0, width, height, 2, 1, 3, 0, 0) + data


def icon(name, kind, normal, selected, tool=None, stack=0, x=None, y=None,
         window=None):
    """
    A DiskObject. window = (left, top, width, height) of the window of a disk or
    a drawer, which then shows only icons, as icons.
    """
    assert len(normal) == len(selected) and len(normal[0]) == len(selected[0])
    gadget = struct.pack(
        ">L4h3H3LlLHL", 0, 0, 0, len(normal[0]), len(normal),
        6, 3, 1,  # a picture for each state; RELVERIFY, IMMEDIATE; boolean
        1, 1, 0, 0, 0, 0, 1)  # UserData 1: the drawer data has its 2.0 part
    data = struct.pack(">HH", 0xE310, 1) + gadget + struct.pack(
        ">BBLLLLLLl", kind, 0, 1 if tool else 0, 0,
        NO_POSITION if x is None else x, NO_POSITION if y is None else y,
        1 if window else 0, 0, stack)
    assert len(data) == 78
    if window:
        # struct NewWindow as Workbench saves it, and the position inside
        data += struct.pack(
            ">4hBBLLLLLLL4HHll", *window, 255, 255, 0, 0x0240027F,
            0, 0, 0, 0, 0, 90, 40, 0xFFFF, 0xFFFF, 1, 0, 0)
    data += image(normal) + image(selected)
    if tool:
        text = tool.encode("latin-1") + b"\0"
        data += struct.pack(">L", len(text)) + text
    if window:
        data += struct.pack(">LH", 1, 1)  # only icons; view by icon
    (DIST / name).write_bytes(data)


# program.info and drawer.info are both "First Descent.info" on the Amiga, see
# tools/release.sh.
# The game's drawer and the floppy's root show the program and the manual
GAME = dict(x=24, y=8)
MANUAL = dict(x=160, y=10)
WINDOW = (60, 40, 320, 90)

icon("program.info", WBTOOL, MECH, burning(MECH), stack=8192, **GAME)
icon("README.txt.info", WBPROJECT, PAGE, selected_page(PAGE),
     tool="SYS:Utilities/MultiView", stack=8192, **MANUAL)
icon("drawer.info", WBDRAWER, DRAWER, DRAWER_OPEN, window=WINDOW)
icon("Disk.info", WBDISK, DISK, selected_disk(DISK), tool="SYS:System/DiskCopy",
     window=WINDOW)
