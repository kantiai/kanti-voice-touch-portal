#!/bin/sh
# The real Touch Portal for Linux with the plugin in its folder. The program writes down the greeting it gets back.
set -u
mkdir -p out; curl -sfL -o tp.AppImage https://www.touch-portal.com/downloads/releases/linux/TouchPortal.AppImage; chmod +x tp.AppImage
P="$HOME/.config/TouchPortal/plugins"; mkdir -p "$P"; cp -R KantiVoice "$P/"
export DISPLAY=:9; Xvfb :9 -screen 0 1360x820x24 > /dev/null 2>&1 & sleep 2; export DISPLAY=:9; openbox > /dev/null 2>&1 & sleep 1
./tp.AppImage > out/tp.log 2>&1 & sleep 25; import -window root out/1.png
ps aux | grep -i kanti-voice | grep -v grep
sleep 5; xdotool key Return; sleep 5; import -window root out/2.png; ps aux | grep -i kanti-voice | grep -v grep
find "$HOME/.config/TouchPortal" "$HOME/TouchPortal" -maxdepth 2 2>/dev/null | head -40; tail -30 out/tp.log
