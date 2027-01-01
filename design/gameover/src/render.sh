#!/bin/sh
# Render all layers: src/render.sh [abc...]
cd "$(dirname "$0")/.." || exit 1
for n in ${*:-a b c}; do
    /snap/bin/blender -b --factory-startup -P "$PWD/src/scenes.py" -- "$n" "$PWD/render/$n" > "render/$n.log" 2>&1
    grep -E "Error|Traceback" "render/$n.log" | head
    python3 -B -c "
from PIL import Image
n='$n'
b=Image.open(f'render/{n}/{n}_bg.png').convert('RGBA');b.alpha_composite(Image.open(f'render/{n}/{n}_mod.png').convert('RGBA'));b.resize((960,768)).save(f'render/{n}_raw.png')"
done
