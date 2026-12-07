# Changelog

## 2026-12-07: first round of bug fixing

Later the same day as undo and redo below. No new features from here on: four things were reported from using the program, and each was reproduced, or tried, before any code was touched. One was a bug and is fixed: after the Delete key, Ctrl+Z did nothing at all. Two were not faults in the program, and one could not be reproduced and waits for the file it was seen with.

### Fixed

- **Ctrl+Z after Delete.** Deleting the selection with the Delete key made the program forget every undo step, so neither the delete nor the strokes drawn before it could be taken back. A delete is now an undo step like the others: Ctrl+Z brings back what was wiped from the selected box, pressed again it goes on to the steps from before the delete, and Ctrl+Y deletes again.
- **Delete on moved pixels.** When the selection had been moved and still floated, the Delete key threw its pixels away for good. Ctrl+Z now puts them back where they were lifted from and closes the hole, as it does for a move.

### Decided

- A delete is one step: for a box that was not moved, the pixels the fill changed; for moved pixels that were thrown away, the hole they left. The move that came before the Delete key is not a step of its own, so one Ctrl+Z takes back both.
- Taking back a delete does not mark the box again, as taking back a move does not.
- A delete that changes no pixel, such as a white box wiped to white, is not a step and keeps the redo steps. One that changes any discards them, as drawing does.
- Throwing away a pasted block with the Delete key is not a step: the block was never on the canvas. The paste before it has already forgotten the steps.
- Redoing a delete of moved pixels makes the hole again in the colour it had, whatever the secondary colour is by then.
- Ctrl+X and Ctrl+V are left as they were. They still forget the steps, and come next.

### Looked into, nothing to fix

- **An ellipse dragged from bottom-right to top-left looked a pixel off against the same box dragged the other way.** Not reproduced. With the same two corner pixels the ellipse is identical whichever corner the drag starts from: in the real window for six boxes, outline and filled, and again for six drawn with hand-like drags and Ctrl+Z between; and through the app's events for every box from 1 × 1 to 24 × 24 from all four corners, and for 700 more with the preview compared as well. The shape tool keeps only the two corners, and the ellipse sorts them before it chooses a pixel. Two drags by hand rarely end on the same pixel: one column's difference at a corner moves 120 of the 464 outline pixels of a 200 × 120 ellipse.
- **A selection dragged half off the left edge, let go and dragged back had lost the half that was outside.** Not reproduced when the second drag starts on the part of the box that still shows: the box came back whole in the real window, wherever the button was let go, and in 4000 random versions through the app's events. What happened was a click on the toolbox, where the mouse ends up after such a drag: it chooses a tool, which puts the selection down, and the overhang is cropped off. Ctrl+Z brings the pixels back whole.

### Reported, not reproduced yet

- **A PNG icon with a transparent background opened with the see-through parts solid black.** Every see-through file that could be made here opens with those parts shown over the checkerboard: seven icon-like files in the real window, as RGBA, palette and greyscale with alpha, and 720 files in those formats whose pixels were compared with what ImageMagick reads. Black on screen means the canvas holds opaque black, which a file with no alpha and a black background would give. The icon itself is needed to say more. Note that see-through parts are shown over a checkerboard, as `DESIGN.md` says, not as white, which is what Paint shows.

### Changed

- `SelectTool::wipe` can hand back the delete as a step, as `drop` does for a move. Ctrl+X calls it without one.
- **Tests.** The `undo` test program has five new cases for the delete and keeps the two that say a cut forgets the steps; `delete` has one for the step a wipe records. One new smoke check, `undo_delete`, presses Delete, Ctrl+Z and Ctrl+Y in the real window, over a box that was not moved and one that was. All forty-seven run with `ctest --test-dir build`.
- `README.md`: a delete is named among the things Ctrl+Z takes back, and what cannot be undone is a cut or a paste.
- `FEATURES.md`: "Every selection action is undoable" in stage 9 is split in three: a move as one undo step and a delete as one undo step, both ticked, and "A cut and a paste are undo steps", unticked. The summary at the top, the undo item of stage 3 and the entries in "Found while building" about what cannot be undone now say a cut and a paste. Two new entries there, for the gaps below.

### Found, not done yet

All three are also in `FEATURES.md`.

- Undo and redo still stop at the last cut or paste of the selection.
- The same box cannot be dragged out twice by hand, because nothing shows which canvas pixel the mouse is on. Zoom and the pixel grid of stage 6 are what would help.
- A click on the toolbox puts down a selection that hangs over the left edge, and crops it. Paint does the same when a tool is chosen, so nothing is planned; Ctrl+Z recovers the pixels.

## 2026-12-07: undo and redo

Later the same day as the selection below. Ctrl+Z takes back the last thing done: a pencil stroke, a line, a rectangle, an ellipse, a resize of the canvas or a move of the selection. Pressed again, it goes back through the ones before, in turn. Ctrl+Y brings back what Ctrl+Z took back. A canvas shrunk by accident no longer loses what was cropped off, and a moved selection can be put back where it was. A delete, a cut and a paste are not undo steps yet.

### Added

