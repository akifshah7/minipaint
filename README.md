# minipaint

A small pixel paint program in C++, in the spirit of MS Paint. So far it opens a window showing a blank white 640 × 480 canvas, or the PNG file named on the command line, that you can draw on with the left and right mouse buttons, each in its own colour picked from the palette strip along the bottom or, with the eyedropper in the toolbox on the left, from the picture itself. The toolbox also has a straight line tool, a rectangle tool and an ellipse tool, which show the shape while you drag and draw it when you let go; the ellipse is the one that fits the box you drag out. While the rectangle tool or the ellipse tool is selected, two more buttons below the tools switch both between an outline and a filled shape. The last tool in the toolbox is the select tool: drag out a box with it and a dashed outline stays around the box. A drag that starts inside the box moves it, pixels and all, and the place it came from is filled with the secondary colour; a click outside the box or another tool puts the pixels down where they are and drops the selection. The Delete key fills the selected box with the secondary colour and drops the selection; if the box has been moved, it throws the moved pixels away instead. Ctrl+C copies the selected box, Ctrl+X copies it and then deletes it as the Delete key does, and Ctrl+V pastes the copy in the canvas's top-left corner as a selection that can be moved from there; the copy stays inside the program and is not shared with other programs. Dragging the small handle at the canvas's bottom-right corner resizes it. The picture cannot be saved yet: the code that writes it as a PNG file is in `src/core` and tested, but no key or button calls it. `FEATURES.md` lists what is built and what is planned.

    cmake -S . -B build -G Ninja
    cmake --build build
    ./build/minipaint
    ./build/minipaint picture.png
    ctest --test-dir build

Started with the name of a PNG file, it opens that picture, and the canvas takes its size. If the file cannot be read as a picture, it prints why and quits without opening a window. A name with no file behind it yet gives the blank canvas.

On a machine with no screen, start it with `xvfb-run -a ./build/minipaint`.
