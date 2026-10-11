#!/bin/bash

echo "=== Installing dependencies ==="
sudo apt update
sudo apt install -y build-essential cmake libsdl2-dev libsdl2-image-dev libsdl2-mixer-dev libmpg123-dev libao-dev libfftw3-dev

echo ""
echo "=== Building project ==="
cd /mnt/d/Projects/cpp/dizzy
rm -rf build
mkdir build
cd build

echo "Running cmake..."
cmake ..

echo ""
echo "Running make..."
make -j4

echo ""
echo "=== Build complete ==="
if [ -f "./dizzy" ]; then
    echo "Executable created: $(ls -lh ./dizzy)"
    echo ""
    echo "To run the game:"
    echo "  cd /mnt/d/Projects/cpp/dizzy/build"
    echo "  ./dizzy"
else
    echo "ERROR: Build failed!"
    exit 1
fi