- **Ctrl+Z.** Takes back the last step: every pixel it changed gets back the colour it had before, alpha included. Pressed again, it takes back the step before that, and so on, the latest first.
- **Ctrl+Y.** Brings back the step undone last, exactly as it was. Pressed again, it brings back the one undone before that, so the steps return in the order they were made. Undo and redo can go back and forth any number of times.
- **One stroke, one step.** A pencil stroke is everything drawn between the button going down and coming up, however far the mouse went. A click is a stroke of one pixel. A stroke with either button is a step.
- **One shape, one step.** A line, a rectangle or an ellipse, outline or filled, becomes a step when the button comes up and it is drawn. Strokes and shapes are taken back in the order they were drawn, whichever tool is chosen when Ctrl+Z is pressed.
- **One resize, one step.** A resize by the corner handle remembers the old size and the pixels it cropped off. Ctrl+Z gives the canvas its old size back with those pixels in place; Ctrl+Y resizes it again, with new area in the colour it was first given. Strokes and shapes from before a resize can be undone once the resize has been.
- **One move, one step.** A move of the selection runs from the first drag, which lifts its pixels, to the moment they are put down, however many drags come between. Ctrl+Z after that puts the pixels back where they were lifted from and gives the hole and the place they landed on what they had before, anything that hung over the canvas's edge included. Ctrl+Y makes the hole and puts them down again.
- **Ctrl+Z while the selection floats.** Before the moved pixels are put down, Ctrl+Z takes the move back just the same and drops the selection. Ctrl+Y then brings the move back with the pixels put down where they were floating.
- **History.** `src/core/history.h` has the step, which is either the pixels a change set with what each was before, or a change of canvas size, and the lists of steps that can be undone and redone. The pencil records its stroke as it draws and hands it over when the button comes up; the shape tool hands over what it drew, and the select tool what a move changed when it puts the pixels down.
- **Key events.** Y and Z are passed on along with Delete, C, V and X.
- **Tests.** Two new test programs, `history` and `undo`, and five new smoke checks, which press the real keys in the real window: `undo` over two crossing strokes, `redo` over the same two, `undo_shape` over a filled rectangle drawn on a stroke, `undo_resize` over a canvas cropped through a stroke, and `undo_move` over a moved block, floating and put down. The `move` test program has new cases for the step a move records. All forty-six run with `ctest --test-dir build`.
- **Screenshots.** `undo-two-strokes` and `undo-last-stroke-taken-back`: a black and a blue stroke that cross, then the black one alone and whole after one Ctrl+Z. `undo-shape-over-strokes` and `undo-shape-taken-back`: a filled blue ellipse over two strokes, then the strokes whole again. `undo-resize-cropped` and `undo-resize-brought-back`: a canvas cropped to 300 × 200, then at its old size with all that was on it. `undo-move-floating` and `undo-move-put-back`: a moved box floating beside its yellow hole, then back where it was. Ctrl+Y gives back the first picture of each pair, the last with the box put down.

### Decided

- Undo is Ctrl+Z and redo is Ctrl+Y. Z and Y without Ctrl do nothing, so they are free for other uses.
- While a mouse button is held on the canvas or on the resize handle, Ctrl+Z and Ctrl+Y wait, as the other keys do. A stroke cannot be undone half-way through, nor a shape, a resize or a selection while it is dragged.
- A stroke or a shape that changes no pixel, such as white drawn on white, is not a step. Every Ctrl+Z that does anything changes the picture.
- Drawing a new stroke or shape after an undo discards the redo steps, as `DESIGN.md` says, and so does a resize. One that changes no pixel is not a step and discards nothing.
- A drag of the resize handle that ends at the size the canvas has is not a step.
- Undoing or redoing a resize drops the selection, as resizing by the handle does. Undoing or redoing a stroke or a shape keeps a box that is marked.
- A resize puts a moved or pasted selection down before it crops, as before. For a moved one that makes two steps, the move and then the resize.
- A move becomes a step when its pixels are put down, by whatever puts them down: a click outside the box, a new box, another tool, the eyedropper, a resize. Marking a box, and taking hold of one without dragging, are not steps.
- While moved pixels float, Ctrl+Z takes back their move and nothing more, and Ctrl+Y does nothing: the move in progress comes after anything that was undone. Putting the pixels down discards the redo steps, as drawing does.
- Taking back a move while its pixels float drops the selection. The box is not marked again where it was.
- A selection put down exactly where it was lifted from has changed nothing and is not a step. Ctrl+Z while it floats there drops it and goes no further back.
- A redone move is put down. It does not float again.
- The two colours, the tool and the shape style are not part of what is undone or redone. A redone stroke comes back in the colour it was drawn in, whatever the colours are now.
- With nothing to take back, Ctrl+Z does nothing; with nothing undone, Ctrl+Y does nothing.
- Anything else that changes the picture makes the program forget the steps before it, undone ones included: Delete, Ctrl+X and Ctrl+V. None of these is an undo step yet, and taking back or bringing back a step from before one would put old pixels over what it did. Ctrl+Z and Ctrl+Y then do nothing until something new is drawn, moved or resized. As each of these becomes a step of its own, it stops forgetting.
- Delete or Ctrl+X on moved pixels that still float throws them away and leaves the hole, as before. That is a delete, not a move, so it forgets the steps too.
- A pasted block is not a step, floating or put down, moved or not: Ctrl+Z does not take it away.
- What changes no pixel keeps the steps: picking a colour, the eyedropper, choosing a tool or a style, marking a box and Ctrl+C.
- Ctrl+V forgets the steps although the pasted block only floats over the canvas. Pasting will be a step of its own, and Ctrl+Z should not reach past it to what is underneath.
- The hole of a moved selection keeps the colour it was given when the pixels were lifted, through undo and redo, whatever the secondary colour is by then.

