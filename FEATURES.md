# minipaint features

Everything we plan to build, in the order we plan to build it. The reasons are in `DESIGN.md`.

A box is ticked only when the feature is built and its tests pass. So far: stage 1; stage 2 apart from wheel and key events; from stage 4 the palette strip, the display of the two colours, the eyedropper, the line tool, the rectangle and ellipse tools, outline or filled, and the toolbox; from stage 5 the checksums, the compressor and the PNG writer; from stage 7 resizing by the corner grip; and from stage 8 the decompressor, a PNG reader that so far takes all five kinds of file at 8 bits or fewer, not interlaced, and opening the file named on the command line. Nothing in the window calls the writer yet. Stage 3 is not started, so nothing can be undone yet.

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

- [ ] File name taken from the command line; a new white canvas if the file does not exist yet (the name is taken for opening, and a file that does not exist gives a new white canvas; the name is not kept for saving yet)
- [x] Checksums
- [x] Compressor
- [x] PNG writer: one format, always with alpha
- [ ] Ctrl+S saves
- [ ] A save that fails leaves the file that was there as it was (how is not decided yet)
- [ ] Row filters that never make a file larger than it would be with no filtering
- [ ] The build is optimised unless asked otherwise
- [ ] Closing with unsaved changes (behaviour not decided yet)
- [x] ImageMagick `convert` opens what we save, with identical pixels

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

- [x] Full decompressor
- [x] File structure and checksum checks
- [x] Row filters
- [x] Greyscale, RGB, palette, greyscale with alpha and RGB with alpha (at 16 bits and interlaced they wait for the items below)
- [ ] Bit depths 1, 2, 4, 8 and 16, with 16 reduced to 8 (1, 2, 4 and 8 so far; 16-bit files are refused by name)
- [ ] Transparency given separately from the pixels (palette and single-colour transparency; the alphas of a palette's colours are read, but an RGB or greyscale file that marks a colour as transparent is refused by name so far)
- [ ] Interlaced files (refused by name so far)
- [x] Animated files show the still image
- [x] Fully transparent pixels set to one value on load
- [x] Semi-transparent pixels survive open and save unchanged
- [x] Damaged or cut-off files are refused with a message, never a crash
- [x] The file named on the command line is opened, and the canvas takes its size
- [x] A file that cannot be opened: the reason is printed and the program quits, with no window and no blank canvas
- [ ] Decoded pixels match ImageMagick `convert` for a test file in every format (they do for the formats read so far: all five kinds at every depth up to 8 bits, not interlaced)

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
- **The picture cannot be saved from the window.** The PNG writer is built and tested, but no key or button calls it, and the file name from the command line is used only for opening. Stage 5, "File name taken from the command line" and "Ctrl+S saves".
- **An opened picture larger than the window is cut off.** The canvas takes the picture's size but the window stays 800 × 600, which shows 756 × 552 of it, and a screen can be smaller than the picture however large the window is made. Stage 6, "Scrolling when the canvas is larger than the window".
- **Some PNG files from other programs are still refused.** The reader takes every kind of PNG at 8 bits or fewer that is not interlaced, which is what most programs write most of the time. 16-bit files and interlaced files are refused with a message that names the kind. So is an RGB or greyscale file that marks one colour as transparent, which would otherwise open with that colour showing. Stage 8, the bit depth, separate transparency and interlacing items.
- **Saving and opening a very large picture is slow.** `CMakeLists.txt` asks the compiler for no optimisation. The largest canvas, 8192 × 8192, takes about 20 seconds to save and 5 to open; with `-O2` it is about 5 and 1.5. A 640 × 480 picture takes under a tenth of a second either way. Stage 5, "The build is optimised unless asked otherwise".
- **A detailed picture of few colours saves larger than it needs to.** The writer picks each row's filter by the rule the PNG specification suggests, which suits flat drawings and photographs but not fine detail in few colours: ImageMagick's 640 × 480 logo saves as 67 KB, against 42 KB with no filtering. The file is still correct. Stage 5, "Row filters that never make a file larger".
- **A save that fails part-way spoils the file that was there.** The new file is written straight over the old one, so if the disk fills up half-way, a cut-off file is left in its place. The save reports the failure, and the picture is still in the program. Stage 5, "A save that fails leaves the file that was there as it was".

## Decisions needed before a stage can start

These are the open questions from `DESIGN.md`, placed at the stage that needs the answer.

- Stage 3: how undo stores its steps, and whether levels or memory are limited
- Stage 4: the keyboard shortcuts
- Stage 4: how a shape is abandoned mid-drag: the other mouse button, as in Paint, or Escape, which needs key events
- Stage 5: what happens when the window is closed with unsaved changes, given there are no dialogs
- Stage 5: where a save that failed is reported, given there are no dialogs (the writer hands back the reason as text)
- Stage 5: how a failed save is kept from spoiling the old file: writing the new one beside it and swapping them at the end is the usual way

## Later, not scheduled

- See-through paste, like Paint's "transparent selection" toggle
- Text tool (out for now; needs a built-in bitmap font)
