# minipaint design

Decisions made before any code was written, apart from layers, which were added to the plan after the first nine stages were under way, and the limit on undo, which was settled once every change to the picture was an undo step. `FEATURES.md` shows which parts are built.

minipaint is a small pixel paint program in the spirit of MS Paint. It keeps the part of Paint that is about pushing hard-edged pixels on a bitmap, and leaves out what needs text, native dialogs or a second file format. The one thing it has that Paint does not is layers (see below).

Three facts about the machine drive many of the choices (see `LIBRARIES.md`): SDL2 is the only window toolkit, there is no font library, and the PNG code is written by hand, compression included.

## What is in

- **Hard-edged pixels.** No anti-aliasing. Every tool sets whole pixels, which keeps fill and every other tool exact and checkable pixel by pixel.
- **Layers** (see below). A picture starts as one flat bitmap and behaves exactly as it would without layers until a second one is added.
- **Drawing tools:** pencil, brush in a few sizes, eraser, line, rectangle, ellipse (outline or filled), flood fill, eyedropper. All follow the same press / drag / release model. After one pick the eyedropper hands back to the tool used before it.
- **Two colours.** The left mouse button draws with the primary colour, the right with the secondary.
- **A fixed palette strip**, including a transparent swatch. Together with the eyedropper it replaces a colour editing dialog. For now it holds 16 classic colours plus transparent. A left click on a swatch sets the primary colour, a right click the secondary; they start as black and white.
- **Integer zoom**, with a pixel grid at high zoom.
- **Undo and redo**, many levels: as many as fit in 256 MB of memory. Past that the oldest steps are forgotten first.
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
- New area is filled with the secondary colour. Shrinking crops. Every layer is resized together.
- The grips snap to whole canvas pixels when zoomed in.
- A resize is an undoable step. It remembers the old size and any pixels that were cropped off.
- The largest canvas is 8192 × 8192, so a wild drag cannot exhaust memory.
- A new canvas is 640 × 480. That is only a default; an opened file gives the canvas its own size.

## Layers

Added after the rest of this document. So far five steps are decided: adding a layer, choosing which layer to draw on, deleting the layer drawn on, hiding a layer, and moving the layer drawn on up or down.

- **A picture is a stack of bitmaps of the same size.** It starts as one. Where a layer is see-through, the layers under it show.
- **A new layer goes on top of all the others**, whichever layer is being drawn on at the time, **and starts fully see-through**, so adding one does not change how the picture looks.
- **The tools draw on one layer.** A new layer is the one drawn on from the moment it is added. A click on another layer's mark in the toolbox chooses that layer instead.
- **The layer drawn on can be deleted**, with everything on it, and the layers above it then lie one place lower. The tools go on to draw on the layer that was under it, or, when it was the bottom layer, on the one that was above it. The picture always keeps one layer: the last one cannot be deleted.
- **Deleting a layer is an undo step.** The step keeps the layer, so undo puts it back in its place with everything on it, and it is the layer drawn on again unless another has been chosen since.
- **Choosing a layer is not an undo step**, any more than choosing a tool is. Undo and redo change each step's own layer, whichever is chosen, and leave the choice alone, with one exception: when the layer being drawn on is itself taken back, the layer that was drawn on before it was added is chosen again.
- **What is drawn on a lower layer can be covered.** It lies under the layers above it, so where those are opaque it does not show, and neither does the preview of a shape or a selection being moved there. Hiding the layers above shows it.
- **A layer can be hidden and shown again**, with a right click on its mark, whether or not it is the layer drawn on. A hidden layer keeps its pixels and its place among the layers; it is only left out of what is seen, and so of what the eyedropper picks up. Its mark has a dashed frame. With every layer hidden the canvas shows the checkerboard.
- **Hiding is not an undo step**, like choosing a layer. A layer that is deleted and brought back with undo comes back hidden if it was hidden.
- **Nothing is drawn on a hidden layer.** While the layer drawn on is hidden, the tools that change the picture do nothing on the canvas, and neither does a paste: what they did could not be seen. The eyedropper still works. Hiding the layer drawn on puts a selection down first, so nothing is left selected on a layer that cannot be seen. Undo and redo still reach steps on a hidden layer, and a resize still changes it.
- **Tools still replace pixels, on their own layer.** The rule from "Transparency" below holds for each layer by itself: a tool sets pixels of the layer it draws on and never blends. Drawing with the transparent colour on an upper layer therefore rubs out what is on that layer, and what is under it shows again.
- **Each tool looks only at its own layer**, with one exception. Fill takes its area from the layer it is on, not from what is seen, so on an empty layer it fills the whole layer. Select, copy and paste take and put pixels on that layer only. The exception is the **eyedropper**, which picks up the colour that is seen, every layer that is not hidden included: on a new, empty layer it would otherwise always pick up "transparent".
- **A selection belongs to the layer it was made on.** Choosing another layer, or adding, deleting or moving one, puts it down first, on its own layer, as choosing a tool does.
- **The layer drawn on can be moved one place up or down** among the others. It changes places with the layer that was there, and stays the layer drawn on, hidden if it was hidden. The top layer cannot go up, nor the bottom one down.
- **Moving a layer is an undo step.** Undo changes the same two layers back, whichever layer is drawn on by then.
- **The bottom layer is whichever layer is lowest now.** When the bottom layer is deleted, or another layer is moved under it, the layer that is lowest then takes its place, and its rules: the secondary colour for holes and for canvas growth. Where that layer is see-through, the checkerboard shows, as for a transparent picture of one layer.
- **Taking pixels away leaves the layer see-through.** On a layer above the bottom one, the hole left by moving a selection, a delete and a cut leave fully transparent pixels, whatever the secondary colour is, so that the picture under them shows. On the bottom layer they are filled with the secondary colour as before.
- **A resize changes every layer.** New area takes the secondary colour on the bottom layer and is see-through on the others. It is still one undo step.
- **Adding a layer is an undo step.** Undo takes steps back in the order they were made, so by the time a layer is taken back, everything drawn on it has been taken back already.
- **The toolbox shows the layers**: below the tools, four buttons, which add a layer, delete the layer drawn on, and move it up and down. The icon of one that would do nothing just now is dim: the delete button's while there is only one layer, and an arrow's while the layer drawn on is already at that end. Under them is one flat mark for each layer, the top layer's first, with the mark of the layer the tools draw on in white. A left click on a mark chooses its layer, and a right click hides it or shows it again. With no font, the marks stand in for a list of names.
- **Display:** each layer that is not hidden is blended over the ones under it, and the result over the checkerboard. This is done in whole numbers, rounded to the nearest, and where every layer but one is see-through, that one's pixel is shown exactly as it is.
- **PNG has no layers.** A saved file holds the picture as it is seen, the layers combined into one, and an opened file is a picture of one layer. Hidden layers are left out of the file, as they are left out of what is seen. Keeping the layers apart in a file would need a format of our own, which is not planned.

