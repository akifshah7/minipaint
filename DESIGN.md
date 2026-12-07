# minipaint design

Decisions made before any code was written. `FEATURES.md` shows which parts are built.

minipaint is a small pixel paint program in the spirit of MS Paint. It keeps the part of Paint that is about pushing hard-edged pixels on one bitmap, and leaves out what needs text, native dialogs or a second file format.

Three facts about the machine drive many of the choices (see `LIBRARIES.md`): SDL2 is the only window toolkit, there is no font library, and the PNG code is written by hand, compression included.

## What is in

- **One flat bitmap.** No layers and no anti-aliasing. Every tool sets whole pixels, which keeps fill and every other tool exact and checkable pixel by pixel.
- **Drawing tools:** pencil, brush in a few sizes, eraser, line, rectangle, ellipse (outline or filled), flood fill, eyedropper. All follow the same press / drag / release model. After one pick the eyedropper hands back to the tool used before it.
- **Two colours.** The left mouse button draws with the primary colour, the right with the secondary.
- **A fixed palette strip**, including a transparent swatch. Together with the eyedropper it replaces a colour editing dialog. For now it holds 16 classic colours plus transparent. A left click on a swatch sets the primary colour, a right click the secondary; they start as black and white.
- **Integer zoom**, with a pixel grid at high zoom.
- **Undo and redo**, many levels.
- **Rectangular selection** with move, copy and paste inside the program, plus flip and 90° rotate. Built second, after the drawing tools.
- **Resizing the canvas by dragging** (see below).
- **Open and save PNG** (see below).

## What is out

| Left out | Why |
| --- | --- |
| Text tool | No font library, so it would need a hand-drawn bitmap font. Out for now. If it comes back, a small built-in font could also serve a status bar. |
| Menu bar and file dialogs | SDL2 has neither. Instead: an icon-only toolbox, keyboard shortcuts, the file name given on the command line, and Ctrl+S to save. |
| BMP, JPEG, GIF | Hand-written PNG is already the largest single piece of work. |
| System clipboard for images | SDL2 only handles text there. Copy and paste work inside the program only. |
| Free-form select, stretch/skew, curve, polygon, rounded rectangle, airbrush | Seldom used, and each adds its own interaction rules. |
| Printing, wallpaper, scanner | Outside the scope of a small paint program. |

## Canvas size

- The canvas can be resized while running by dragging one of three grips: right edge, bottom edge, corner.
- A dotted outline follows the drag, and the resize is applied on release.
- New area is filled with the secondary colour. Shrinking crops.
- The grips snap to whole canvas pixels when zoomed in.
- A resize is an undoable step. It remembers the old size and any pixels that were cropped off.
- The largest canvas is 8192 × 8192, so a wild drag cannot exhaust memory.
- A new canvas is 640 × 480. That is only a default; an opened file gives the canvas its own size.

## Transparency

The canvas has an alpha channel, so opening a transparent PNG and saving it loses nothing.

One rule keeps this from spreading into every tool: **tools replace pixels, they never blend.** Alpha is a fourth number in a colour, and "transparent" is a swatch in the palette, not a mode.

- **Eraser** paints the secondary colour, as in Paint. With the transparent swatch as secondary, it erases to transparent.
- **Canvas growth** and **the hole left by moving a selection** are filled with the secondary colour.
- **Pencil, brush, line and shapes** set pixels to the chosen colour, alpha included.
- **Fill** compares all four channels, exactly: the area is the clicked pixel and every pixel of the same colour joined to it left, right, up or down. Corners do not join, as in Paint, so a diagonal line one pixel wide holds a fill in.
- **Eyedropper** picks up alpha along with the colour.
- **Pasting or moving a selection** replaces what is underneath, transparent parts included. A see-through mode, like Paint's "transparent selection" toggle, can come later.
- **A new canvas** starts opaque white, so the program behaves like Paint until a transparent file is opened or the transparent swatch is picked.
- **Display:** the canvas is blended over a checkerboard. This is the only blending in the program, and it lives in the screen code, not in the tools.
- **Fully transparent pixels** are all set to one value on load, so pixels that look identical also count as equal for fill.
- **Semi-transparent pixels** from opened files are kept and saved exactly. The tools never create new ones except by drawing with a colour the eyedropper picked up.

