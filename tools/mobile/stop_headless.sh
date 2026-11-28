#!/usr/bin/env bash
# Stop the OpenTTD and the Xvfb servers started by run_headless.sh.
# Every headless OpenTTD using the private config is stopped, whatever its display: games left running eat the CPU.

CFG="${WORK:-/tmp/ttd-headless}/openttd.cfg"
pids() { ps -C openttd -o pid=,args= | awk -v cfg="$CFG" 'index($0, "-c " cfg) { print $1 }'; }
P=$(pids); [ -n "$P" ] && kill $P 2>/dev/null
for _ in 1 2 3 4 5; do [ -z "$(pids)" ] && break; sleep 0.5; done
P=$(pids); [ -n "$P" ] && kill -9 $P 2>/dev/null
# Every Xvfb run_headless.sh started, whatever its display: each run with another DISPLAY_NUM used to leave one behind.
pkill -f "^Xvfb :[0-9]+ -screen 0 [0-9]+x[0-9]+x24 -nolisten tcp$" 2>/dev/null || true
exit 0
