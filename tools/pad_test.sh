#!/bin/bash
# The pad path of the game against a virtual SDL gamepad: the button meanings, hot plug, a pulled
# plug and the spare that takes over. No hardware needed. A real pad is listed by "kolobok --pads".
# build.ps1 / build.sh build this test too; the plain cmake call only works in an MSVC shell.
cd "$(dirname "$0")/.." || exit 1
exe=${1:-}
if [ -z "$exe" ]; then
  for d in build/windows/Release build/linux/Release cmake-build-debug; do
    for n in pad_test pad_test.exe; do
      if [ -x "$d/$n" ]; then exe=$d/$n; break 2; fi
    done
  done
fi
if [ -z "$exe" ]; then
  echo "no pad_test built yet: run build.ps1 (or ./build.sh) first" >&2
  exit 1
fi
"$exe"
