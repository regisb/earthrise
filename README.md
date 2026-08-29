# Earthrise

## Build

Requirements:

- cmake
- [minifb](https://github.com/emoon/minifb)

On Fedora, install the following packages:

    sudo dnf install cmake make automake gcc gcc-c++ mesa-libGL-devel

Generate cmake project

    mkdir build && cd build/
    cmake ..
    # OR build in debug mode:
    cmake -D CMAKE_BUILD_TYPE=Debug ..

Build:

    make

Run:

    ./earthrise
