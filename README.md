# minipaint

A small pixel paint program in C++, in the spirit of MS Paint. So far it opens a window showing a blank white 640 × 480 canvas that you can draw on with the left and right mouse buttons, each in its own colour picked from the palette strip along the bottom or, with the eyedropper in the toolbox on the left, from the picture itself. Dragging the small handle at the canvas's bottom-right corner resizes it. `FEATURES.md` lists what is built and what is planned.

    cmake -S . -B build -G Ninja
    cmake --build build
    ./build/minipaint
    ctest --test-dir build

On a machine with no screen, start it with `xvfb-run -a ./build/minipaint`.
