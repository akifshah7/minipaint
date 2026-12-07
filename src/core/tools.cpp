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

}  // namespace minipaint
