# minipaint features

Everything we plan to build, in the order we plan to build it. The reasons are in `DESIGN.md`.

A box is ticked only when the feature is built and its tests pass. So far: stage 1; stage 2 apart from wheel events and all keys but Delete, C, S, V, X, Y and Z; from stage 3 undo and redo, with Ctrl+Z and Ctrl+Y, of pencil strokes, lines, rectangles, ellipses, canvas resizes, moves of the selection, deletes with the Delete key, cuts and pastes, with the steps kept held to 256 MB of memory; from stage 4 the palette strip, the display of the two colours, the eyedropper, the line tool, the rectangle and ellipse tools, outline or filled, the flood fill and the toolbox; from stage 5 the checksums, the compressor, the PNG writer, the optimised build and saving with Ctrl+S to the file named on the command line; from stage 7 resizing by the corner grip, as one undo step; and from stage 8 the decompressor, a PNG reader that so far takes all five kinds of file at 8 bits or fewer, not interlaced, and opening the file named on the command line; and from stage 9 the select tool, and moving, deleting, copying, cutting and pasting the selection; and from stage 10 adding a layer on top of the picture, choosing which layer the tools draw on, deleting that layer, moving it up or down among the others, and hiding a layer and showing it again, with adding, deleting and moving a layer each an undo step.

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
- [x] Our own input events: key down, for Delete, C, S, V, X, Y and Z, with whether Ctrl is held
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
- [x] Undo and redo, many levels (Ctrl+Z takes back steps one at a time, the latest first, and Ctrl+Y brings them back in the order they were made; every change to the pixels of the picture is a step)
- [x] Drawing after an undo discards the redo steps
- [x] Steps can record a change of canvas size, ready for stage 7
- [x] The steps kept take no more than 256 MB of memory: a new step that takes them over it pushes the oldest out, as many as it takes, and is itself always kept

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
- [x] Icon-only toolbox, with the current tool marked (pencil, eyedropper, line, rectangle, ellipse, select and bucket so far; each new tool adds its button, and the rectangle and the ellipse have two style buttons below them; below those are the four layer buttons and the layer marks of stage 10)
- [x] Fixed palette strip, including a transparent swatch
- [x] Display of the current primary and secondary colours
- [ ] Keyboard shortcuts for the tools

## Stage 5: Saving PNG

After this stage the program is usable for real drawings.

- [x] File name taken from the command line; a new white canvas if the file does not exist yet (the first Ctrl+S makes the file)
- [x] Checksums
- [x] Compressor
- [x] PNG writer: one format, always with alpha
- [x] Ctrl+S saves the picture as it is seen to the file named on the command line: the layers that are not hidden combined into one, and a selection that has been moved or pasted written in where it floats, which it goes on doing
- [ ] A save that fails leaves the file that was there as it was (not yet: the new file is written straight over the old one; writing it beside the old one and swapping the two at the end is the usual way, and is not decided)
- [ ] Saving a picture that was started without a file name (so far Ctrl+S saves nothing and says so; a name made up by the program, one that is not taken yet, is one way, and is not decided)
- [ ] A sign in the window that a save was made, or that it failed (so far a save that works shows nothing, and one that fails is printed where the program was started from)
- [ ] Row filters that never make a file larger than it would be with no filtering
- [x] The build is optimised unless asked otherwise (`-DCMAKE_BUILD_TYPE=Debug` gives the unoptimised one)
- [ ] Closing with unsaved changes (so far the window closes at once, saved or not, and the program does not keep track of which; behaviour not decided yet)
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
- [x] A cut is one undo step, as a delete with the Delete key is; taking it back leaves the copy to paste
- [x] A paste is one undo step, from Ctrl+V to when the pasted block is put down; Ctrl+Z while the block still floats throws it away

## Stage 10: Layers

Added to the plan after the other stages. Adding a layer, drawing on it, choosing a layer, deleting one, hiding one and moving one are what was asked for, and the other ticked items came with building those. The unticked ones are the usual next steps, listed so they are not forgotten; none of them is decided.

