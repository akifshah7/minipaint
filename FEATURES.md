# minipaint features

Everything we plan to build, in the order we plan to build it. The reasons are in `DESIGN.md`.

A box is ticked only when the feature is built and its tests pass. So far: stage 1; stage 2 apart from wheel and key events; from stage 4 the palette strip, the display of the two colours, the eyedropper, the line tool, the rectangle and ellipse tools, outline or filled, and the toolbox; and from stage 7 resizing by the corner grip. Stage 3 is not started, so nothing can be undone yet.

Gaps that turned up while building are listed under "Found while building" near the end.

## Stage 1: Foundations

No window yet. The picture exists in memory and can be tested.

- [x] `core`, `ui` and `sdl` folders, with `core` and `ui` built as libraries that are not given SDL
- [x] Home-made check macro, and test programs registered with CTest
- [x] Colour with red, green, blue and alpha
- [x] Canvas: pixel grid with get and set, safe outside its edges
- [x] New canvas starts opaque white, 640 × 480
- [x] Canvas size limit of 8192 × 8192

## Stage 2: A window you can draw in

- [x] Our own input events: mouse down / move / up, window resized
- [ ] Our own input events: wheel, key (nothing uses them yet)
- [x] App that takes events and paints the whole window into a pixel buffer
- [x] Canvas shown over a checkerboard, blended by its alpha
- [x] SDL file: opens the window, translates events, shows the buffer
- [x] Repaint only when something changes
- [x] Pencil: strokes stay connected when the mouse moves fast
- [x] Left button draws with the primary colour, right button with the secondary
- [x] Start-up smoke check under `xvfb-run`

## Stage 3: Undo and redo

Built before the other tools so each of them is undoable from the start.

- [ ] One stroke is one undo step
- [ ] Undo and redo, many levels
- [ ] Drawing after an undo discards the redo steps
- [ ] Steps can record a change of canvas size, ready for stage 7

## Stage 4: Tools, toolbox and palette

- [ ] Tool model: every tool is press / drag / release in canvas coordinates (all five tools so far work this way; the line, the rectangle and the ellipse share one model, the pencil and the eyedropper are still separate)
- [ ] Brush in a few sizes
- [ ] Eraser: paints the secondary colour
- [x] Line, with a preview while dragging
- [x] Rectangle, outline, with a preview while dragging
- [x] Rectangle, filled, chosen with the style buttons that the toolbox shows for the rectangle and ellipse tools
- [x] Ellipse, outline, with a preview while dragging
- [x] Ellipse, filled, chosen with the same style buttons
- [ ] Abandoning a line, rectangle or ellipse mid-drag, so that nothing is drawn (how is not decided yet)
- [ ] Shift while dragging holds a line to level, upright or 45°, and a rectangle or ellipse to a square or circle (needs key events)
- [ ] Flood fill, comparing all four channels
- [x] Eyedropper: picks up colour and alpha, into primary or secondary by mouse button
- [x] Icon-only toolbox, with the current tool marked (pencil, eyedropper, line, rectangle and ellipse so far; each new tool adds its button, and the rectangle and the ellipse have two style buttons below them)
- [x] Fixed palette strip, including a transparent swatch
- [x] Display of the current primary and secondary colours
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
- [ ] The resize grips can be scrolled into view when the canvas is larger than the window
- [ ] Pixel grid at high zoom
- [ ] Every tool hits the right pixel at any zoom and scroll position

## Stage 7: Canvas resizing

- [x] Corner grip, at the bottom-right corner
- [ ] Right-edge grip and bottom-edge grip
- [x] Dotted outline while dragging; the resize is applied on release
- [x] New area filled with the secondary colour
- [x] Shrinking crops
- [ ] Grips snap to whole canvas pixels when zoomed in
- [ ] Resize is one undo step that restores the old size and the cropped pixels (there is no undo yet, so cropped pixels are lost)
- [x] Limit of 8192 × 8192 enforced during the drag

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

## Found while building

Gaps in what is built so far. Each is closed by the unticked item named with it.

- **No edge grips.** The canvas can only be resized from its corner; the right-edge and bottom-edge grips in `DESIGN.md` are missing. Stage 7, "Right-edge grip and bottom-edge grip".
- **No scrolling when the canvas is bigger than the window.** The part of the picture that does not fit cannot be seen, and the corner grip ends up outside the window or under the palette strip. Until scrolling exists, the only way back is to make the window bigger. Stage 6, "Scrolling when the canvas is larger than the window" and "The resize grips can be scrolled into view".
- **Shrinking the canvas loses pixels for good.** There is no undo yet, so what is cropped off cannot be brought back. Stage 7, "Resize is one undo step", which needs stage 3.
- **A line, rectangle or ellipse cannot be abandoned mid-drag.** Once the button is down on the canvas, letting go always draws the shape. Paint abandons it when the other mouse button is pressed during the drag; here that press is ignored. Stage 4, "Abandoning a line, rectangle or ellipse mid-drag".
- **No Shift to constrain a shape.** A line goes at whatever angle the mouse gives, and a square or a circle has to be dragged out by eye. Paint holds them with Shift. Stage 4, "Shift while dragging", which needs the key events of stage 2.
- **A drawn shape cannot be taken back.** There is no undo yet, and a filled rectangle or ellipse can cover a large part of the picture. Stage 3, "One stroke is one undo step".

## Decisions needed before a stage can start

These are the open questions from `DESIGN.md`, placed at the stage that needs the answer.

- Stage 3: how undo stores its steps, and whether levels or memory are limited
- Stage 4: the keyboard shortcuts
- Stage 4: how a shape is abandoned mid-drag: the other mouse button, as in Paint, or Escape, which needs key events
- Stage 5: what happens when the window is closed with unsaved changes, given there are no dialogs

## Later, not scheduled

- See-through paste, like Paint's "transparent selection" toggle
- Text tool (out for now; needs a built-in bitmap font)
