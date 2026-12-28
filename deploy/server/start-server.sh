#!/bin/sh
# Same-container loopback only. Do not consume the desktop servercmdline.txt.
set -eu
cd "$(dirname "$0")"
exec ./ac_server -i127.0.0.1 -f29863 -c2 -Aconfig/outbreak-teams-server.cfg -LS5 -LF5 -Z0
