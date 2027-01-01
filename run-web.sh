#!/bin/sh
# Plays the game in the web browser:
#   ./run-web.sh
# Needs only python3: the emulator and the finished floppy are in web/. A newer
# floppy made by tools/release.sh is used instead. The page is assembled into
# build/web and served to this computer only, until Ctrl+C.
# PORT chooses the port (else the first free one from 8000), NO_OPEN=1 does not
# open the browser.
set -e
PROJECT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if ! command -v python3 >/dev/null 2>&1; then
	echo "python3 is not installed" >&2
	exit 1
fi
"$PROJECT/tools/web.sh"
cd "$PROJECT/build/web"
exec python3 -u -c '
import os, sys, webbrowser
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

class Handler(SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cache-Control", "no-cache")  # a new build is seen at once
        super().end_headers()
    def log_message(self, *args):
        pass

port = os.environ.get("PORT")
server = None
for number in [int(port)] if port else range(8000, 8020):
    try:
        server = ThreadingHTTPServer(("127.0.0.1", number), Handler)
        break
    except OSError:
        pass
if not server:
    sys.exit("No free port, choose another with PORT=")
url = "http://127.0.0.1:%d/" % server.server_port
print("First Descent: %s  (Ctrl+C ends it)" % url)
if not os.environ.get("NO_OPEN"):
    webbrowser.open(url)
try:
    server.serve_forever()
except KeyboardInterrupt:
    print()
'
