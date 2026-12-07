# Changelog

## 2026-12-07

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