### Provisional, easy to change

- A step is stored as the pixels it changed, in runs along a row: where each run starts, how long it is, and one colour for each of its pixels. That colour is what the pixel was before; undoing the step trades it for the one on the canvas, so an undone step holds what it drew, and takes no more room. A lone pixel takes ten bytes and a pixel in a long run about four, so a pencil stroke is small and a filled shape takes about what its part of the canvas does: 1.2 MB for a filled rectangle over the whole 640 × 480 canvas, 256 MB over the whole of the largest one. A move is stored the same way, as the pixels of the hole and of the landing: up to twice the box, 512 MB for the whole of the largest canvas moved aside. A resize is stored as the old size, the new one, the colour new area was filled with and the cropped pixels, four bytes each: shrinking the largest canvas to nothing keeps 256 MB. How steps are stored is still an open question in `DESIGN.md`.
- Nothing limits the number of steps or the memory they take. That question is open too. Filled shapes and shrinks make it matter: a hundred filled shapes that each cover a 640 × 480 canvas keep 120 MB.

### Changed

- The pencil and the shape tool set their pixels through the step they record, which leaves alone the pixels that already have the colour drawn.
- Moving a selection no longer loses what it covers when it is put down, what was in the hole, or what hangs over the edge: the move's undo step keeps them.
- A resize no longer loses the pixels it crops off: they are kept in its undo step.
- `FEATURES.md`: all four items of stage 3 are ticked, and so is "Resize is one undo step" in stage 7; the key events item of stage 2 names Y and Z; "A drawn shape cannot be taken back" and "Shrinking the canvas loses pixels for good" are gone from "Found while building", the entries there about the selection now say that a delete, a cut and a paste are what is not a step yet; "Every selection action is undoable" in stage 9 says a move is and stays unticked; and there are three new entries for the gaps below.

### Found, not done yet

All three are also in `FEATURES.md`.

- Undo and redo stop at the last delete, cut or paste of the selection. Those still cannot be taken back, and neither can anything done before them.
- Nothing limits how many steps are kept.
- Ctrl+Shift+Z, the other usual key for redo, undoes instead. Whether Shift is held is not passed on yet, so it arrives as Ctrl+Z.

## 2026-12-07: selection

Later the same day as the PNG files below. The toolbox has a sixth tool, select. It marks out a box with a dashed outline, and the box can be moved, deleted, copied, cut and pasted. These are the first things in the program done from the keyboard.

### Added

- **Select tool.** Press on the canvas, drag, and let go: the box between the two pixels, both included, is the selection. It can be dragged in any direction from the first corner, and the picture is not touched.
- **Dashed outline.** The selection is marked on its outermost pixels with dashes four pixels long, black and white in turn, so that it shows on any picture: the black ones on white, the white ones on black. It follows the mouse while the button is held, without leaving a trail, and stays after the button comes up.
- **Moving.** A drag that starts inside the box moves it: the box and its pixels follow the mouse and are shown over the rest of the picture. The place they came from is filled with the secondary colour; with the transparent swatch as secondary colour that hole is see-through.
- **Floating.** A moved selection stays loose until it is dropped. It can be moved again and again: there is only ever the one hole, and what it passes over is not disturbed. When it is dropped, its pixels land where they are and replace what is underneath, see-through pixels included. Nothing is blended.
- **Delete.** The Delete key fills the selected box with the secondary colour and drops the selection. With a floating selection it throws the floating pixels away and leaves the canvas as it is.
- **Copy, cut and paste.** Ctrl+C keeps a copy of the selected box's pixels and changes nothing else. Ctrl+X does the same and then deletes, exactly as the Delete key would. Ctrl+V pastes the copy as a floating selection with its top-left pixel on the canvas's top-left pixel, and chooses the select tool. A pasted selection leaves no hole when it is moved. The copy is kept until the next copy or cut, so it can be pasted any number of times.
- **Key events.** `src/ui/event.h` has a key-down event that carries the key and whether Ctrl is held. The SDL file passes on Delete, C, V and X, and no other key.
- **Toolbox.** One more button, below the ellipse, with a dashed box as its icon. The select tool has no style buttons.
- **Tests.** Four new test programs, `select`, `move`, `delete` and `clipboard`, and five new smoke checks, `select`, `move`, `delete`, `paste` and `cut`, which drag on the real window and press the real keys. One `clipboard` case compares Ctrl+X with Ctrl+C and Delete pixel for pixel. All thirty-nine run with `ctest --test-dir build`.
- **Screenshots.** Eight new ones: `select-dragging`, `select-outline` and `select-outline-zoom`, where the outline passes from white onto black; `move-dragging` and `move-put-down`, and `delete-wiped`, with yellow as the secondary colour; `paste-floating` and `paste-put-down`.

### Decided

Marking a box:

