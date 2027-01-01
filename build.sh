#!/bin/sh
# Builds the game in a container and assembles the boot directory.
#   ./build.sh              normal build: build/obj, build/play
#   ./build.sh autopilot    unattended test build: build/obj-autopilot, build/autopilot
# BOOT_DIR overrides where the boot directory is assembled; a normal build keeps
# its table of best scores (scores.dat).
# ACE_DIR overrides the ACE submodule, for work on ACE itself.
# Needs podman or docker; on Linux also cmake and g++. Runs with the sh and the tools of Linux and macOS.
set -e
PROJECT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
# The multi-arch list (amd64, arm64) of amigadev/crosstools:m68k-amigaos
AMIGA_IMAGE=docker.io/amigadev/crosstools@sha256:fef0bec9e0bb575b40b94e05bdd151de9543fc9480b189b620e08b774a53788d
IMAGE=$AMIGA_IMAGE

BUILD=build/obj
BOOT=$PROJECT/build/play
FLAG=OFF
if [ "$1" = "autopilot" ]; then
	BUILD=build/obj-autopilot
	BOOT=$PROJECT/build/autopilot
	FLAG=ON
fi
BOOT=${BOOT_DIR:-$BOOT}

ACE=$PROJECT/ACE
ACE_INSIDE=/src/ACE
if [ -n "$ACE_DIR" ]; then
	ACE=$(CDPATH= cd -- "$ACE_DIR" && pwd)
	ACE_INSIDE=/ace
fi
if [ ! -f "$ACE/CMakeLists.txt" ]; then
	echo "ACE is missing in $ACE; run: git submodule update --init" >&2
	exit 1
fi

if command -v podman >/dev/null 2>&1; then
	ENGINE=podman
elif command -v docker >/dev/null 2>&1; then
	ENGINE=docker
else
	echo "Neither podman nor docker is installed" >&2
	exit 1
fi

# The same paths inside the container wherever the copy lies, so that every copy
# builds the same program
in_container() {
	set -- -v "$PROJECT:/src" -w /src "$IMAGE" sh -c "$1"
	if [ -n "$ACE_DIR" ]; then
		set -- -v "$ACE:/ace" "$@"
	fi
	# Docker runs as root: keep the files the user's
	if [ "$ENGINE" = docker ]; then
		set -- --user "$(id -u):$(id -g)" -e HOME=/tmp "$@"
	fi
	"$ENGINE" run --rm "$@"
}

echo "Source: $PROJECT"
echo "ACE: $ACE"

# ACE's converters run inside the container, so they are Linux programs. They
# are built once, into ACE/tools/bin; their libraries (fmt, freetype) are
# downloaded by that build. On Linux the computer's own compiler builds them.
# The container has none but the Amiga one, so elsewhere (macOS) an image with a
# compiler is made from it.
TOOLS="audio_conv bitmap_conv bitmap_transform palette_conv pak_tool sprite_conv"
missing=
for tool in $TOOLS; do
	[ -x "$ACE/tools/bin/$tool" ] || missing=1
done
if [ -n "$missing" ]; then
	FLAGS="-DCMAKE_BUILD_TYPE=Release -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_BZIP2=ON $TOOLS_CMAKE_FLAGS"
	if [ "$(uname)" = Linux ]; then
		cmake -S "$ACE/tools" -B "$PROJECT/build/ace-tools" $FLAGS
		cmake --build "$PROJECT/build/ace-tools" -j8 --target $TOOLS
	else
		printf 'FROM %s\nRUN apt-get update && apt-get install -y --no-install-recommends g++\n' "$IMAGE" |
			"$ENGINE" build -t first-descent-tools -
		IMAGE=first-descent-tools
		in_container "unset CMAKE_TOOLCHAIN_FILE CMAKE_PREFIX_PATH LD AR AS RANLIB
			export CC=/usr/bin/\$(uname -m)-linux-gnu-gcc CXX=/usr/bin/\$(uname -m)-linux-gnu-g++
			cmake -S $ACE_INSIDE/tools -B build/ace-tools $FLAGS && cmake --build build/ace-tools -j8 --target $TOOLS"
		IMAGE=$AMIGA_IMAGE
	fi
fi

in_container "cmake -S . -B $BUILD -DACE_PATH=$ACE_INSIDE -DCMAKE_BUILD_TYPE=Release -DM68K_CPU=68000 -DM68K_FPU=soft -DAUTOPILOT=$FLAG && cmake --build $BUILD -j8"

if [ "$FLAG" = "OFF" ] && [ -d "$BOOT" ]; then
	find "$BOOT" -mindepth 1 -maxdepth 1 ! -name scores.dat -exec rm -rf {} +
else
	rm -rf "$BOOT"
fi
mkdir -p "$BOOT/S"
# The names Workbench shows
cp "$PROJECT/$BUILD/first-descent" "$BOOT/First Descent"
cp "$PROJECT/dist/program.info" "$BOOT/First Descent.info"
cp "$PROJECT/$BUILD/data.pak" "$BOOT/"
echo '"First Descent"' > "$BOOT/S/Startup-Sequence"
if [ "$FLAG" = "ON" ]; then
	echo 'echo >quit.txt "returned to AmigaDOS"' >> "$BOOT/S/Startup-Sequence"
fi
echo "Boot directory: $BOOT"
