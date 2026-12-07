#pragma once

#include "core/canvas.h"
#include "core/colour.h"

namespace minipaint {

// Sets every pixel on the straight line between two points, both ends included.
// Each pixel touches the next, at least diagonally, so the line has no gaps.
// Parts outside the canvas are skipped.
void draw_line(Canvas& canvas, int x0, int y0, int x1, int y1, Colour colour);

}  // namespace minipaint