## Transparency

The canvas has an alpha channel, so opening a transparent PNG and saving it loses nothing.

One rule keeps this from spreading into every tool: **tools replace pixels, they never blend.** Alpha is a fourth number in a colour, and "transparent" is a swatch in the palette, not a mode.

- **Eraser** paints the secondary colour, as in Paint. With the transparent swatch as secondary, it erases to transparent.
- **Canvas growth** and **the hole left by moving a selection** are filled with the secondary colour. (On layers above the bottom one they are see-through instead: see "Layers".)
- **Pencil, brush, line and shapes** set pixels to the chosen colour, alpha included.
- **Fill** compares all four channels, exactly: the area is the clicked pixel and every pixel of the same colour joined to it left, right, up or down. Corners do not join, as in Paint, so a diagonal line one pixel wide holds a fill in.
- **Eyedropper** picks up alpha along with the colour. With more than one layer it picks up what is seen.
- **Pasting or moving a selection** replaces what is underneath, transparent parts included. A see-through mode, like Paint's "transparent selection" toggle, can come later.
- **A new canvas** starts opaque white, so the program behaves like Paint until a transparent file is opened or the transparent swatch is picked.
- **Display:** the canvas is blended over a checkerboard. Apart from showing one layer over another, this is the only blending in the program, and neither is done by the tools.
- **Fully transparent pixels** are all set to one value on load, so pixels that look identical also count as equal for fill.
- **Semi-transparent pixels** from opened files are kept and saved exactly. The tools never create new ones except by drawing with a colour the eyedropper picked up. That colour can now be a blend: where a half see-through pixel lies over another layer, the eyedropper picks up the mix that is seen.

## PNG

**Opening:** any PNG, from any program.

- A full decompressor. Nearly every real PNG needs it anyway.
- All pixel formats: greyscale, RGB, palette, and the two with alpha, at 1 to 16 bits per channel. Everything is converted to the canvas format on load.
- Interlaced files.
- Row filters and checksums.

**A file that cannot be opened:** the program prints the reason and quits, before any window opens. It does not start on a blank canvas in the file's place: a save would then write over the file that could not be read. A name with no file behind it yet is a new picture and starts on a blank canvas.

**Saving:** Ctrl+S writes the picture to the file named on the command line, the one it was opened from or a new one. One format only, always with alpha: red, green, blue and alpha at 8 bits each, not interlaced. Every pixel is written exactly as it is seen, which with one layer is exactly as it is on the canvas.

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
    layers       the picture: canvases on top of each other, and how they look together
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

- **How undo stores its steps.**
- **The keyboard shortcuts.**
- **Closing with unsaved changes:** whether to warn, and how, given there are no dialogs.

The build order is in `FEATURES.md`.
