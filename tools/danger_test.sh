#!/bin/bash
# the hero stands where an enemy walks and has to die (dead=1); next to a friend he has to live (dead=0)
cd "$(dirname "$0")/.."
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
for p in "3 280 400" "2 560 400" "4 548 40" "0 300 400"; do
  set -- $p
  ./cmake-build-wsl/kolobok --window 640 360 --screen $1 --pos $2 186 --ticks $3 2>&1 | tail -1
done