- A selection starts only on the canvas, like a stroke or a shape. While it is dragged out it never reaches outside: when the mouse leaves the canvas, the far corner stops at the canvas edge.
- Both the pixel pressed on and the pixel under the mouse are in the box, as with the rectangle tool, so the same drag with either tool marks the same box.
- A press outside the box drops the selection at once and starts a new box. A click without a drag selects nothing, so a click outside the box is the way to drop it while staying with the select tool. It follows that a single pixel cannot be selected; a box one pixel wide or high can.
- Either mouse button selects and moves, and there is no difference between them. As with the other tools, the button that started the drag owns it until it comes up.
- The outline is drawn over the picture, on the selected pixels at the edge of the box, not around them: the box shown is exactly the pixels selected. The dashes are twice as long as the dots of the outline shown while the canvas is resized, so the two can be told apart. They do not crawl.

Moving and dropping:

- A press inside the box, its edge pixels included, takes hold of it. The pixels are lifted when the mouse first moves to another pixel, so a click inside the box changes nothing at all.
- The hole takes the secondary colour as it is when the selection is first moved. Changing the colour afterwards changes neither the hole nor the floating pixels.
- While it floats, a selection's pixels are not on the canvas: the canvas has the hole and whatever is under the box.
- A selection is dropped by a click outside the box, by choosing another tool, the eyedropper included, and by resizing the canvas, which puts floating pixels down first and then crops or grows. Clicking the select button again, or picking a colour, keeps it.
- A floating box may hang over the edge of the canvas. The pixel it is held by stops at the canvas edge, so some of the box is always on the canvas and can be taken hold of again. What hangs over is kept while the selection floats, is not shown, and is lost when it is put down.

Keys:

- Delete on a floating selection does not wipe the place it floats over. Its pixels are what is selected, and the canvas under them was never part of the selection.
- The fill for Delete and Ctrl+X is the secondary colour when the key goes down, not when the box was marked.
- The copy lives inside the program, as `DESIGN.md` says: it is not put on the system clipboard, and nothing copied in another program can be pasted. The copy of a floating selection is of the pixels that float, overhang included, not of the canvas under them.
- Pasting drops the selection there was first: a floating one lands where it is, and the box that was copied from simply loses its outline. Pasting twice without moving puts the first copy down in the corner and floats the second over it.
- Pasting chooses the select tool, whichever tool was in use, since a selection only lasts while that tool is chosen.
- With nothing selected, Delete, Ctrl+C and Ctrl+X do nothing, and the earlier copy is kept. With nothing copied, Ctrl+V does nothing. C, V and X without Ctrl do nothing, so they are free for other uses; Delete works with or without Ctrl. Backspace does not delete.
- While a mouse button is held on the canvas or on the resize handle, the keys wait, as the other mouse buttons do.
- A key held down counts once: the repeats the keyboard sends are not passed on. Holding Ctrl+V would otherwise paste over and over.
- A copy larger than the canvas, which can happen when the canvas is made smaller after copying, is pasted whole and hangs over the right and bottom edges.

### Changed

- The rectangle and ellipse style buttons are one place lower, below the new button.
- The walk around a rectangle's outermost pixels is now one routine in `src/ui/pixels.h`, shared by the resize outline and the selection outline. It takes the area to stay inside, since a floating box can reach past the canvas.
- `FEATURES.md`: in stage 9 the select tool, the move, copy and paste, and "replace what is underneath" are ticked, with a new ticked item for the Delete key; the key events item of stage 2 is split, with key down for Delete, C, V and X ticked. The select tool's outline is now called dashed where it was called dotted. The gaps below have unticked items and entries under "Found while building".

### Found, not done yet

All but the last two are also in `FEATURES.md`.

- Nothing done with a selection can be taken back, because there is no undo yet: what a moved or pasted selection covers when it is put down, what was in the hole, what Delete or Ctrl+X wipes, and any part left hanging over the edge are gone.
- A move cannot be abandoned mid-drag, as a shape cannot.
- A selection cannot be flipped or rotated yet.
- There is no key to drop the selection or to select the whole picture.
- A copy larger than the canvas loses what hangs over when it is put down. Paint makes the canvas larger instead; which it should be is not decided.
- Saving will have to take a floating selection into account, by putting it down first or by writing its pixels over the canvas's. Nothing saves from the window yet, so nothing goes wrong today.
- When the canvas can be scrolled, its top-left corner may be out of sight. The paste should then go to the top-left corner of what is on screen.
- The canvas, a floating selection and the copy kept for pasting each hold their own pixels: for the whole of the largest canvas, 256 MB each.
- Shift and the other keys are still not passed on, so everything else in `FEATURES.md` that needs key events still waits.
- The outline does not crawl, as the "marching ants" of other paint programs do. The window is repainted only when something changes, and nothing in the program runs on a timer.
- All the earlier screenshots show five tool buttons or fewer.

## 2026-12-07: PNG files

Later the same day as the shape tools below. The program can now read and write PNG files, with the compression, the decompression and both checksums written by hand: no image library and no zlib. `minipaint picture.png` starts with that picture on the canvas. Saving is only half there: the writer is built and tested, but no key or button calls it yet, so a picture cannot be saved from the window.

### Added

