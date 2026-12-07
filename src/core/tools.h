#pragma once

#include <algorithm>

#include "core/canvas.h"
#include "core/colour.h"
#include "core/draw.h"

namespace minipaint {

enum class Tool { Pencil, Eyedropper, Line, Rectangle, Ellipse };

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

// What a ShapeTool drags out: a straight one-pixel line between two points,
// the rectangle that has them as opposite corners, or the ellipse that just
// fits that rectangle. The last two come as a one-pixel outline or solid.
enum class Shape { Line, Rectangle, FilledRectangle, Ellipse, FilledEllipse };

// The two ways a rectangle or an ellipse can be drawn.
enum class ShapeStyle { Outline, Filled };

// A shape dragged out from where the button went down to where it is let go.
// The canvas is left alone until release, so the shape can be shown as a
// preview and pulled about first. Positions are canvas coordinates and may lie
// outside the canvas.
class ShapeTool {
public:
    void press(Shape shape, int x, int y, Colour colour);

    // Moves the far end. Returns true when that changed the shape. Does nothing unless pressed.
    bool drag(int x, int y);

    // Draws the shape on the canvas. Does nothing unless pressed.
    void release(Canvas& canvas);

    // True between press and release; the shape below is then the one release would draw.
    bool pending() const { return pending_; }
    Shape shape() const { return shape_; }
    int start_x() const { return start_x_; }
    int start_y() const { return start_y_; }
    int end_x() const { return end_x_; }
    int end_y() const { return end_y_; }
    Colour colour() const { return colour_; }

    // Calls plot(x, y) for every pixel of the shape that lies in columns
    // left..right-1 and rows top..bottom-1. With the canvas as that box, these
    // are the pixels release would set. A solid shape reaching far outside the
    // box costs no more than the part inside it.
    template <typename Plot>
    void walk(int left, int top, int right, int bottom, Plot plot) const {
        const auto plot_inside = [&](int x, int y) {
            if (x >= left && x < right && y >= top && y < bottom) {
                plot(x, y);
            }
        };
        switch (shape_) {
        case Shape::Line:
            walk_line(start_x_, start_y_, end_x_, end_y_, plot_inside);
            break;
        case Shape::Rectangle:
            walk_rectangle(start_x_, start_y_, end_x_, end_y_, plot_inside);
            break;
        case Shape::FilledRectangle: {
            const int x0 = std::max(std::min(start_x_, end_x_), left);
            const int x1 = std::min(std::max(start_x_, end_x_), right - 1);
            const int y0 = std::max(std::min(start_y_, end_y_), top);
            const int y1 = std::min(std::max(start_y_, end_y_), bottom - 1);
            if (x0 <= x1 && y0 <= y1) {
                walk_filled_rectangle(x0, y0, x1, y1, plot);
            }
            break;
        }
        case Shape::Ellipse:
            walk_ellipse(start_x_, start_y_, end_x_, end_y_, plot_inside);
            break;
        case Shape::FilledEllipse:
            walk_ellipse_rows(start_x_, start_y_, end_x_, end_y_, [&](int x_left, int x_right, int y) {
                if (y < top || y >= bottom) {
                    return;
                }
                const int x_last = std::min(x_right, right - 1);
                for (int x = std::max(x_left, left); x <= x_last; ++x) {
                    plot(x, y);
                }
            });
            break;
        }
    }

private:
    bool pending_ = false;
    Shape shape_ = Shape::Line;
    int start_x_ = 0;
    int start_y_ = 0;
    int end_x_ = 0;
    int end_y_ = 0;
    Colour colour_;
};

}  // namespace minipaint
