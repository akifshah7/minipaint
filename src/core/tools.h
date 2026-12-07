#pragma once

#include "core/canvas.h"
#include "core/colour.h"

namespace minipaint {

enum class Tool { Pencil, Eyedropper };

// Freehand one-pixel line. Positions are canvas coordinates and may lie outside the canvas.
class Pencil {
public:
    void press(Canvas& canvas, int x, int y, Colour colour);

    // Joins the previous position to this one with a line, so a fast-moving
    // mouse leaves a connected stroke. Does nothing unless pressed.
    void drag(Canvas& canvas, int x, int y);

    void release() { drawing_ = false; }

    bool drawing() const { return drawing_; }

private:
    bool drawing_ = false;
    int last_x_ = 0;
    int last_y_ = 0;
    Colour colour_;
};

}  // namespace minipaint
