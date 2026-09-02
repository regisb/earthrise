# Earthrise

This is my submission for the Briançon Code Club 2026 game jam (demo party).

[![Youtube video](./video.png)](https://www.youtube.com/watch?v=YWMz2ZUxG3I)

Here are contributions from fellow programmers @Jehadel and @AsuTale:

- https://github.com/Jehadel/cube
- https://github.com/AsuTale/gravity_demo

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

# Copyright notice

Music was sampled from the film *2001: A Space Odyssey*. (all rights reserved and whatnot)

# License

All code is distributed under the AGPL v3 license. See [LICENSE.txt](./LICENSE.txt).
