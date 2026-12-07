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

bool SelectTool::press(Canvas& canvas, int x, int y, Colour hole) {
    if (contains(x, y)) {
        drag_ = Drag::Move;
        grab_x_ = x - left();
        grab_y_ = y - top();
        hole_ = hole;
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
    lifted_.reserve(static_cast<std::size_t>(width()) * static_cast<std::size_t>(height()));
    for (int y = top(); y < top() + height(); ++y) {
        for (int x = left(); x < left() + width(); ++x) {
            lifted_.push_back(canvas.get(x, y));
            canvas.set(x, y, hole_);
        }
    }
}

bool SelectTool::drop(Canvas& canvas) {
    const bool dropped = active();
    if (floating()) {
        const int x_first = std::max(left(), 0);
        const int x_last = std::min(left() + width(), canvas.width()) - 1;
        const int y_first = std::max(top(), 0);
        const int y_last = std::min(top() + height(), canvas.height()) - 1;
        for (int y = y_first; y <= y_last; ++y) {
            for (int x = x_first; x <= x_last; ++x) {
                canvas.set(x, y, lifted(x, y));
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
    lifted_ = block.pixels;
    return true;
}

bool SelectTool::wipe(Canvas& canvas, Colour fill) {
    const bool wiped = active();
    if (wiped && !floating()) {
        for (int y = top(); y < top() + height(); ++y) {
            for (int x = left(); x < left() + width(); ++x) {
                canvas.set(x, y, fill);
            }
        }
    }
    forget();
    return wiped;
}

// Leaves no selection, no drag and no floating pixels.
void SelectTool::forget() {
    // Gives the memory back as well: a lifted box can be as large as the canvas.
    std::vector<Colour>().swap(lifted_);
    drag_ = Drag::None;
    end_x_ = start_x_;
    end_y_ = start_y_;
}

}  // namespace minipaint