- **PNG writer.** `src/core/png` turns a canvas into the bytes of a PNG file, `encode_png`, and writes them to a file, `save_png`. Every pixel is written exactly as it is on the canvas, alpha included. Before compression each row is put through all five PNG row filters, and the one that leaves the smallest numbers is kept.
- **Compressor.** `src/core/deflate` makes the zlib stream that holds a PNG's pixels. It looks back up to 32,768 bytes for repeats, and writes each block in whichever of the three deflate block types comes out smallest: Huffman codes made for that block, the fixed codes, or the bytes as they are. It takes its input a piece at a time and its memory use is fixed, so saving the largest canvas needs little more memory than the canvas itself.
- **Checksums.** `src/core/checksum` has CRC-32, which closes every PNG chunk, and Adler-32, which closes the compressed data.
- **PNG reader.** `src/core/png` has `decode_png`, which turns the bytes of a file into a picture, and `load_png`, which reads the file. The canvas takes the file's size and pixels. When a file is refused, the canvas is left exactly as it was and the reason comes back as text.
- **The kinds of file it reads.** All five kinds of PNG at 8 bits or fewer, not interlaced, from whichever program wrote them:
  - red, green and blue at 8 bits, with alpha, which is what we write, and without, which is what most photographs are;
  - palette pictures at 1, 2, 4 or 8 bits a pixel, with the alphas of the palette's colours if the file gives them;
  - greyscale at 1, 2, 4 or 8 bits, and at 8 bits with alpha. A shade becomes a colour whose red, green and blue are alike: the 2-bit shades are 0, 85, 170 and 255.

  All twenty-one pictures in `screenshots/` open, seventeen of them palette files and four greyscale, each with exactly the pixels ImageMagick's `convert` finds in it. 16-bit files and interlaced files are refused with a message that names the kind.
- **Decompressor.** `src/core/inflate` reads a zlib stream from any compressor: all three deflate block types, and the Adler-32 at the end. It takes the stream in the pieces a PNG file holds it in and hands the bytes on a batch at a time, so its memory use is fixed.
- **File checks.** The signature, the CRC of every chunk, the header's values, the order of the chunks, the palette, the compressed data and its checksum, the filter of every row, and the amount of pixel data against the picture's size. A file that fails any of them is refused as damaged or cut off, with which.
- **Transparency on load.** Pixels with no alpha at all become one value, transparent black, whatever colour the file gave them, as `DESIGN.md` asks. Any other alpha keeps its colour exactly.
- **Opening the file named on the command line.** `minipaint picture.png` starts with that picture: the canvas takes its size and pixels, see-through parts show over the checkerboard, and it can be drawn on like any other.
- **A file that cannot be opened stops the program.** It prints the reader's reason, for example "minipaint: cannot open notes.png: not a PNG file", and quits with status 1 before any window opens. It does not start on a blank canvas.
- **Tests.** Six new test programs and three new smoke checks. All thirty tests run with `ctest --test-dir build`.
  - `checksum` compares both checksums with published values and with slow versions written straight from their definitions.
  - `deflate` checks short inputs against bit patterns worked out by hand from the format's specification, bytes that do not compress being stored as they are, how much repetitive input shrinks, and that cutting the input into pieces changes nothing.
  - `inflate` decompresses streams put together bit by bit from the specification, streams made by zlib, and what our own compressor writes for inputs of every length from 0 to 600 bytes and of every sort up to a megabyte. It cuts three short streams off at every length and changes every bit of them in turn: each is refused, or still gives the right bytes. Streams that break the format in eighteen particular ways are refused, and so are 30,000 streams of garbage.
  - `png` checks the written file's structure and the CRC of every chunk, a one-pixel picture byte for byte, which filters simple pictures get, and writing to disk, including a file that cannot be written.
  - `png_read` reads back what the writer writes, and files of each kind put together by hand: rows of every depth worked out by hand, every size from 1 × 1 to 12 × 12 or every width from 1 to 20, the longest sides, two rows worked out with each of the five filters for each size of pixel, palettes of one colour and of 256, alphas, pixel data cut into two chunks at every place, chunks that have to be skipped, and an animated file. It checks that a file of each kind cut off at any length, or with any one bit changed, is refused; that 16-bit and interlaced files are refused by name; and that headers that make no sense, pictures too large, chunks out of place, each thing that can be wrong with a palette and wrong pixel data are each refused for the right reason.
  - `png_convert` saves 100 pictures and has ImageMagick's `convert` read each one back: it must open the file without complaint, report 8-bit RGBA of the right size, and give back exactly the canvas's pixels; our own reader must give them back too. The other way, it reads 85 files written by `convert` and must find in each what `convert` itself finds: 19 with alpha, 14 without, 23 palette files and 29 greyscale, at every depth up to 8 bits, at several of zlib's compression settings, with and without filtered rows, and the kinds `convert` picks when left to choose. Nine more files from `convert`, 16-bit, interlaced or with one colour marked as transparent, must be refused by name.
  - The smoke check `open` starts the program with a 300 × 200 picture that has opaque, see-through and half see-through parts, looks at the window for each of them and for where the canvas ends, and draws a line across the picture. `open_new` starts it with the name of a file that does not exist. `open_refused` starts it, with no screen to open a window on, with a text file, an empty file, a cut-off PNG, a 16-bit PNG and two file names, and expects each exact message and exit status.