- [x] A new, fully see-through layer on top of the picture, added with the first layer button in the toolbox, as one undo step
- [x] The tools draw on the new layer; what is under it shows wherever it is see-through, and is not touched
- [x] One mark in the toolbox for each layer, the top layer's first, with the one the tools draw on in white
- [x] The eyedropper picks up the colour that is seen, every layer that is not hidden included
- [x] Moving, deleting and cutting on a layer above the bottom one leave it see-through, not the secondary colour
- [x] A resize of the canvas resizes every layer, as one undo step
- [x] Choosing which layer the tools draw on, with a click on its mark; what is drawn on a lower layer lies under the layers above it
- [ ] Reaching the marks that do not fit in the toolbox (those of the lowest layers are left out when the window is too short for them all)
- [x] Deleting the layer the tools draw on, with the second layer button, as one undo step that brings it back with everything on it; the last layer cannot be deleted
- [x] Hiding a layer and showing it again, with a right click on its mark, which gets a dashed frame; nothing is drawn on a hidden layer
- [x] Changing the order of the layers: the third and fourth layer buttons move the layer the tools draw on one place up or down, as one undo step
- [ ] Merging a layer into the one under it
- [ ] A fill that goes by what is seen instead of by its own layer
- [ ] A limit on how many layers there can be, or on their memory

## Found while building

Gaps in what is built so far. Each is closed by the unticked item named with it, unless it says that none is planned.

