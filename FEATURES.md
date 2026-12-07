# minipaint features

Everything we plan to build, in the order we plan to build it. The reasons are in `DESIGN.md`.

A box is ticked only when the feature is built and its tests pass. So far: stage 1; stage 2 apart from wheel events and all keys but Delete, C, V, X, Y and Z; from stage 3 undo and redo, with Ctrl+Z and Ctrl+Y, of pencil strokes, lines, rectangles, ellipses, canvas resizes, moves of the selection and deletes with the Delete key, but not yet of a cut or a paste; from stage 4 the palette strip, the display of the two colours, the eyedropper, the line tool, the rectangle and ellipse tools, outline or filled, the flood fill and the toolbox; from stage 5 the checksums, the compressor, the PNG writer and the optimised build; from stage 7 resizing by the corner grip, as one undo step; and from stage 8 the decompressor, a PNG reader that so far takes all five kinds of file at 8 bits or fewer, not interlaced, and opening the file named on the command line; and from stage 9 the select tool, and moving, deleting, copying, cutting and pasting the selection. Nothing in the window calls the writer yet.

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
- [x] Our own input events: key down, for Delete, C, V, X, Y and Z, with whether Ctrl is held
- [ ] Our own input events: wheel, the other keys, and whether Shift is held (nothing uses them yet)
- [x] App that takes events and paints the whole window into a pixel buffer
- [x] Canvas shown over a checkerboard, blended by its alpha
- [x] SDL file: opens the window, translates events, shows the buffer
- [x] Repaint only when something changes
- [x] Pencil: strokes stay connected when the mouse moves fast
- [x] Left button draws with the primary colour, right button with the secondary
- [x] Start-up smoke check under `xvfb-run`

## Stage 3: Undo and redo

Built before the other tools so each of them is undoable from the start.

- [x] One stroke is one undo step (a pencil stroke, and a drawn line, rectangle or ellipse; each new drawing tool hands over its step the same way)
- [x] Undo and redo, many levels (Ctrl+Z takes back steps one at a time, the latest first, and Ctrl+Y brings them back in the order they were made; both reach as far as the last change that is not a step yet, which is a cut or a paste)
- [x] Drawing after an undo discards the redo steps
- [x] Steps can record a change of canvas size, ready for stage 7

## Stage 4: Tools, toolbox and palette

- [ ] Tool model: every tool is press / drag / release in canvas coordinates (all seven tools so far work this way; the line, the rectangle and the ellipse share one model, the pencil, the eyedropper, the select tool and the bucket are still separate)
- [ ] Brush in a few sizes
- [ ] Eraser: paints the secondary colour
- [x] Line, with a preview while dragging
- [x] Rectangle, outline, with a preview while dragging
- [x] Rectangle, filled, chosen with the style buttons that the toolbox shows for the rectangle and ellipse tools
- [x] Ellipse, outline, with a preview while dragging
- [x] Ellipse, filled, chosen with the same style buttons
- [ ] Abandoning a line, rectangle or ellipse mid-drag, so that nothing is drawn, and a move of the selection, so that it goes back (how is not decided yet)
- [ ] Shift while dragging holds a line to level, upright or 45°, and a rectangle or ellipse to a square or circle (needs key events)
- [x] Flood fill, comparing all four channels (the bucket: a click fills with the primary colour, a right click with the secondary, as one undo step)
- [x] Eyedropper: picks up colour and alpha, into primary or secondary by mouse button
- [x] Icon-only toolbox, with the current tool marked (pencil, eyedropper, line, rectangle, ellipse, select and bucket so far; each new tool adds its button, and the rectangle and the ellipse have two style buttons below them)
- [x] Fixed palette strip, including a transparent swatch
- [x] Display of the current primary and secondary colours
- [ ] Keyboard shortcuts for the tools

## Stage 5: Saving PNG

After this stage the program is usable for real drawings.

