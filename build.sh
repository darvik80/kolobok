#!/usr/bin/env bash
# Clean Linux build of the game: the compiler and X11/audio headers from the distribution, libraries from Conan.
#
#   ./build.sh                 # Release -> build/linux/Release/kolobok
#   ./build.sh --debug         # Debug   -> build/linux/Debug/kolobok
#   ./build.sh --clean --run   # wipe the build folder first, start the game afterwards
set -euo pipefail
cd "$(dirname "$0")"

type=Release
clean=0
run=0
for arg in "$@"; do
    case "$arg" in
        --debug) type=Debug ;;
        --clean) clean=1 ;;
        --run) run=1 ;;
        *) echo "Unknown argument $arg (--debug, --clean, --run)" >&2; exit 2 ;;
    esac
done
out="build/linux/$type"

step() { printf '\033[36m=== %s ===\033[0m\n' "$*"; }

step 'System packages'
# SDL is built by Conan but takes the X11, OpenGL and sound headers from the system
packages=(build-essential pkg-config python3 pipx
          libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxinerama-dev libxss-dev libxxf86vm-dev
          libgl-dev libegl-dev libasound2-dev libpulse-dev)
if command -v apt-get >/dev/null; then
    missing=()
    for p in "${packages[@]}"; do
        dpkg -s "$p" >/dev/null 2>&1 || missing+=("$p")
    done
    if ((${#missing[@]})); then
        sudo apt-get update
        sudo apt-get install -y "${missing[@]}"
    fi
else
    echo "Not a Debian/Ubuntu system: install by hand the equivalents of: ${packages[*]}" >&2
fi

step 'Conan'
export PATH="$HOME/.local/bin:$PATH"
if ! command -v conan >/dev/null; then
    pipx install conan
fi
conan profile detect --exist-ok >/dev/null

if ((clean)) && [ -d build/linux ]; then
    step 'Clean build/linux'
    rm -rf build/linux
fi

step "Libraries and game ($type)"
# CMake and Ninja come from Conan too (tool_requires); system packages Conan recipes ask for are installed with sudo
conan_args=(build . -s "build_type=$type" -s compiler.cppstd=20 --build=missing
            -c tools.system.package_manager:mode=install -c tools.system.package_manager:sudo=True)
# WSL NAT sometimes cannot reach center2.conan.io: reuse the local cache offline
if ! conan "${conan_args[@]}"; then
    echo "Conan remotes unreachable — retrying with --no-remote" >&2
    conan "${conan_args[@]}" --no-remote
fi

exe="$out/kolobok"
[ -x "$exe" ] || { echo "No $exe after the build" >&2; exit 1; }
step 'Done'
echo "$exe"
if ((run)); then
    cd "$out" && ./kolobok
fi
