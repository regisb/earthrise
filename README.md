# Earthrise

## Build

Requirements:

- cmake
- [minifb](https://github.com/emoon/minifb)

On Fedora, install the following packages:

    sudo dnf install cmake make automake gcc gcc-c++ mesa-libGL-devel

Clone the repo with submodules:

    git clone --recurse-submodules https://github.com/regisb/earthrise/

Download miniaudio.h:

    curl https://raw.githubusercontent.com/mackron/miniaudio/refs/tags/0.11.25/miniaudio.h -o src/miniaudio.h

Generate cmake project

    mkdir build && cd build/
    cmake -D CMAKE_BUILD_TYPE=Release ..
    # OR build in debug mode:
    cmake -D CMAKE_BUILD_TYPE=Debug ..

Build:

    make

Run:

    ./earthrise