- **No edge grips.** The canvas can only be resized from its corner; the right-edge and bottom-edge grips in `DESIGN.md` are missing. Stage 7, "Right-edge grip and bottom-edge grip".
- **No scrolling when the canvas is bigger than the window.** The part of the picture that does not fit cannot be seen, and the corner grip ends up outside the window or under the palette strip. Until scrolling exists, the only way back is to make the window bigger. Stage 6, "Scrolling when the canvas is larger than the window" and "The resize grips can be scrolled into view".
- **A line, rectangle or ellipse cannot be abandoned mid-drag.** Once the button is down on the canvas, letting go always draws the shape. Paint abandons it when the other mouse button is pressed during the drag; here that press is ignored. A move of the selection cannot be abandoned mid-drag either. Once the button is up, Ctrl+Z takes back the shape or the move. Stage 4, "Abandoning a line, rectangle or ellipse mid-drag".
- **The same box cannot be dragged out twice by hand.** Nothing shows which canvas pixel the mouse is on: there is no zoom, no pixel grid and no readout of the position. Two drags meant to cover the same box usually differ by a pixel at one corner, and for an ellipse that shifts one side of the outline by a pixel. With the same two corner pixels the shape is the same whichever way it is dragged. Stage 6, "Integer zoom in and out" and "Pixel grid at high zoom".
- **No Shift to constrain a shape.** A line goes at whatever angle the mouse gives, and a square or a circle has to be dragged out by eye. Paint holds them with Shift. Stage 4, "Shift while dragging", which needs the key events of stage 2.
- **Nothing in the window shows that a save was made, or that it failed.** Ctrl+S that works is silent. One that fails prints the reason where the program was started from, and the window looks the same either way; started from somewhere that shows no output, the reason is not seen at all. With no font, the window's title bar is the one place that could say it. Stage 5, "A sign in the window that a save was made".
- **Started without a file name, a picture cannot be saved.** Ctrl+S then prints that there is no file to save to and saves nothing, and with no file dialog there is no way to name one once the program is running: whatever was drawn is lost when the window is closed. A name made up by the program, in the folder it was started in, would be one way out. Stage 5, "Saving a picture that was started without a file name".
- **Closing the window loses unsaved work without a word.** The window closes at once, whether or not the picture has changed since it was last saved, and the program does not keep track of that. Stage 5, "Closing with unsaved changes".
- **A save keeps only what is seen.** The layers are written as one picture, so opened again it has one layer; that much is PNG, and is in "Decisions needed" below. Hidden layers are left out, and with every layer hidden the file is see-through all over, with nothing asked. The picture stays whole in the program. No item is planned.
- **Saving over an opened file keeps its pixels and nothing else.** The file is always written with red, green, blue and alpha at 8 bits each, whatever it was before: a palette or greyscale file comes back larger. What the reader passes over is not written back: the frames of an animated file, a colour profile or gamma, which other programs use to show the colours, and notes such as the author or the date. No item is planned.
- **An opened picture larger than the window is cut off.** The canvas takes the picture's size but the window stays 800 × 600, which shows 756 × 552 of it, and a screen can be smaller than the picture however large the window is made. Stage 6, "Scrolling when the canvas is larger than the window".
- **Some PNG files from other programs are still refused.** The reader takes every kind of PNG at 8 bits or fewer that is not interlaced, which is what most programs write most of the time. 16-bit files and interlaced files are refused with a message that names the kind. So is an RGB or greyscale file that marks one colour as transparent, which would otherwise open with that colour showing. Stage 8, the bit depth, separate transparency and interlacing items.
- **Opening a very large picture takes over a second.** Nothing has been done yet to make the reader quick. A blank canvas of the largest size, 8192 × 8192, takes about 1.6 seconds to open, and one of 4000 × 4000 about 0.38: about 6 thousandths of a second for each megabyte of pixels. A picture with grain in it, such as a photograph, takes about twice as long for its size: 0.19 seconds at 2048 × 2048, which would be about 3 seconds at the largest size. In each case a little over half the time goes in the decompressor, and the rest in undoing the row filters and putting the pixels on the canvas. A 640 × 480 picture opens in under a hundredth of a second. No item is planned yet.
- **A picture with grain in it saves slowly, and the window does not respond meanwhile.** A photograph, or anything else where next to no two pixels side by side are alike, takes about 4.7 seconds to save at 2048 × 2048, which would be over a minute at the largest size. Nearly all of that is the compressor trying up to 128 earlier places for every byte and finding few copies. Trying 32 would save that picture in about 1.7 seconds and make its file 2.6% larger; trying 8 would take about 0.7 seconds and 7% more. That trades size for time, and it stays at 128 for now. Flat pictures are not part of this: a blank canvas of the largest size saves in about 0.07 seconds, and one with shapes drawn all over it in about 0.55. No item is planned yet.
- **A fill of an area in very many short pieces takes up to half a second.** The bucket works along rows, so it is quick where the area is wide: the whole of a blank 4000 × 4000 canvas fills in about 0.013 seconds. Where the area is a great many pieces a pixel or two wide, each piece costs about as much as a long one. The worst found at 4000 × 4000 is a comb of teeth one pixel wide, at about 0.44 seconds: the fill goes down each tooth a row at a time. A canvas with 30% of its pixels black at random takes about 0.35 seconds, and a dot on every other pixel of every other row about 0.21. No item is planned yet.
- **A detailed picture of few colours saves larger than it needs to.** The writer picks each row's filter by the rule the PNG specification suggests, which suits flat drawings and photographs but not fine detail in few colours: ImageMagick's 640 × 480 logo saves as 67 KB, against 42 KB with no filtering. The file is still correct. Stage 5, "Row filters that never make a file larger".
- **A selection cannot be flipped or rotated.** It can be moved, deleted, copied, cut and pasted, and that is all. Stage 9, the flip and rotate items.
- **A click on the toolbox puts down a selection that hangs over the left edge.** Pushing a box part-way off the left edge of the canvas leaves the mouse over the toolbox, which starts 8 pixels from the canvas. A click there on a tool button chooses that tool, which puts the selection down, and the part that hung over is cropped off. Ctrl+Z brings the pixels back whole, to where they were lifted from. Paint puts a selection down the same way when a tool is chosen, so no item is planned; whether anything should change is not decided.
- **A selection can only be dropped with the mouse.** A click on the canvas outside the box, or choosing another tool, drops it. There is no key for that, and none to select the whole picture; a box dragged from corner to corner does that. Stage 9, "Dropping the selection, and selecting the whole picture, from the keyboard".
- **A copy larger than the canvas loses its overhang.** A copy can be larger than the canvas when the canvas was made smaller after copying. It is pasted whole and hangs over the right and bottom edges, and what hangs over is lost when it is put down. Paint makes the canvas larger instead. Stage 9, "A paste larger than the canvas".
- **A layer moves one place at a time.** Taking a layer from the top to the bottom of many layers is one click on the down button for each layer it passes, and one undo step for each. Only the layer drawn on can be moved. No item is planned.
- **The tools do nothing on a hidden layer, and nothing says why.** While the layer drawn on is hidden, a press on the canvas with any tool but the eyedropper is ignored, and so is Ctrl+V. That they do not draw there is settled. What is missing is a sign of it: the only one is the mark in the toolbox, white with a dashed frame. No item is planned.
- **Ctrl+Z and Ctrl+Y can change a hidden layer.** A step on a layer that has been hidden since is taken back or done again without anything being seen to change. No item is planned.
- **The dashed frame is hard to make out.** A mark is 28 by 6 pixels, and the dashes are two pixels long. It reads at a glance only next to a mark that is not dashed. No item is planned; it belongs with the size of the marks.
- **Only the layer drawn on can be deleted.** To delete another layer, its mark has to be clicked first. No item is planned.
- **Drawing on a lower layer can show nothing.** Where the layers above are opaque, what is drawn under them is covered, the preview of a shape included, and nothing but the white mark in the toolbox says why. Hiding the layers above, with a right click on each one's mark, shows it. No item is planned.
- **The marks are small to click.** Each is 28 pixels wide and 6 high, with 2 pixels between them, and a click between two marks does nothing. No item is planned; making them taller is a change of two numbers.
- **The lowest layers cannot be chosen in a short window.** Marks that do not fit above the palette strip are left out, the lowest layers' first, and a layer without a mark cannot be clicked. The window as it starts has room for 15, now that four layer buttons are above them. In a window less than 482 pixels high there is no mark at all, and in one less than 374 high no layer button either, so layers can then be neither chosen nor added. Stage 10, "Reaching the marks that do not fit in the toolbox".
- **The toolbox column is nearly full.** From the top it holds seven tools, the place of the two style buttons, four layer buttons and the layer marks. Every tool still to come, the brush and the eraser of stage 4 among them, pushes the layer buttons and the marks down by a button, which leaves room for fewer marks: 7 with those two, in the window as it starts. No item is planned; a second column, or the layers in a strip of their own, would settle it.
- **The eyedropper can pick up a colour that is on no layer.** It takes what is seen. Where a half see-through pixel lies over another layer, that is a mix of the two, and drawing with it puts a colour on the layer that neither had. With opaque colours, which is all the palette and the tools make, it is the colour of the topmost layer that has something there. No item is planned.
- **The bucket fills a whole empty layer.** A fill takes its area from the layer it is on. On a layer added over a picture, a click inside a shape of the picture under it does not stop at that shape: the layer is see-through all over, so all of it is filled and the picture is covered. Ctrl+Z takes it back. Stage 10, "A fill that goes by what is seen".
- **Copy takes one layer.** Ctrl+C and Ctrl+X take the selected box from the layer the tools draw on only, not the picture as it is seen there. No item is planned; whether there should be a copy of what is seen is not decided.
- **Nothing limits how many layers there are.** Every layer holds a colour for each pixel of the canvas, used or not: 1.2 MB at 640 × 480, and 256 MB at the largest size, where a handful of layers would use up the memory of most machines. A resize that crops also keeps what it cropped off every layer for undo, and a deleted layer is kept whole for as long as its undo step is; those two are within the limit on undo steps, and the layers of the picture itself are not. Stage 10, "A limit on how many layers there can be".
- **Nothing tells the layers apart but their order.** The marks in the toolbox show how many layers there are and which one is drawn on. They do not show what is on a layer. No item is planned.
- **The layer buttons have no keys.** A layer is added, deleted and moved with the mouse only. It belongs with the other keys that are not settled: stage 4, "Keyboard shortcuts for the tools".
- **A large selection takes its memory three times.** The canvas, a floating selection and the copy kept for pasting each hold their own pixels: for the whole of the largest canvas, 256 MB each. Nothing limits this yet: the limit on undo steps does not count the floating selection or the copy.
- **Ctrl+Y does not bring back a pasted block that Ctrl+Z threw away.** While a pasted block floats it has changed nothing and is not a step, so Ctrl+Z throws it away and there is nothing for Ctrl+Y to bring back. Ctrl+V pastes the copy again, in the canvas's top-left corner, not where the block had been dragged to. No item is planned.
- **Old undo steps are forgotten without a sign.** The steps kept for undo and redo take at most 256 MB together, and when a new step takes them over that, the oldest are forgotten until the rest fit: Ctrl+Z then stops sooner than it would have, and nothing in the window says so. The number is fixed in the code, whatever the size of the picture or the memory of the machine. In a 640 × 480 picture it is room for about 220 changes of the whole of a busy canvas, or about 190 thousand pencil strokes 300 pixels long. At the largest canvas size one change of the whole of a busy picture, or one deleted layer, takes as much as the limit by itself, and is then the only step kept. What a step takes: each keeps one colour for every pixel it changed or cropped off, except that a fill, a filled shape, a delete and the hole of a move keep a stretch of a row that was all one colour as that one colour. That is small for a pencil stroke or an outline, and for any of those four over flat colour: under a hundred kilobytes for the whole of a blank canvas of the largest size. Over a busy picture, such as a photograph, they still keep about as much as their part of the canvas takes, as do the landing of a move or of a paste and a shrink for the part it crops off: 1.2 MB for a filled rectangle over the whole of a busy 640 × 480 canvas, 256 MB over the whole of the largest one. A deleted layer counts with all its pixels for as long as its step is kept. No item is planned.
- **Ctrl+Shift+Z undoes instead of redoing.** It is the other usual key for redo, beside Ctrl+Y. Whether Shift is held is not passed on yet, so it arrives as Ctrl+Z and takes back another step. Stage 2, "Our own input events: wheel, the other keys, and whether Shift is held".
- **A save that fails part-way spoils the file that was there.** The new file is written straight over the old one, so if the disk fills up half-way, a cut-off file is left in its place. Now that Ctrl+S saves, that file is the one the picture was opened from, which may be the only copy. The save reports the failure, and the picture is still in the program. Stage 5, "A save that fails leaves the file that was there as it was".