- [ ] File name taken from the command line; a new white canvas if the file does not exist yet (the name is taken for opening, and a file that does not exist gives a new white canvas; the name is not kept for saving yet)
- [x] Checksums
- [x] Compressor
- [x] PNG writer: one format, always with alpha
- [ ] Ctrl+S saves (a selection that has been moved or pasted is not on the canvas until it is put down, so a save has to put it down first or write it in)
- [ ] A save that fails leaves the file that was there as it was (how is not decided yet)
- [ ] Row filters that never make a file larger than it would be with no filtering
- [x] The build is optimised unless asked otherwise (`-DCMAKE_BUILD_TYPE=Debug` gives the unoptimised one)
- [ ] Closing with unsaved changes (behaviour not decided yet)
- [x] ImageMagick `convert` opens what we save, with identical pixels

## Stage 6: Zoom and scrolling

- [ ] Integer zoom in and out
- [ ] Scrolling when the canvas is larger than the window
- [ ] A paste goes to the top-left corner of what is on screen (it goes to the canvas's top-left corner, which is the same place until the canvas can be scrolled)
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
- [x] Resize is one undo step that restores the old size and the cropped pixels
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

- [x] Rectangular select tool, with a dashed outline
- [x] Move: the hole is filled with the secondary colour
- [x] Delete key: the selected box is filled with the secondary colour, or a moved selection is thrown away, and the selection is dropped
- [x] Copy, cut and paste inside the program (Ctrl+C, Ctrl+X and Ctrl+V; the copy is pasted as a floating selection in the canvas's top-left corner)
- [x] Moving and pasting replace what is underneath, transparent parts included
- [ ] Flip horizontally and vertically
- [ ] Rotate by 90°
- [ ] A paste larger than the canvas (so far it is pasted whole and cropped when put down; whether the canvas should grow instead is not decided)
- [ ] Dropping the selection, and selecting the whole picture, from the keyboard (needs more keys passed on)
- [x] A move of the selection is one undo step, from when the pixels are lifted to when they are put down
- [x] A delete with the Delete key is one undo step, whether it wipes the box or throws moved pixels away
- [ ] A cut and a paste are undo steps (not yet: each forgets the steps before it)

## Found while building

Gaps in what is built so far. Each is closed by the unticked item named with it, unless it says that none is planned.

- **No edge grips.** The canvas can only be resized from its corner; the right-edge and bottom-edge grips in `DESIGN.md` are missing. Stage 7, "Right-edge grip and bottom-edge grip".
- **No scrolling when the canvas is bigger than the window.** The part of the picture that does not fit cannot be seen, and the corner grip ends up outside the window or under the palette strip. Until scrolling exists, the only way back is to make the window bigger. Stage 6, "Scrolling when the canvas is larger than the window" and "The resize grips can be scrolled into view".
- **A line, rectangle or ellipse cannot be abandoned mid-drag.** Once the button is down on the canvas, letting go always draws the shape. Paint abandons it when the other mouse button is pressed during the drag; here that press is ignored. A move of the selection cannot be abandoned mid-drag either. Once the button is up, Ctrl+Z takes back the shape or the move. Stage 4, "Abandoning a line, rectangle or ellipse mid-drag".
- **The same box cannot be dragged out twice by hand.** Nothing shows which canvas pixel the mouse is on: there is no zoom, no pixel grid and no readout of the position. Two drags meant to cover the same box usually differ by a pixel at one corner, and for an ellipse that shifts one side of the outline by a pixel. With the same two corner pixels the shape is the same whichever way it is dragged. Stage 6, "Integer zoom in and out" and "Pixel grid at high zoom".
- **No Shift to constrain a shape.** A line goes at whatever angle the mouse gives, and a square or a circle has to be dragged out by eye. Paint holds them with Shift. Stage 4, "Shift while dragging", which needs the key events of stage 2.
- **The picture cannot be saved from the window.** The PNG writer is built and tested, but no key or button calls it, and the file name from the command line is used only for opening. Stage 5, "File name taken from the command line" and "Ctrl+S saves".
- **An opened picture larger than the window is cut off.** The canvas takes the picture's size but the window stays 800 × 600, which shows 756 × 552 of it, and a screen can be smaller than the picture however large the window is made. Stage 6, "Scrolling when the canvas is larger than the window".
- **Some PNG files from other programs are still refused.** The reader takes every kind of PNG at 8 bits or fewer that is not interlaced, which is what most programs write most of the time. 16-bit files and interlaced files are refused with a message that names the kind. So is an RGB or greyscale file that marks one colour as transparent, which would otherwise open with that colour showing. Stage 8, the bit depth, separate transparency and interlacing items.
- **Opening a very large picture takes over a second.** Nothing has been done yet to make the reader quick. A blank canvas of the largest size, 8192 × 8192, takes about 1.6 seconds to open, and one of 4000 × 4000 about 0.38: about 6 thousandths of a second for each megabyte of pixels. A picture with grain in it, such as a photograph, takes about twice as long for its size: 0.19 seconds at 2048 × 2048, which would be about 3 seconds at the largest size. In each case a little over half the time goes in the decompressor, and the rest in undoing the row filters and putting the pixels on the canvas. A 640 × 480 picture opens in under a hundredth of a second. No item is planned yet.
- **A picture with grain in it saves slowly.** A photograph, or anything else where next to no two pixels side by side are alike, takes about 4.7 seconds to save at 2048 × 2048, which would be over a minute at the largest size. Nearly all of that is the compressor trying up to 128 earlier places for every byte and finding few copies. Trying 32 would save that picture in about 1.7 seconds and make its file 2.6% larger; trying 8 would take about 0.7 seconds and 7% more. That trades size for time, and it stays at 128 for now. Flat pictures are not part of this: a blank canvas of the largest size saves in about 0.07 seconds, and one with shapes drawn all over it in about 0.55. No item is planned yet.
- **A fill of an area in very many short pieces takes up to half a second.** The bucket works along rows, so it is quick where the area is wide: the whole of a blank 4000 × 4000 canvas fills in about 0.013 seconds. Where the area is a great many pieces a pixel or two wide, each piece costs about as much as a long one. The worst found at 4000 × 4000 is a comb of teeth one pixel wide, at about 0.44 seconds: the fill goes down each tooth a row at a time. A canvas with 30% of its pixels black at random takes about 0.35 seconds, and a dot on every other pixel of every other row about 0.21. No item is planned yet.
- **A detailed picture of few colours saves larger than it needs to.** The writer picks each row's filter by the rule the PNG specification suggests, which suits flat drawings and photographs but not fine detail in few colours: ImageMagick's 640 × 480 logo saves as 67 KB, against 42 KB with no filtering. The file is still correct. Stage 5, "Row filters that never make a file larger".
- **A selection cannot be flipped or rotated.** It can be moved, deleted, copied, cut and pasted, and that is all. Stage 9, the flip and rotate items.
- **A cut or a paste cannot be taken back.** They are not undo steps yet, so what Ctrl+X wipes is gone, and once a pasted selection is put down, what it covers is gone, and so is any part of it left hanging over the canvas's edge. A moved selection that is cut while it floats is gone too, and its hole stays. The Delete key is an undo step and loses nothing. Stage 9, "A cut and a paste are undo steps".
- **A click on the toolbox puts down a selection that hangs over the left edge.** Pushing a box part-way off the left edge of the canvas leaves the mouse over the toolbox, which starts 8 pixels from the canvas. A click there on a tool button chooses that tool, which puts the selection down, and the part that hung over is cropped off. Ctrl+Z brings the pixels back whole, to where they were lifted from. Paint puts a selection down the same way when a tool is chosen, so no item is planned; whether anything should change is not decided.
- **A selection can only be dropped with the mouse.** A click on the canvas outside the box, or choosing another tool, drops it. There is no key for that, and none to select the whole picture; a box dragged from corner to corner does that. Stage 9, "Dropping the selection, and selecting the whole picture, from the keyboard".
- **A copy larger than the canvas loses its overhang.** A copy can be larger than the canvas when the canvas was made smaller after copying. It is pasted whole and hangs over the right and bottom edges, and what hangs over is lost when it is put down. Paint makes the canvas larger instead. Stage 9, "A paste larger than the canvas".
- **A large selection takes its memory three times.** The canvas, a floating selection and the copy kept for pasting each hold their own pixels: for the whole of the largest canvas, 256 MB each. Nothing limits this yet; it belongs with the memory question of stage 3.
- **Undo and redo stop at the last cut or paste.** These are not undo steps yet. Taking back a step from before one of them, or bringing back one undone before it, would put old pixels over what it did, so each of them makes the program forget the steps before it, undone ones included: Ctrl+Z and Ctrl+Y then do nothing until something new is drawn, moved or resized. While a pasted block floats, and after it is put down, Ctrl+Z does not take it away. Stage 9, "A cut and a paste are undo steps".
- **Nothing limits how many steps are kept for undo and redo.** Each step, undone or not, keeps one colour for every pixel it changed or cropped off until something makes the program forget it, except that a fill, a filled shape, a delete and the hole of a move keep a stretch of a row that was all one colour as that one colour. That is small for a pencil stroke or an outline, and for any of those four over flat colour: under a hundred kilobytes for the whole of a blank canvas of the largest size. Over a busy picture, such as a photograph, they still keep about as much as their part of the canvas takes, as do the landing of a move and a shrink for the part it crops off: 1.2 MB for a filled rectangle over the whole of a busy 640 × 480 canvas, 256 MB over the whole of the largest one. Stage 3, in "Decisions needed" below.
- **Ctrl+Shift+Z undoes instead of redoing.** It is the other usual key for redo, beside Ctrl+Y. Whether Shift is held is not passed on yet, so it arrives as Ctrl+Z and takes back another step. Stage 2, "Our own input events: wheel, the other keys, and whether Shift is held".
- **A save that fails part-way spoils the file that was there.** The new file is written straight over the old one, so if the disk fills up half-way, a cut-off file is left in its place. The save reports the failure, and the picture is still in the program. Stage 5, "A save that fails leaves the file that was there as it was".

## Decisions needed before a stage can start

These are the open questions from `DESIGN.md`, placed at the stage that needs the answer.

- Stage 3: how undo stores its steps, and whether levels or memory are limited (for now a step is stored as the pixels it changed, in runs along a row, with the colour each had before, or one colour for a run that was all one colour and was set to one colour, or for a resize as the two sizes, the fill colour and the cropped pixels; nothing is limited; this is provisional)
- Stage 4: the keyboard shortcuts (Delete, Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+Z and Ctrl+Y are settled; the keys for the tools are not)
- Stage 4: how a shape is abandoned mid-drag: the other mouse button, as in Paint, or Escape, which needs key events
- Stage 5: what happens when the window is closed with unsaved changes, given there are no dialogs
- Stage 5: where a save that failed is reported, given there are no dialogs (the writer hands back the reason as text)
- Stage 5: how a failed save is kept from spoiling the old file: writing the new one beside it and swapping them at the end is the usual way
- Stage 5: whether a save puts a floating selection down or writes it in and leaves it floating
- Stage 9: whether a paste larger than the canvas makes the canvas grow, as in Paint, or is cropped, as now
- Stage 9: which keys drop the selection and select the whole picture: Escape and Ctrl+A are the usual ones

## Later, not scheduled

- See-through paste, like Paint's "transparent selection" toggle
- Text tool (out for now; needs a built-in bitmap font)
