#!/bin/sh
# Render the layers of the story pictures, four at a time on four threads each.
# Usage: src/render.sh <render_dir> [1a 1b ...]
SRC=$(cd "$(dirname "$0")" && pwd)
OUT=$1; shift
mkdir -p "$OUT"
printf '%s\n' ${*:-1a 1b 2a 2b 3a 3b 4a 4b} | xargs -P 4 -I{} sh -c \
    '/snap/bin/blender -b --factory-startup -t 4 -P "$0/scenes.py" -- {} "$1/{}" > "$1/{}.log" 2>&1
     grep -E -A8 "Traceback|^Error" "$1/{}.log" | head -20' "$SRC" "$OUT"