### Decided

Writing:

- The one format is red, green, blue and alpha at 8 bits each, not interlaced, with only the three chunks a PNG must have: header, pixels, end. The pixels go into a single chunk, however large the canvas. Nothing is written about gamma or colour profiles, in line with "pixels are shown as stored".
- Fully transparent pixels are written with whatever colour they have on the canvas. `DESIGN.md` gives them all one value when a file is opened, not when it is saved.
- Saving writes the new file straight over the old one. When it fails, `save_png` returns false with the reason as text, for example "cannot write drawing.png: Permission denied".
- The compressor works about as hard as zlib does at its usual setting. Given the same filtered rows of nine sample pictures, its output was never larger than zlib's and up to 8% smaller.

Reading:

- A picture larger than the largest canvas, 8192 × 8192, is refused, not cropped.
- A refused file changes nothing: the picture is built to one side and takes the canvas's place only when the whole file has been read and checked.
- A wrong CRC refuses the file whichever chunk it is in, also one that would have been skipped.
- Chunks the reader has no use for are skipped: gamma, text, dates, the frames of an animation, and a palette that comes with a picture of another kind. A chunk it does not know and that is marked as one a reader must understand refuses the file.
- Three things are let through that a stricter reader would refuse, because the picture is all there: bytes after the end of the file's last chunk, pixel data beyond the last row, and bytes after the end of the compressed data. So is a palette with more colours than the depth can number, as `convert` reads it.
- The pixel chunks must be side by side, as the format says. A file with another chunk between them is refused.
- In a block with its own codes, a distance code that has one code of one bit, or none, is accepted, as zlib accepts it; some compressors write that. Any other code that leaves bit patterns unused is refused.
- A palette file is refused as damaged if it has no palette before its pixels, two palettes, a palette of no colours, of more than 256, or of a length that is not whole colours, or if a pixel has the number of a colour the palette does not have. `convert` reports an error for that last one too.
- A palette's alphas are refused as damaged if they come before the palette or after the pixels, come twice, or are more than the palette has colours. `convert` only warns about these and opens the picture with every colour opaque; here the file is refused, because what should be seen through is not known.
- An RGB or greyscale file without alpha may mark one colour as transparent, in a chunk of its own. Reading that is a separate item in stage 8, so such a file is refused by name for now: opened as it stands it would show that colour where it should show nothing.
- The message for the kinds still refused reads, for example, "the picture is 16-bit RGBA, and so far only pictures of 8 bits or fewer that are not interlaced can be opened".

The program:

- A refused file quits with the message; it does not start blank, because a save would then write over the file that could not be read. This settles two questions that were open: what happens, and where the reason is shown.
- A name with no file behind it yet starts on the blank white canvas, without a message, as stage 5 plans it: with no file dialogs, that is how a new picture will get its name. Nothing is written to that name yet.
- More than one file name is an error: "usage: minipaint [file.png]", status 2.
- The file is read before SDL is started, so a refused file needs no screen and no window flashes up.

### Changed

- `DESIGN.md`: the saved format spelled out; what happens to a file that cannot be opened and to a picture larger than the largest canvas; `checksum` added to the code layout.
- `FEATURES.md`: in stage 5 the checksums, the compressor, the PNG writer and the `convert` check are ticked. In stage 8 everything is ticked except 16-bit files, interlaced files, single-colour transparency and the `convert` check in every format, each with a note of how far it is. Three new unticked items in stage 5 and one new ticked item in stage 8 come from the gaps below, which are listed under "Found while building" with the decisions still needed.
- `README.md`: how to start the program with a picture, and that it cannot be saved yet.

### Measured

- A new 640 × 480 canvas saves as 2,241 bytes, and one with a few shapes on it as about 13,000.
- Saving a 640 × 480 picture takes 60 to 90 ms and reading one about 20 ms. The largest canvas, 8192 × 8192, takes about 20 seconds to save and 5 to read. These are with the build as `CMakeLists.txt` sets it up, which asks the compiler for no optimisation; with `-O2` they come to 15 to 25 ms, 7 ms, 5 seconds and 1.5 seconds.
- While a file is being read there are two canvases in memory, the old and the new. For the largest canvas that is twice 256 MB.

### Found, not done yet

All but the last three are also in `FEATURES.md`, under "Found while building" or as notes on unticked items.

- The picture cannot be saved from the window. Ctrl+S is the next item of stage 5 and needs the key events of stage 2; the file name from the command line is used only for opening so far.
- A save that fails part-way, on a full disk for example, leaves a cut-off file where the old one was. Writing the new file beside the old one and swapping them at the end would avoid that.
- With no dialogs there is nowhere yet to show the reason a save failed.
- 16-bit files and interlaced files of every kind are refused, and so is an RGB or greyscale file that marks one colour as transparent.
- An opened picture larger than 756 × 552 does not fit in the window, which stays 800 × 600. Making the window bigger shows more of it; scrolling is stage 6.
- The build is not optimised, which makes saving and opening about four times slower than they could be. Nothing else in the program is slow enough for this to have mattered before.
- The row filters are chosen by the rule the PNG specification suggests, which suits flat drawings and photographs. A picture with few colours and a lot of fine detail can come out up to 60% larger than it would with no filtering at all: ImageMagick's 640 × 480 logo saves as 67 KB, against 42 KB unfiltered. `convert` writes 73 KB for the same picture in the same format.
- A mistyped file name starts a blank canvas without a word, since a name with no file behind it is a new picture.
- The window's title does not show which file is open.
- `png_convert`, the only check against another program, is skipped on a machine without ImageMagick. The other test programs do not need it.

