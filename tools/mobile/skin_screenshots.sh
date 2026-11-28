#!/usr/bin/env bash
# Same scenes with a given binary: paused game, World hub (Towns) open, rail toolbar with a pending track; and portrait.
# Usage: tools/mobile/skin_screenshots.sh BINARY OUTPREFIX (an old binary needs a directory of its own: see docs/mobile/09-round6-implementation-log.md, item 6)
cd /etc/easypanel/projects/touch-ttd
BIN=$1; OUT=$2
tools/mobile/stop_headless.sh; sleep 1
OPENTTD=$BIN DISPLAY_NUM=55 tools/mobile/run_headless.sh 2714 1222 >/dev/null; sleep 15
export DISPLAY=:55
c(){ xdotool mousemove $1 $2; sleep 0.25; xdotool click 1; sleep 0.9; }
c 215 70                      # pause
c 70 850; c 1900 175          # World > Towns
xdotool mousemove 1000 700; sleep 1
import -window root ${OUT}-towns.png
c 2650 57                     # close hub
c 70 1130; c 238 970; c 345 1150   # Build > Rail > track tool
xdotool mousemove 900 600; xdotool mousedown 1; for x in $(seq 900 60 1500); do xdotool mousemove $x 600; sleep 0.1; done; xdotool mouseup 1; sleep 1
xdotool mousemove 300 300; sleep 1
import -window root ${OUT}-rail.png
tools/mobile/stop_headless.sh; sleep 1
OPENTTD=$BIN DISPLAY_NUM=56 tools/mobile/run_headless.sh 1222 2714 >/dev/null; sleep 15
export DISPLAY=:56
c 70 70 2>/dev/null
xdotool mousemove 70 70; sleep 0.25; xdotool click 1; sleep 1   # pause (portrait pill)
xdotool mousemove 852 2667; sleep 0.25; xdotool click 1; sleep 1  # Company hub
xdotool mousemove 600 300; sleep 1
import -window root ${OUT}-portrait.png
tools/mobile/stop_headless.sh
