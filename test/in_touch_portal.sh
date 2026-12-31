#!/bin/sh
# The real Touch Portal for Linux with the plugin in its folder. The program writes down the greeting it gets back.
set -u
mkdir -p out; curl -sfL -o tp.AppImage https://www.touch-portal.com/downloads/releases/linux/TouchPortal.AppImage; chmod +x tp.AppImage
P="$HOME/.config/TouchPortal/plugins"; mkdir -p "$P"; cp -R KantiVoice "$P/"
export DISPLAY=:9; Xvfb :9 -screen 0 1360x820x24 > /dev/null 2>&1 & sleep 2; export DISPLAY=:9; openbox > /dev/null 2>&1 & sleep 1
./tp.AppImage > out/tp.log 2>&1 & sleep 25; import -window root out/1.png
click() { xdotool mousemove $1 $2; sleep .5; xdotool click ${3:-1}; sleep 3; N=$((N + 1)); import -window root out/$N.png; }
N=1
click 984 479                  # Yes, trust the plugin. The setup window covers most of the question.
click 533 724                  # Skip the setup
click 984 479
click 566 500                  # Skip the tour
ps aux | grep "[k]anti-voice"; ss -tnp | grep 12136
click 452 596                  # an empty place on the page
click 452 596
click 200 142; xdotool type --delay 150 "Kanti"; sleep 3; import -window root out/typed.png
click 262 436; click 262 436 # Say a sentence
grep -i -E "kanti|plug" "$HOME/.config/TouchPortal/log.txt" | tail -15; grep -i kanti out/tp.log | tail
