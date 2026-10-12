#!/bin/bash
# screenshots of every screen at 1080p: tmp_view/<tag>_N.png
# usage: tools/shots.sh [tag] [tick] ["x0 x1 x2 x3 x4" - where the hero stands on each screen]
cd "$(dirname "$0")/.."
mkdir -p tmp_view
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
tag=${1:-v}
t=${2:-90}
xs=(${3:-200 200 200 200 200})
for s in 0 1 2 3 4; do
  ./cmake-build-wsl/kolobok --window 1920 1080 --screen $s --pos ${xs[$s]} 186 --shot $t tmp_view/${tag}_$s.png --ticks $((t + 1))
done
