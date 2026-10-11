#!/bin/bash
# screenshots of every screen at 1080p: tmp_view/v_N.png
cd "$(dirname "$0")/.."
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
for s in 0 1 2 3 4; do
  ./cmake-build-wsl/dizzy --window 1920 1080 --screen $s --pos 200 186 --shot ${1:-90} tmp_view/v_$s.png --ticks $(( ${1:-90} + 1 ))
done
