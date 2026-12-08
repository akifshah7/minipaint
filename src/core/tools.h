#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

#include "core/canvas.h"
#include "core/colour.h"
#include "core/draw.h"
#include "core/history.h"

namespace minipaint {

enum class Tool { Pencil, Eyedropper, Line, Rectangle, Ellipse, Select, Fill };

// Freehand one-pixel line. Positions are canvas coordinates and may lie outside the canvas.
class Pencil {
public:
    void press(Canvas& canvas, int x, int y, Colour colour);

    // Joins the previous position to this one with a line, so a fast-moving
    // mouse leaves a connected stroke. Does nothing unless pressed.
    void drag(Canvas& canvas, int x, int y);

    // Ends the stroke and hands back the pixels it changed, as one undo step.
    Step release();

    bool drawing() const { return drawing_; }

private:
    bool drawing_ = false;
    Step stroke_;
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

    // Draws the shape on the canvas and hands back the pixels that changed,
    // as one undo step. Does nothing unless pressed.
    Step release(Canvas& canvas);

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

// A block of pixels held apart from the canvas, row by row: what was copied.
struct PixelBlock {
    int width = 0;
    int height = 0;
    std::vector<Colour> pixels;

    bool empty() const { return pixels.empty(); }
};

// The rectangular selection: a box of canvas pixels dragged out from where the
// button went down to where the mouse is now, both of those pixels included.
// It stays after release, until it is dropped. While both ends are on one pixel
// there is no selection, so a click without a drag leaves none.
//
// A drag that starts inside the box moves it. The first such move lifts the
// box's pixels off the canvas, leaving a hole of one colour; from then on they
// float: they belong to the selection, not to the canvas, and can be moved
// again and again without disturbing what they pass over. Dropping the
// selection puts them down where they are, replacing what is underneath.
//
// A pasted block is a floating selection from the start, with no hole: it
// came from nowhere on the canvas.
//
// A box being dragged out never reaches outside the canvas: both ends are held
// to its edges. A floating one may hang over an edge, as far as the pixel it
// was grabbed by can go and still be on the canvas. What hangs over is kept
// while it floats and lost when it is dropped.
class SelectTool {
public:
    // Outside the selection, or with none: drops it and starts dragging out a
    // new one. Returns true when there was one to drop. Inside the selection:
    // takes hold of it there, to move it; nothing changes until it is dragged,
    // and false is returned. `hole` is what the place it is lifted from is
    // filled with.
    bool press(Canvas& canvas, int x, int y, Colour hole);

    // Moves the far corner of a box being dragged out, or the whole of a box
    // being moved. Returns true when that changed the selection. Does nothing
    // unless pressed.
    bool drag(Canvas& canvas, int x, int y);

    // Ends the drag; the selection stays as it is, still floating if it was.
    void release() { drag_ = Drag::None; }

    // Drops the selection, and ends a drag: floating pixels are put down on
    // the canvas. Returns true when there was a selection to drop.
    //
    // With `moved` given, putting floating pixels down is recorded there as
    // one undo step. For pixels that were lifted off the canvas, that is all
    // that changed since just before the lift, which is the hole and the
    // place they land: undoing it leaves the canvas as if the box had never
    // been moved. A box put down where it was lifted from changes nothing
    // and records nothing. For a pasted block, it is the place it lands:
    // undoing it leaves the canvas as if nothing had been pasted.
    bool drop(Canvas& canvas, Step* moved = nullptr);

    // Copies what is selected into `block`: the box's pixels on the canvas,
    // or the floating ones, those hanging over the edge included. Nothing
    // else changes. Returns false, leaving `block` alone, when there is no
    // selection.
    bool copy(const Canvas& canvas, PixelBlock& block) const;

    // Drops the selection, then makes a new, floating one of a copied block,
    // with its top-left pixel on the canvas's. The canvas is not changed
    // until that one is dropped in turn. Returns false, doing nothing, when
    // the block is empty.
    bool paste(Canvas& canvas, const PixelBlock& block);

    // Deletes what is selected, then drops the selection and ends a drag.
    // The box's pixels on the canvas are set to `fill`. When the selection
    // floats, its pixels are not on the canvas: they are thrown away, and what
    // is under them is left as it is. Returns true when there was a selection.
    //
    // With `wiped` given, the delete is recorded there as one undo step: the
    // box's pixels that the fill changed, or, for pixels that were lifted off
    // the canvas, the hole they left. Undoing it leaves the canvas as it was
    // before the box was deleted, or before it was moved. A fill that changes
    // nothing records nothing, and neither does throwing a pasted block away:
    // it was never on the canvas.
    bool wipe(Canvas& canvas, Colour fill, Step* wiped = nullptr);

    // True between press and release.
    bool dragging() const { return drag_ != Drag::None; }

    // True when there is a selection; the box below is then the selected
    // pixels, in canvas coordinates.
    bool active() const { return start_x_ != end_x_ || start_y_ != end_y_; }
    int left() const { return std::min(start_x_, end_x_); }
    int top() const { return std::min(start_y_, end_y_); }
    int width() const { return std::max(start_x_, end_x_) - left() + 1; }
    int height() const { return std::max(start_y_, end_y_) - top() + 1; }
    bool contains(int x, int y) const {
        return active() && x >= left() && x < left() + width() && y >= top() && y < top() + height();
    }

    // True once the selection has been moved: its pixels are then held here
    // and the canvas has what is under them.
    bool floating() const { return !lifted_.empty(); }

    // True when the floating pixels were lifted off the canvas, leaving a
    // hole, and false when they were pasted.
    bool lifted_off_canvas() const { return holed_; }

    // The floating pixel at a canvas position inside the box.
    Colour lifted(int x, int y) const {
        return lifted_[static_cast<std::size_t>(y - top()) * static_cast<std::size_t>(width()) +
                       static_cast<std::size_t>(x - left())];
    }

private:
    enum class Drag { None, Mark, Move };

    void lift(Canvas& canvas);
    void forget();

    Drag drag_ = Drag::None;
    int start_x_ = 0;
    int start_y_ = 0;
    int end_x_ = 0;
    int end_y_ = 0;
    // During a move: where in the box it is held, measured from its top-left pixel.
    int grab_x_ = 0;
    int grab_y_ = 0;
    // What the hole is filled with, and once the box is lifted, where the hole is and that there is one.
    Colour hole_;
    bool holed_ = false;
    int hole_left_ = 0;
    int hole_top_ = 0;
    // The floating pixels, row by row, width() by height() of them; empty when nothing floats.
    std::vector<Colour> lifted_;
};

}  // namespace minipaint
