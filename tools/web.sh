#!/bin/sh
# Assembles the page which plays the game in the browser into build/web: the
# page and EmulatorJS 4.2.3 from web/, and the floppy and the archive, newly
# made ones (tools/release.sh) or else the finished ones kept in web/.
#   tools/web.sh
# WEB_DIR overrides where the page is assembled. Runs with the sh and the tools
# of Linux and macOS.
set -e
PROJECT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT=${WEB_DIR:-$PROJECT/build/web}
VERSION=$(sed -n 's/^VERSION=//p' "$PROJECT/tools/release.sh")
NAME=FirstDescent-$VERSION
FROM=$PROJECT/build/release
if [ ! -f "$FROM/$NAME.adf" ] || [ ! -f "$FROM/$NAME.zip" ]; then
	FROM=$PROJECT/web
fi
if [ ! -f "$FROM/$NAME.adf" ] || [ ! -f "$FROM/$NAME.zip" ]; then
	echo "No floppy of version $VERSION; run tools/release.sh first" >&2
	exit 1
fi

mkdir -p "$OUT"
OUT=$(CDPATH= cd -- "$OUT" && pwd)
# Only what this script puts there is removed
rm -rf "$OUT/data"
rm -f "$OUT"/FirstDescent-*.adf "$OUT"/FirstDescent-*.zip "$OUT/index.html"
cp -R "$PROJECT/web/data" "$OUT/data"
cp "$FROM/$NAME.adf" "$FROM/$NAME.zip" "$OUT/"
sed "s/@VERSION@/$VERSION/g" "$PROJECT/web/index.html" > "$OUT/index.html"
echo "Page: $OUT"
