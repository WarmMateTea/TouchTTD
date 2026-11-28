#!/usr/bin/env bash
# A local dedicated OpenTTD server on 127.0.0.1:3979, for testing the mobile multiplayer screens headless.
# Usage: tools/mobile/local_server.sh [stop]
# Join it from a headless client: main menu > Multiplayer > Add server > 127.0.0.1:3979 > Join.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
WORK=${WORK:-/tmp/ttd-local-server}
CFG="$WORK/server.cfg"
mkdir -p "$WORK"
# Match by config path with ps, not pkill -f: pkill -f would also match the shell running this script.
pids() { { ps -C openttd -o pid=,args= || true; } | awk -v cfg="$CFG" 'index($0, "-c " cfg) { print $1 }'; }
P=$(pids)
if [ -n "$P" ]; then kill $P 2>/dev/null || true; sleep 1; fi
if [ "${1:-}" = stop ]; then exit 0; fi
cat > "$CFG" <<CFG
[network]
server_name = TouchTTD test server
server_game_type = local
participate_survey = no
[gui]
autosave = off
CFG
"$ROOT/build/openttd" -c "$CFG" -x -D 127.0.0.1:3979 -g -G 777 >"$WORK/server.log" 2>&1 &
echo "Server starting on 127.0.0.1:3979. Log: $WORK/server.log"
