"""Proposal B: our own drones, drawn by hand, no file of Cyber Siege is used.

From Cyber Siege only the idea is taken: the Collector is a small round green
harvester with a lamp and a visor, the Dark Drone a broad wine red hunter with
glowing eyes. Each grid is the left half of a 32x28 frame; build.py mirrors it
and adds the black outline. Letters: see PALETTE in build.py.
"""

# A beetle pod: a shell split by a seam, a wide amber visor and two grappling
# claws with which it collects
COLLECTOR = """
................
................
................
............HHHs
..........HPPPGs
.........HPPHHGs
........HPPHHGGs
.......SHHHHGGGs
......SSHHGGGGgs
.....PSsGGGGgggs
....PSsgssssssss
...PPs.sgsoooooo
...PSs.sgsooyyyP
...SSSsSgsooooyy
...sSSSsggssssss
....sss.sggGGGGs
....SS..SsggGGGs
...PSS...SSsgggs
...PSs.....SsSSP
...PSs......SSsy
...PSSs......sss
....PSSs........
.....PPSs.......
.......Ps.......
................
................
................
................
"""

# A hunter: a low armoured head between two blade wings with horns reaching up,
# two slanted eyes and a pair of jaws around the muzzle
DARK = """
................
................
................
.....NN.........
.....NNM...NNNNP
.....MNM.NNNNNNs
.....MNN.NNNMMMs
.....MNNNNMMMMmy
......MNNMMMMMss
......MNMmmMMMMs
.....NNNmryommMs
....NNNMmoyyyrms
...NNMMMMmmoyyos
...NMMMMMMMmmrms
...MMMmmMMMMmmsS
...MMm..mMmmmmsS
...Mm....mNMmmms
...m.....NNMms.r
.........NMms..r
.........NMms..r
.........NMs...s
.........NMs...s
.........Nm.....
.........Pm.....
..........P.....
................
................
................
"""