## Decisions needed before a stage can start

These are the open questions from `DESIGN.md`, placed at the stage that needs the answer.

- Stage 3: how undo stores its steps (for now a step is stored as the pixels it changed, in runs along a row, with the colour each had before, or one colour for a run that was all one colour and was set to one colour, or for a resize as the two sizes, the fill colour and the cropped pixels; this is provisional. The limit is settled: 256 MB of memory for the steps kept, the oldest forgotten first, and no limit on their number)
- Stage 4: the keyboard shortcuts (Delete, Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+Z and Ctrl+Y are settled; the keys for the tools are not)
- Stage 4: how a shape is abandoned mid-drag: the other mouse button, as in Paint, or Escape, which needs key events
- Stage 5: what happens when the window is closed with unsaved changes, given there are no dialogs
- Stage 5: where a save that failed is reported, given there are no dialogs (for now the reason is printed where the program was started from)
- Stage 5: how a failed save is kept from spoiling the old file: writing the new one beside it and swapping them at the end is the usual way
- Stage 5: whether a save puts a floating selection down or writes it in and leaves it floating (for now it writes it in and leaves it floating)
- Stage 5: what Ctrl+S does when the program was started without a file name (for now nothing is saved, and it says so)
- Stage 9: whether a paste larger than the canvas makes the canvas grow, as in Paint, or is cropped, as now
- Stage 9: which keys drop the selection and select the whole picture: Escape and Ctrl+A are the usual ones
- Stage 10: whether the bucket should go by what is seen, by its own layer as now, or offer both
- Stage 10: whether layers should survive a save, which PNG cannot do: the plan so far is one combined picture in the file

## Later, not scheduled

- See-through paste, like Paint's "transparent selection" toggle
- Text tool (out for now; needs a built-in bitmap font)