## PNG

**Opening:** any PNG, from any program.

- A full decompressor. Nearly every real PNG needs it anyway.
- All pixel formats: greyscale, RGB, palette, and the two with alpha, at 1 to 16 bits per channel. Everything is converted to the canvas format on load.
- Interlaced files.
- Row filters and checksums.

**A file that cannot be opened:** the program prints the reason and quits, before any window opens. It does not start on a blank canvas in the file's place: a save would then write over the file that could not be read. A name with no file behind it yet is a new picture and starts on a blank canvas.

**Saving:** one format only, always with alpha: red, green, blue and alpha at 8 bits each, not interlaced. Every pixel is written exactly as it is on the canvas.

**Not handled:**

- Animated PNGs: the still image is shown and the frames are ignored.
- Colour profiles and gamma: pixels are shown as stored.
- 16-bit depth: reduced to 8 on load.
- Pictures larger than the largest canvas: refused, not cropped.

**Checking:** ImageMagick's `convert` on this machine reads and writes every PNG variant. Tests generate files in each format with it, compare our decoded pixels against its output, and confirm it opens what we save.

## Code layout

Three folders, with SDL confined to the smallest. The file names are a proposal.

```
src/
  core/    the picture: no window, no input, no SDL
    colour       red, green, blue, alpha
    canvas       pixel grid, get/set, resize
    draw         line, rectangle, ellipse, brush stamp, flood fill
    tools        each tool as press / drag / release in canvas coordinates
    history      undo and redo
    document     canvas + history + selection + the two colours
    png, inflate, deflate
    checksum     the two checksums a PNG file carries
  ui/      the window's contents: still no SDL
    event        our own input event types
    pixels       the window pixel buffer, filling it, the checkerboard blend
    view         zoom, scroll, screen-to-canvas coordinates
    toolbox, palette
    resize       the resize handles and the dotted outline
    app          takes input events, updates the document, paints the whole window into a pixel buffer
  sdl/     the only code that includes SDL
    main         opens the window, translates SDL events into ours, copies the pixel buffer to the screen
tests/     small plain programs, one per area
```

- **The boundary.** `ui/app` offers two things: "here is an event" (mouse down / move / up, wheel, key, window resized, in our own plain types) and "paint yourself into this buffer". The SDL file is a loop that feeds the first and displays the second, and should stay around 150 lines.
- **We paint the whole window ourselves:** checkerboard, zoomed canvas, toolbox icons. SDL is handed a finished window-sized image and none of its drawing calls are used. This makes the window testable as plain pixels, and avoids graphics-card texture size limits with an 8192 × 8192 canvas. The window is repainted only when something changes.
- **Enforcing the split.** CMake builds `core` and `ui` as libraries that are not given SDL, and the test programs link only those. If SDL creeps into either, the tests stop building.

## Testing

- There is no test library. Each test is an ordinary program using a small home-made check macro. It exits non-zero on failure, is registered with CTest, and runs with `ctest --test-dir build`.
- Most tests need no screen: create the app with no window, send events such as "press at 10,10, drag to 50,50, release", then check the canvas pixels or the painted window buffer. This covers tools, undo, zoom maths, resize handles and toolbox clicks.
- Only the SDL file needs a screen. A few start-up and smoke checks run it under `xvfb-run` with `xdotool`.

## Still open

- **How undo stores its steps**, and whether there is a limit on levels or memory.
- **The keyboard shortcuts.**
- **Closing with unsaved changes:** whether to warn, and how, given there are no dialogs.

The build order is in `FEATURES.md`.
