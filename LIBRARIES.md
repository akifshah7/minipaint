# What is on this machine

Nothing can be downloaded, so this is the full list. These are options, not decisions.

- g++ 13 (C++17 and C++20), CMake 3.28, Ninja, Make, pkg-config
- SDL2 2.30 (`pkg-config sdl2`): windows, mouse and keyboard events, putting pixels on screen
- Xlib headers, if SDL2 is not wanted
- zlib is installed, but the PNG code in this project is written by hand, compression included
- No test library, no image library (no libpng), no font library

For trying the program without a real screen: `xvfb-run`, `xdotool` (mouse and keys), `xwd` and ImageMagick `convert` (screenshots).
