"""Loads the helpers of the approved title scene (materials, rocks, shaft, mech) without
editing it: scene.py renders at module level, so only the part above its scenes is run."""
import os
import sys

TITLE_SRC = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "title", "src"))


def load(ns, out_dir, seed_key="a"):
    src = open(os.path.join(TITLE_SRC, "scene.py")).read()
    src = src[:src.index("# ---------------------------------------------------------------- scene A")]
    saved = sys.argv
    sys.argv = ["blender", "--", seed_key, out_dir]
    exec(compile(src, "title_scene", "exec"), ns)
    sys.argv = saved
