#include "core/tools.h"

#include "core/draw.h"

namespace minipaint {

void Pencil::press(Canvas& canvas, int x, int y, Colour colour) {
    drawing_ = true;
    last_x_ = x;
    last_y_ = y;
    colour_ = colour;
    canvas.set(x, y, colour);
}

void Pencil::drag(Canvas& canvas, int x, int y) {
    if (!drawing_) {
        return;
    }
    draw_line(canvas, last_x_, last_y_, x, y, colour_);
    last_x_ = x;
    last_y_ = y;
}

void ShapeTool::press(Shape shape, int x, int y, Colour colour) {
    pending_ = true;
    shape_ = shape;
    start_x_ = x;
    start_y_ = y;
    end_x_ = x;
    end_y_ = y;
    colour_ = colour;
}

bool ShapeTool::drag(int x, int y) {
    if (!pending_ || (x == end_x_ && y == end_y_)) {
        return false;
    }
    end_x_ = x;
    end_y_ = y;
    return true;
}

void ShapeTool::release(Canvas& canvas) {
    if (!pending_) {
        return;
    }
    walk(0, 0, canvas.width(), canvas.height(), [&](int x, int y) { canvas.set(x, y, colour_); });
    pending_ = false;
}

}  // namespace minipaint
