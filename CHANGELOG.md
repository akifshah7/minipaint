# Changelog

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
