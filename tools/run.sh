#!/bin/sh
# Starts the release floppy (tools/release.sh) on an emulated Amiga 1200:
#   tools/run.sh [kickstart.rom]
# With a Kickstart (the argument or KICKSTART) the Amiga has 2 MB of chip RAM
# and nothing more. Without one the emulator's built in AROS replacement is
# used, which also needs 4 MB of fast RAM.
# Uses Amiberry if installed, else FS-UAE. AMIBERRY or FSUAE give the path of a
# program which is not found by itself (an AppImage); EMULATOR=amiberry or
# EMULATOR=fs-uae chooses one. The disk in use is a copy, build/run/, which
# keeps what the emulator writes to it until a newer release is built.
set -e
PROJECT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)

ROM=${1:-$KICKSTART}
if [ -n "$ROM" ]; then
	if [ ! -f "$ROM" ]; then
		echo "No Kickstart file $ROM" >&2
		exit 1
	fi
	ROM=$(CDPATH= cd -- "$(dirname -- "$ROM")" && pwd)/$(basename -- "$ROM")
fi

RELEASE=
for file in "$PROJECT"/build/release/FirstDescent-*.adf; do
	[ -f "$file" ] && RELEASE=$file
done
if [ -z "$RELEASE" ]; then
	echo "No floppy image; run tools/release.sh first" >&2
	exit 1
fi
ADF=$PROJECT/build/run/$(basename "$RELEASE")
mkdir -p "$PROJECT/build/run"
if [ ! -f "$ADF" ] || [ "$RELEASE" -nt "$ADF" ]; then
	cp "$RELEASE" "$ADF"
fi

find_program() {
	for candidate in "$@"; do
		if [ -n "$candidate" ] && command -v "$candidate" >/dev/null 2>&1; then
			echo "$candidate"
			return
		fi
	done
}
AMIBERRY=${AMIBERRY:-$(find_program amiberry /Applications/Amiberry.app/Contents/MacOS/Amiberry)}
FSUAE=${FSUAE:-$(find_program fs-uae /Applications/FS-UAE.app/Contents/MacOS/fs-uae)}
if [ -z "$EMULATOR" ]; then
	if [ -n "$AMIBERRY" ]; then
		EMULATOR=amiberry
	elif [ -n "$FSUAE" ]; then
		EMULATOR=fs-uae
	fi
fi

case $EMULATOR in
amiberry)
	# Memory sizes in units of 512 KB (chip) and 1 MB (fast)
	if [ -n "$ROM" ]; then
		FAST=0
	else
		ROM=:AROS
		FAST=4
	fi
	exec "$AMIBERRY" --model A1200 -0 "$ADF" -s "kickstart_rom_file=$ROM" \
		-s chipmem_size=4 -s "fastmem_size=$FAST" -s use_gui=no -G
	;;
fs-uae)
	if [ -n "$ROM" ]; then
		FAST=0
	else
		ROM=internal
		FAST=4096
	fi
	exec "$FSUAE" --amiga_model=A1200 "--floppy_drive_0=$ADF" "--kickstart_file=$ROM" \
		--chip_memory=2048 "--fast_memory=$FAST"
	;;
*)
	echo "Neither Amiberry nor FS-UAE was found, see README.md" >&2
	exit 1
	;;
esac
