# Changelog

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
