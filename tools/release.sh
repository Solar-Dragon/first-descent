#!/bin/sh
# Builds the release into build/release: a bootable floppy image and an
# archive for a hard disk. One command, from any directory:
#   tools/release.sh
# BOOT_DIR and OUT_DIR override where it is built and assembled.
# Needs what build.sh needs, plus python3, zip and unzip.
set -e
VERSION=1.0
PROJECT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
# build.sh wipes its boot directory, so this one is only the release's
OUT=${OUT_DIR:-$PROJECT/build/release}
mkdir -p "$OUT"
OUT=$(CDPATH= cd -- "$OUT" && pwd)
BOOT=${BOOT_DIR:-$PROJECT/build/release/boot}
ADF=$OUT/FirstDescent-$VERSION.adf
ZIP=$OUT/FirstDescent-$VERSION.zip
README=$PROJECT/dist/README.txt
# Blocks which must stay free on the floppy: the table of best scores takes two
# for the file and two more while a new one is written beside the old one
MIN_FREE=8

# The text is read on the Amiga: ASCII, no tabs or CR, at most 76 columns
if LC_ALL=C grep -n '[^ -~]' "$README" || LC_ALL=C grep -n '.\{77,\}' "$README"; then
	echo "README.txt is not plain ASCII of at most 76 columns" >&2
	exit 1
fi

BOOT_DIR=$BOOT "$PROJECT/build.sh"

# Inside the output folder: nothing is written elsewhere
STAGE=$OUT/stage
rm -rf "$STAGE"
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/adf/S" "$STAGE/zip/First Descent"
rm -f "$ADF" "$ZIP"
# Only the named files: nothing else of the boot directory can slip in
for file in "First Descent" data.pak; do
	cp "$BOOT/$file" "$STAGE/adf/"
	cp "$BOOT/$file" "$STAGE/zip/First Descent/"
done
# A line in the Shell while the program itself is read from the floppy
{
	echo 'echo "First Descent is loading..."'
	cat "$BOOT/S/Startup-Sequence"
} > "$STAGE/adf/S/Startup-Sequence"
cp "$README" "$STAGE/adf/"
cp "$README" "$STAGE/zip/First Descent/"
# Workbench icons, drawn by tools/gen_icons.py: the floppy has its disk's, the
# archive its drawer's, which lies beside the drawer
for dir in "$STAGE/adf" "$STAGE/zip/First Descent"; do
	cp "$PROJECT/dist/program.info" "$dir/First Descent.info"
	cp "$PROJECT/dist/README.txt.info" "$dir/"
done
cp "$PROJECT/dist/Disk.info" "$STAGE/adf/"
cp "$PROJECT/dist/drawer.info" "$STAGE/zip/First Descent.info"

RESULT=$(python3 -I "$PROJECT/tools/mkadf.py" "$STAGE/adf" "$ADF" "First Descent")
echo "$RESULT"
USED=$(echo "$RESULT" | sed -n 's/.*: \([0-9]*\) of \([0-9]*\) blocks used$/\1/p')
FREE=$((1760 - 2 - USED)) # two boot blocks
if [ -z "$USED" ] || [ "$FREE" -lt "$MIN_FREE" ]; then
	echo "Not enough room on the floppy for the score file" >&2
	rm -f "$ADF"
	exit 1
fi
echo "Free on the floppy: $FREE blocks"

(cd "$STAGE/zip" && zip -q -X -r "$ZIP" "First Descent" "First Descent.info")
unzip -l "$ZIP"
ls -l "$ADF" "$ZIP"
