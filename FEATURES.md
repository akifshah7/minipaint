# minipaint features

Everything we plan to build, in the order we plan to build it. The reasons are in `DESIGN.md`.

A box is ticked only when the feature is built and its tests pass. Nothing is built yet.

## Stage 1: Foundations

No window yet. The picture exists in memory and can be tested.

- [ ] `core`, `ui` and `sdl` folders, with `core` and `ui` built as libraries that are not given SDL
- [ ] Home-made check macro, and test programs registered with CTest
- [ ] Colour with red, green, blue and alpha
- [ ] Canvas: pixel grid with get and set, safe outside its edges
- [ ] New canvas starts opaque white
- [ ] Canvas size limit of 8192 × 8192

## Stage 2: A window you can draw in

- [ ] Our own input events: mouse down / move / up, wheel, key, window resized
- [ ] App that takes events and paints the whole window into a pixel buffer
- [ ] Canvas shown over a checkerboard, blended by its alpha
- [ ] SDL file: opens the window, translates events, shows the buffer
- [ ] Repaint only when something changes
- [ ] Pencil: strokes stay connected when the mouse moves fast
- [ ] Left button draws with the primary colour, right button with the secondary
- [ ] Start-up smoke check under `xvfb-run`

## Stage 3: Undo and redo

Built before the other tools so each of them is undoable from the start.

- [ ] One stroke is one undo step
- [ ] Undo and redo, many levels
- [ ] Drawing after an undo discards the redo steps
- [ ] Steps can record a change of canvas size, ready for stage 7

## Stage 4: Tools, toolbox and palette

- [ ] Tool model: every tool is press / drag / release in canvas coordinates
- [ ] Brush in a few sizes
- [ ] Eraser: paints the secondary colour
- [ ] Line, with a preview while dragging
- [ ] Rectangle, outline or filled
- [ ] Ellipse, outline or filled
- [ ] Flood fill, comparing all four channels
- [ ] Eyedropper: picks up colour and alpha, into primary or secondary by mouse button
- [ ] Icon-only toolbox, with the current tool marked
- [ ] Fixed palette strip, including a transparent swatch
- [ ] Display of the current primary and secondary colours
- [ ] Keyboard shortcuts for the tools

## Stage 5: Saving PNG

After this stage the program is usable for real drawings.

- [ ] File name taken from the command line; a new white canvas if the file does not exist yet
- [ ] Checksums
- [ ] Compressor
- [ ] PNG writer: one format, always with alpha
- [ ] Ctrl+S saves
- [ ] Closing with unsaved changes (behaviour not decided yet)
- [ ] ImageMagick `convert` opens what we save, with identical pixels

## Stage 6: Zoom and scrolling

- [ ] Integer zoom in and out
- [ ] Scrolling when the canvas is larger than the window
- [ ] Pixel grid at high zoom
- [ ] Every tool hits the right pixel at any zoom and scroll position

## Stage 7: Canvas resizing

- [ ] Three grips: right edge, bottom edge, corner
- [ ] Dotted outline while dragging; the resize is applied on release
- [ ] New area filled with the secondary colour
- [ ] Shrinking crops
- [ ] Grips snap to whole canvas pixels when zoomed in
- [ ] Resize is one undo step that restores the old size and the cropped pixels
- [ ] Limit of 8192 × 8192 enforced during the drag

## Stage 8: Opening PNG

The largest single piece of work. Any PNG, from any program.

- [ ] Full decompressor
- [ ] File structure and checksum checks
- [ ] Row filters
- [ ] Greyscale, RGB, palette, greyscale with alpha and RGB with alpha
- [ ] Bit depths 1, 2, 4, 8 and 16, with 16 reduced to 8
- [ ] Transparency given separately from the pixels (palette and single-colour transparency)
- [ ] Interlaced files
- [ ] Animated files show the still image
- [ ] Fully transparent pixels set to one value on load
- [ ] Semi-transparent pixels survive open and save unchanged
- [ ] Damaged or cut-off files are refused with a message, never a crash
- [ ] The file named on the command line is opened, and the canvas takes its size
- [ ] Decoded pixels match ImageMagick `convert` for a test file in every format

## Stage 9: Selection

- [ ] Rectangular select tool, with a dotted outline
- [ ] Move: the hole is filled with the secondary colour
- [ ] Copy and paste inside the program
- [ ] Moving and pasting replace what is underneath, transparent parts included
- [ ] Flip horizontally and vertically
- [ ] Rotate by 90°
- [ ] Every selection action is undoable

## Decisions needed before a stage can start

These are the open questions from `DESIGN.md`, placed at the stage that needs the answer.

- Stage 1: default size of a new canvas
- Stage 3: how undo stores its steps, and whether levels or memory are limited
- Stage 4: the palette colours and the keyboard shortcuts
- Stage 5: what happens when the window is closed with unsaved changes, given there are no dialogs

## Later, not scheduled

- See-through paste, like Paint's "transparent selection" toggle
- Text tool (out for now; needs a built-in bitmap font)
