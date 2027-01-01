#!/bin/sh
# Publishes the release on itch.io with butler, itch.io's own tool, in two
# channels: html5 is the game in the browser (the page of tools/web.sh with the
# game alone in the whole frame, played at 960 x 720), amiga the floppy, the
# archive for a hard disk and the manual.
#   tools/itch.sh            prepares both and shows what would be uploaded
#   tools/itch.sh upload     uploads them
# The word is needed because the page is public. Once before: make the project
# on itch.io, and log in. The login is kept in a file of its own, beside that of
# another account:
#   butler -i ~/.config/itch/solardragongames login
# ITCH overrides the project, ITCH_LOGIN the file (without it butler's usual one).
set -e
PROJECT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
VERSION=$(sed -n 's/^VERSION=//p' "$PROJECT/tools/release.sh")
ITCH=${ITCH:-solardragongames/first-descent}
LOGIN=${ITCH_LOGIN:-$HOME/.config/itch/solardragongames}
OUT=$PROJECT/build/itch

rm -rf "$OUT/html5" "$OUT/amiga"
mkdir -p "$OUT/amiga"
WEB_DIR=$OUT/html5 "$PROJECT/tools/web.sh" >/dev/null
mv "$OUT/html5/FirstDescent-$VERSION.zip" "$OUT/amiga/"
cp "$OUT/html5/FirstDescent-$VERSION.adf" "$PROJECT/dist/README.txt" "$OUT/amiga/"
sed 's/<html lang="en">/<html lang="en" class="embed">/' "$OUT/html5/index.html" > "$OUT/index.tmp"
mv "$OUT/index.tmp" "$OUT/html5/index.html"

echo "Version $VERSION for itch.io, project $ITCH:"
(cd "$OUT" && du -sh html5 amiga)
if [ "$1" != upload ]; then
	echo "Nothing was uploaded. To do it: tools/itch.sh upload"
	exit 0
fi

if ! command -v butler >/dev/null 2>&1; then
	echo "butler is missing, see https://itch.io/docs/butler/installing.html" >&2
	exit 1
fi
if [ -f "$LOGIN" ]; then
	set -- -i "$LOGIN"
else
	set --
fi
# Asked first: without a login or the project a push fails only half way
if ! butler "$@" status "$ITCH"; then
	echo "No access to $ITCH: make the project on itch.io, or log in (see this script)" >&2
	exit 1
fi
for channel in html5 amiga; do
	butler "$@" push "$OUT/$channel" "$ITCH:$channel" --userversion "$VERSION"
done
