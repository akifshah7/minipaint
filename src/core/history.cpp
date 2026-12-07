#include "core/history.h"

#include <algorithm>
#include <utility>

namespace minipaint {

void Step::set(Canvas& canvas, int x, int y, Colour colour) {
    if (!canvas.contains(x, y)) {
        return;
    }
    const Colour before = canvas.get(x, y);
    if (before == colour) {
        return;
    }
    if (!runs_.empty() && runs_.back().y == y && runs_.back().x + runs_.back().length == x) {
        ++runs_.back().length;
    } else {
        runs_.push_back({static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y), 1});
    }
    other_.push_back(before);
    canvas.set(x, y, colour);
}

void Step::resize(Canvas& canvas, int width, int height, Colour fill) {
    width = std::clamp(width, 1, Canvas::kMaxSize);
    height = std::clamp(height, 1, Canvas::kMaxSize);
    if (width == canvas.width() && height == canvas.height()) {
        return;
    }
    resized_ = true;
    old_width_ = canvas.width();
    old_height_ = canvas.height();
    new_width_ = width;
    new_height_ = height;
    fill_ = fill;
    const std::size_t kept = static_cast<std::size_t>(std::min(old_width_, new_width_)) *
                             static_cast<std::size_t>(std::min(old_height_, new_height_));
    cropped_.reserve(static_cast<std::size_t>(old_width_) * static_cast<std::size_t>(old_height_) - kept);
    walk_cropped([&](int x, int y) { cropped_.push_back(canvas.get(x, y)); });
    canvas.resize(width, height, fill);
}

// Trades the colours held for one run with those on the canvas.
void Step::swap_run(Canvas& canvas, const Run& run, std::size_t first) {
    for (int i = 0; i < run.length; ++i) {
        Colour& held = other_[first + static_cast<std::size_t>(i)];
        const Colour shown = canvas.get(run.x + i, run.y);
        canvas.set(run.x + i, run.y, held);
        held = shown;
    }
}

void Step::undo(Canvas& canvas) {
    if (resized_) {
        // What the resize added is cropped off again, and every pixel it
        // cropped off is put back, so the fill here is never seen.
        canvas.resize(old_width_, old_height_, fill_);
        std::size_t next = 0;
        walk_cropped([&](int x, int y) { canvas.set(x, y, cropped_[next++]); });
        return;
    }
    // Latest first, so a pixel changed twice ends up as it was before the first change.
    std::size_t first = other_.size();
    for (auto run = runs_.rbegin(); run != runs_.rend(); ++run) {
        first -= run->length;
        swap_run(canvas, *run, first);
    }
}

void Step::redo(Canvas& canvas) {
    if (resized_) {
        canvas.resize(new_width_, new_height_, fill_);
        return;
    }
    // Earliest first, the other way round from undo, so such a pixel ends up as the last change left it.
    std::size_t first = 0;
    for (const Run& run : runs_) {
        swap_run(canvas, run, first);
        first += run.length;
    }
}

void History::add(Step step) {
    if (!step.empty()) {
        steps_.push_back(std::move(step));
        undone_.clear();
    }
}

bool History::undo(Canvas& canvas) {
    if (steps_.empty()) {
        return false;
    }
    steps_.back().undo(canvas);
    undone_.push_back(std::move(steps_.back()));
    steps_.pop_back();
    return true;
}

bool History::redo(Canvas& canvas) {
    if (undone_.empty()) {
        return false;
    }
    undone_.back().redo(canvas);
    steps_.push_back(std::move(undone_.back()));
    undone_.pop_back();
    return true;
}

}  // namespace minipaint
