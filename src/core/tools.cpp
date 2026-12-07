#include "core/tools.h"

#include <utility>

#include "core/draw.h"

namespace minipaint {

void Pencil::press(Canvas& canvas, int x, int y, Colour colour) {
    drawing_ = true;
    last_x_ = x;
    last_y_ = y;
    colour_ = colour;
    stroke_ = Step();
    stroke_.set(canvas, x, y, colour);
}

void Pencil::drag(Canvas& canvas, int x, int y) {
    if (!drawing_) {
        return;
    }
    walk_line(last_x_, last_y_, x, y, [&](int line_x, int line_y) { stroke_.set(canvas, line_x, line_y, colour_); });
    last_x_ = x;
    last_y_ = y;
}

Step Pencil::release() {
    drawing_ = false;
    return std::exchange(stroke_, Step());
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

Step ShapeTool::release(Canvas& canvas) {
    Step drawn;
    if (!pending_) {
        return drawn;
    }
    // A solid shape is set a row at a time, the part of each row that is on
    // the canvas. The corners may be a long way outside it.
    const auto set_row = [&](int x_left, int x_right, int y) {
        const int first = std::max(x_left, 0);
        const int last = std::min(x_right, canvas.width() - 1);
        if (first <= last) {
            drawn.set_run(canvas, first, y, last - first + 1, colour_);
        }
    };
    switch (shape_) {
    case Shape::FilledRectangle: {
        const int bottom = std::min(std::max(start_y_, end_y_), canvas.height() - 1);
        for (int y = std::max(std::min(start_y_, end_y_), 0); y <= bottom; ++y) {
            set_row(std::min(start_x_, end_x_), std::max(start_x_, end_x_), y);
        }
        break;
    }
    case Shape::FilledEllipse:
        walk_ellipse_rows(start_x_, start_y_, end_x_, end_y_, set_row);
        break;
    default:
        walk(0, 0, canvas.width(), canvas.height(), [&](int x, int y) { drawn.set(canvas, x, y, colour_); });
        break;
    }
    pending_ = false;
    return drawn;
}

bool SelectTool::press(Canvas& canvas, int x, int y, Colour hole) {
    if (contains(x, y)) {
        drag_ = Drag::Move;
        grab_x_ = x - left();
        grab_y_ = y - top();
        // The hole keeps the colour it was given when the box was lifted.
        if (!floating()) {
            hole_ = hole;
        }
        return false;
    }
    const bool dropped = drop(canvas);
    drag_ = Drag::Mark;
    start_x_ = std::clamp(x, 0, canvas.width() - 1);
    start_y_ = std::clamp(y, 0, canvas.height() - 1);
    end_x_ = start_x_;
    end_y_ = start_y_;
    return dropped;
}

bool SelectTool::drag(Canvas& canvas, int x, int y) {
    if (drag_ == Drag::None) {
        return false;
    }
    x = std::clamp(x, 0, canvas.width() - 1);
    y = std::clamp(y, 0, canvas.height() - 1);
    if (drag_ == Drag::Mark) {
        if (x == end_x_ && y == end_y_) {
            return false;
        }
        end_x_ = x;
        end_y_ = y;
        return true;
    }
    const int dx = x - grab_x_ - left();
    const int dy = y - grab_y_ - top();
    if (dx == 0 && dy == 0) {
        return false;
    }
    if (!floating()) {
        lift(canvas);
    }
    start_x_ += dx;
    end_x_ += dx;
    start_y_ += dy;
    end_y_ += dy;
    return true;
}

// Takes the box's pixels off the canvas. The box is still where it was dragged out, so all of it is on the canvas.
void SelectTool::lift(Canvas& canvas) {
    holed_ = true;
    hole_left_ = left();
    hole_top_ = top();
    lifted_.reserve(static_cast<std::size_t>(width()) * static_cast<std::size_t>(height()));
    for (int y = top(); y < top() + height(); ++y) {
        for (int x = left(); x < left() + width(); ++x) {
            lifted_.push_back(canvas.get(x, y));
            canvas.set(x, y, hole_);
        }
    }
}

bool SelectTool::drop(Canvas& canvas, Step* moved) {
    const bool dropped = active();
    if (floating()) {
        const int x_first = std::max(left(), 0);
        const int x_last = std::min(left() + width(), canvas.width()) - 1;
        const int y_first = std::max(top(), 0);
        const int y_last = std::min(top() + height(), canvas.height()) - 1;
        if (holed_) {
            // The lifted pixels go back where they came from first, so that
            // the step sees the canvas as it was before the lift. Then the
            // hole and the landing are made again through the step.
            for (int y = 0; y < height(); ++y) {
                for (int x = 0; x < width(); ++x) {
                    canvas.set(hole_left_ + x, hole_top_ + y, lifted(left() + x, top() + y));
                }
            }
            if (left() != hole_left_ || top() != hole_top_) {
                Step unrecorded;
                Step& step = moved != nullptr ? *moved : unrecorded;
                for (int y = hole_top_; y < hole_top_ + height(); ++y) {
                    step.set_run(canvas, hole_left_, y, width(), hole_);
                }
                for (int y = y_first; y <= y_last; ++y) {
                    for (int x = x_first; x <= x_last; ++x) {
                        step.set(canvas, x, y, lifted(x, y));
                    }
                }
            }
        } else {
            for (int y = y_first; y <= y_last; ++y) {
                for (int x = x_first; x <= x_last; ++x) {
                    canvas.set(x, y, lifted(x, y));
                }
            }
        }
    }
    forget();
    return dropped;
}

bool SelectTool::copy(const Canvas& canvas, PixelBlock& block) const {
    if (!active()) {
        return false;
    }
    block.width = width();
    block.height = height();
    if (floating()) {
        block.pixels = lifted_;
        return true;
    }
    block.pixels.clear();
    block.pixels.reserve(static_cast<std::size_t>(width()) * static_cast<std::size_t>(height()));
    for (int y = top(); y < top() + height(); ++y) {
        for (int x = left(); x < left() + width(); ++x) {
            block.pixels.push_back(canvas.get(x, y));
        }
    }
    return true;
}

bool SelectTool::paste(Canvas& canvas, const PixelBlock& block) {
    // A selection is never a single pixel, so neither is a copy of one.
    const std::size_t size = static_cast<std::size_t>(block.width) * static_cast<std::size_t>(block.height);
    if (block.width < 1 || block.height < 1 || size < 2 || block.pixels.size() != size) {
        return false;
    }
    drop(canvas);
    start_x_ = 0;
    start_y_ = 0;
    end_x_ = block.width - 1;
    end_y_ = block.height - 1;
    holed_ = false;
    lifted_ = block.pixels;
    return true;
}

bool SelectTool::wipe(Canvas& canvas, Colour fill, Step* wiped) {
    const bool had_selection = active();
    Step unrecorded;
    Step& step = wiped != nullptr ? *wiped : unrecorded;
    if (had_selection && !floating()) {
        for (int y = top(); y < top() + height(); ++y) {
            step.set_run(canvas, left(), y, width(), fill);
        }
    } else if (had_selection && holed_) {
        // The lifted pixels go back where they came from first, so that the
        // step sees the canvas as it was before the lift. Then the hole is
        // made again through the step.
        for (int y = 0; y < height(); ++y) {
            for (int x = 0; x < width(); ++x) {
                canvas.set(hole_left_ + x, hole_top_ + y, lifted(left() + x, top() + y));
            }
        }
        for (int y = hole_top_; y < hole_top_ + height(); ++y) {
            step.set_run(canvas, hole_left_, y, width(), hole_);
        }
    }
    forget();
    return had_selection;
}

// Leaves no selection, no drag and no floating pixels.
void SelectTool::forget() {
    // Gives the memory back as well: a lifted box can be as large as the canvas.
    std::vector<Colour>().swap(lifted_);
    holed_ = false;
    drag_ = Drag::None;
    end_x_ = start_x_;
    end_y_ = start_y_;
}

}  // namespace minipaint