## 2026-12-07: shape tools

Later the same day as the first build below. The toolbox went from two tools to five: a straight line, a rectangle and an ellipse joined the pencil and the eyedropper. Each shows what it will draw while it is being dragged, and the rectangle and the ellipse can be an outline or filled. Nothing can be undone, saved or opened yet.

### Added

- **Line tool.** Press on the canvas, drag, and let go: a one-pixel straight line is drawn from where the button went down to where it came up.
- **Rectangle tool.** The same drag marks out a box, in any direction from the first corner, and the box's outline is drawn, one pixel wide, on its outermost pixels.
- **Ellipse tool.** The drag marks out a box in the same way and the ellipse that just fits it is drawn as a one-pixel outline. It touches the middle of all four sides of the box, has no gaps, and is the same in each of its four quarters. A square box gives a circle. The box itself is never shown.
- **Preview while dragging.** While the button is held the window shows the shape up to where the mouse is now, and it follows the mouse without leaving a trail. The preview is exactly what letting go will draw: the same pixels in the same colour, so a transparent shape shows the checkerboard. The canvas itself is not changed until the button comes up.
- **Filled rectangles and ellipses.** With the filled style chosen, the rectangle and ellipse tools draw the whole shape, edge and inside, in one colour. A filled ellipse has exactly the edge of the outline for the same box. With the outline style, what is inside the shape is left as it was.
- **Style buttons.** While the rectangle or the ellipse tool is selected, the toolbox shows two more buttons below the tool buttons, under a dividing line: outline and filled. A left click picks one, and the one in use has a white face, like the current tool. They are away while any other tool is selected, the borrowed eyedropper included.
- **Toolbox.** Three more buttons, below the eyedropper: line, rectangle and ellipse, each with its own icon.
- **Two colours.** With all three tools the left button draws in the primary colour and the right in the secondary, as with the pencil.
- **Tests.** Three new test programs, `line`, `rectangle` and `ellipse`, and more cases in `draw` and `toolbox`. Five new smoke checks, `line`, `rectangle`, `filled`, `ellipse` and `filled_ellipse`, each hold a drag on the real window, move it and let go; the `startup` check now also looks for the absence of style buttons. The `draw` tests check every box size from 1 × 1 to 64 × 64 for an ellipse outline that fits its box, is in one piece, matches left to right and top to bottom and cannot be leaked through, and for a filled ellipse that is that outline plus what it shuts in. All twenty-one run with `ctest --test-dir build`.
- **Screenshots.** Ten new ones, a pair for each step: the shape while the button is still held (`…-preview-dragging`) and the window after letting go (`…-drawn`), for `line`, `rectangle`, `filled` (rectangles), `ellipse` and `filled-ellipse`.

### Decided

- A shape starts only on the canvas, like a pencil stroke. It may reach outside, and is then cut off at the canvas edge.
- A shape belongs to the button that started it. Until that button comes up the other buttons do nothing, as with the pencil.
- A click without a drag leaves a single pixel. A rectangle one pixel high or wide is a straight line, and an ellipse in a box one or two pixels wide or high has no room for an inside, so all of the box is drawn.
- There are two styles, outline and filled, as `DESIGN.md` says. A filled shape is one colour throughout. Paint's third style, an outline in one colour filled with the other, is left out.
- The rectangle and the ellipse share one style setting. It starts as outline, and is kept when another tool is used in between.
- The style buttons are the same size as the tool buttons and stacked the same way. Like them, a style button that does not fit above the palette strip is left out, and the dividing line goes when neither fits.
- After one pick the eyedropper hands back to whichever tool was in use before it, the shape tools included.

### Changed

- The pencil's line code is now one routine that walks the pixels of a line, shared with the line tool and its preview.
- `FEATURES.md`: line, rectangle and ellipse are ticked, with "outline or filled" split into separate items, and two new unticked items in stage 4 for the gaps below.

### Found, not done yet

The first three are also in `FEATURES.md` under "Found while building", and the first two have new unticked items in stage 4.

- A shape cannot be abandoned mid-drag. Letting go always draws it. Paint abandons the shape when the other mouse button is pressed during the drag; here that press is ignored.
- There is no Shift to hold a line to level, upright or 45°, or a rectangle or ellipse to a square or circle. There are no key events yet.
- A drawn shape cannot be taken back, because there is no undo yet. A filled rectangle or ellipse can cover a large part of the picture this way.
- The style buttons picture rectangles even while the ellipse tool is selected, and the rectangle tool's own button shows an outline whichever style is in use.
- The style buttons sit right below the last tool button, so they will move down as tools are added.
- Most of the new screenshots were taken as each tool was built and show the toolbox as it was then: three tool buttons in the `line` pair, four in the `rectangle` and `filled` pairs, and no style buttons in the `ellipse` pair. The `filled` pair shows the style buttons one place higher than they are now. Only the `filled-ellipse` pair shows the toolbox as it is. The eyedropper and resize screenshots from the first build show two tool buttons.

