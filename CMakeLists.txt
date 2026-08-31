cmake_minimum_required(VERSION 3.15)

# Génère build/compile_commands.json, utilisé par clangd (autocomplétion / linting)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(earthrise C CXX) # indique les langages utilisés : C et C++

set(CMAKE_C_STANDARD 11)

# Include minifb as sub-project
add_subdirectory(deps/minifb)

# Executable (demo)
add_executable(earthrise src/main.c src/miniaudio.c)
target_link_libraries(earthrise minifb m pthread dl)

# Where to find headers
target_include_directories(earthrise PRIVATE src)
