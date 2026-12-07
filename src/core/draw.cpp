#include "core/draw.h"

namespace minipaint {

void draw_line(Canvas& canvas, int x0, int y0, int x1, int y1, Colour colour) {
    walk_line(x0, y0, x1, y1, [&](int x, int y) { canvas.set(x, y, colour); });
}

}  // namespace minipaint