## 2026-12-07: first build

Later the same day as the design below. minipaint went from printing its name to a window you can draw in: a blank white 640 × 480 canvas, a pencil with two colours, a palette, an eyedropper, and a canvas that can be resized by dragging its corner. Nothing can be undone, saved or opened yet.

### Added

- **Structure.** `src/core` (the picture), `src/ui` (the window's contents) and `src/sdl` (the only code that includes SDL). `core` and `ui` are built as libraries that are not given SDL.
- **Canvas.** Colour with red, green, blue and alpha. A pixel grid with get and set that are safe outside its edges, starting opaque white and limited to 8192 × 8192.
- **Window.** The app takes our own events (mouse down, move and up, window resized) and paints the whole window into its own pixel buffer, with the canvas blended over a checkerboard by its alpha. The SDL file opens a resizable window, passes events on and shows the buffer, repainting only when something changed.
- **Pencil.** Each mouse position is joined to the one before with a gap-free line, so a fast-moving mouse leaves a connected stroke. A stroke starts only on the canvas, is cut off at the canvas edge, and belongs to the button that started it.
- **Two colours.** The left button draws with the primary colour and the right with the secondary.
- **Palette.** A strip along the bottom of the window with one row of 17 swatches, the last one transparent. A left click on a swatch sets the primary colour, a right click the secondary. Two overlapping boxes at the left end show both, the primary in front.
- **Toolbox.** A column of icon-only buttons down the left edge, with a pencil and an eyedropper. The current tool's button has a white face.
- **Eyedropper.** A click on the canvas takes that pixel's colour, alpha included, as the primary colour, or as the secondary with the right button.
- **Canvas resizing.** A small handle just outside the canvas's bottom-right corner. Dragging it shows a dotted outline of the size to come, and the canvas is resized on release. New area is filled with the secondary colour and shrinking crops. The size stops at 1 × 1 and at 8192 × 8192.
- **Tests.** A home-made check macro and six test programs that need no screen: `canvas`, `draw`, `app`, `toolbox`, `resize` and `palette`. Seven smoke checks in `tests/smoke.sh` run the real program under `xvfb-run` and drive it with `xdotool`: `startup`, `pencil`, `palette`, `secondary`, `eyedropper`, `edge` and `resize`. All thirteen run with `ctest --test-dir build`.
- **Screenshots.** `screenshots/` has the window after each step, taken under `xvfb-run`. Five of them predate the toolbox and show the earlier layout: `blank-canvas`, `pencil-diagonal-drag` and its zoom, `palette-red-drag` and `secondary-blue-drag`.

### Decided

- A new canvas is 640 × 480.
- The palette colours stay for now: black, white, dark grey, light grey, dark red, red, olive, yellow, dark green, green, teal, cyan, navy, blue, purple, magenta, transparent.
- The primary colour starts as black and the secondary as white.
- After one pick the eyedropper hands back to the tool used before it.
- New canvas area is filled with the secondary colour, as `DESIGN.md` already said.

### Provisional, easy to change

- The window opens at 800 × 600.
- The toolbox is 36 pixels wide and the palette strip 40 pixels high, both light grey. The canvas's top-left pixel is at 44,8 on a mid-grey background.
- The checkerboard uses 8-pixel white and light-grey squares.
- The two tool icons are 16 × 16 pixels, drawn by hand in `src/ui/toolbox.cpp`. The resize handle is 8 pixels square.

### Found, not done yet

These are also listed in `FEATURES.md` under "Found while building".

- The canvas can only be resized from its corner. The right-edge and bottom-edge grips are missing.
- There is no scrolling. When the canvas is bigger than the window, the part that does not fit and the corner handle are out of reach until the window is made bigger.
- There is no undo, so pixels cropped off by shrinking the canvas are lost.
- The toolbox is the only way to switch tools. Keyboard shortcuts are still undecided, and there are no key or wheel events yet.

### Removed

- `src/main.cpp`, which only printed the program's name. The program now starts in `src/sdl/main.cpp`.

## 2026-12-07: design

Design day. No program code changed; minipaint still only prints its name.

### Added

- `DESIGN.md`: what minipaint keeps and leaves out compared to MS Paint, and why. Covers the tool set, canvas resizing by dragging (up to 8192 × 8192), a canvas with transparency where tools replace pixels and never blend, opening any PNG and saving one format, the `core` / `ui` / `sdl` code layout, painting the whole window into our own buffer, and testing without a screen.
- `FEATURES.md`: checklist of everything planned, in nine stages in build order, plus the decisions still needed before certain stages can start. No boxes are ticked.
- `CHANGELOG.md`: this file.

### Decided to leave out

- Text tool (for now), menu bar and file dialogs, image formats other than PNG, system clipboard for images, free-form select, stretch/skew, curve, polygon, rounded rectangle, airbrush, printing.
- In PNG files: animation frames, colour profiles and gamma, and 16-bit depth (reduced to 8 on load).

### Still open

- Default size of a new canvas, how undo stores its steps, the palette colours and keyboard shortcuts, and what happens when closing with unsaved changes.
