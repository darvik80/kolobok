#!/bin/bash
cd "$(dirname "$0")/.."
cmake --build cmake-build-wsl -j8 2>&1 | grep -E 'error|Built'
cmake --build cmake-build-debug-wsl -j8 2>&1 | grep -E 'error|Built'
export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy
for t in 84 92 100 112; do
  ./cmake-build-wsl/dizzy --window 1920 1080 --screen 1 --pos 60 186 --keys '0:R' --shot $t tmp_view/fr_b$t.png --ticks $((t + 1))
done
./cmake-build-wsl/dizzy --window 1920 1080 --screen 1 --pos 420 186 --keys '0:L,40:-' --shot 60 tmp_view/hh_b.png --ticks 61
