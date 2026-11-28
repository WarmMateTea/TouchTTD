#!/usr/bin/env bash
# The designer's scenes for a skin (round 6 design §7), both orientations, at 40 %:
# shell idle, rail toolbar with a pending track, a sheet (Towns), the confirmation dialog, the main menu.
# Usage: tools/mobile/skin_scenes.sh SKIN_NUMBER OUTPREFIX   (0 Classic, 1 Slate, 2 Flat, 3 Glass)
cd "$(dirname "$0")/../.."
SKIN=$1; OUT=$2
c(){ xdotool mousemove $1 $2; sleep 0.25; xdotool click 1; sleep 0.9; }
setskin(){ xdotool mousemove 600 600; xdotool key grave; sleep 0.6; xdotool type "setting mobile_skin $SKIN"; xdotool key Return; sleep 0.6; xdotool key grave; sleep 1; }
shot(){ xdotool mousemove 5 5; sleep 0.6; import -window root -resize 40% "$OUT-$1.png"; }

tools/mobile/stop_headless.sh; sleep 1
DISPLAY_NUM=52 tools/mobile/run_headless.sh 2714 1222 >/dev/null; sleep 15; export DISPLAY=:52; setskin
shot L-shell
c 70 850; c 1900 175; shot L-towns; c 2650 57
c 70 1130; c 238 970; c 345 1150
xdotool mousemove 900 600; xdotool mousedown 1; for x in $(seq 900 60 1500); do xdotool mousemove $x 600; sleep 0.1; done; xdotool mouseup 1; sleep 1
shot L-rail; c 2327 1150; c 70 1130
c 70 70; c 980 590; shot L-confirm; xdotool key Escape; sleep 0.5
tools/mobile/stop_headless.sh; sleep 1
START=menu DISPLAY_NUM=53 tools/mobile/run_headless.sh 2714 1222 >/dev/null; sleep 12; export DISPLAY=:53; setskin; shot L-menu
tools/mobile/stop_headless.sh; sleep 1
DISPLAY_NUM=54 tools/mobile/run_headless.sh 1222 2714 >/dev/null; sleep 15; export DISPLAY=:54; setskin
shot P-shell
c 140 2667; c 140 1730; shot P-towns; c 1170 1660
c 607 2667; c 460 2380; c 210 2652
xdotool mousemove 300 900; xdotool mousedown 1; for y in $(seq 900 60 1400); do xdotool mousemove 300 $y; sleep 0.1; done; xdotool mouseup 1; sleep 1
shot P-rail
tools/mobile/stop_headless.sh; sleep 1
START=menu DISPLAY_NUM=55 tools/mobile/run_headless.sh 1222 2714 >/dev/null; sleep 12; export DISPLAY=:55; setskin; shot P-menu
tools/mobile/stop_headless.sh
