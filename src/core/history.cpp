#include "core/history.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace minipaint {

void Step::set(Canvas& canvas, int x, int y, Colour colour) {
    if (!canvas.contains(x, y)) {
        return;
    }
    Colour& pixel = canvas.row(y)[x];
    if (pixel == colour) {
        return;
    }
    if (!runs_.empty() && runs_.back().solid == 0 && runs_.back().y == y &&
        runs_.back().x + runs_.back().length == x) {
        ++runs_.back().length;
    } else {
        runs_.push_back({static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y), 1, 0});
    }
    other_.push_back(pixel);
    pixel = colour;
}

void Step::set_run(Canvas& canvas, int x, int y, int length, Colour colour) {
    // One past the run's last column, which may be far outside the canvas.
    const long long stop = static_cast<long long>(x) + length;
    if (y < 0 || y >= canvas.height() || length <= 0 || x >= canvas.width() || stop <= 0) {
        return;
    }
    const int end = static_cast<int>(std::min<long long>(stop, canvas.width()));
    x = std::max(x, 0);
    // The run is taken apart into stretches of one colour. Those that already
    // have the new colour do not change, and are not remembered.
    Colour* const row = canvas.row(y);
    int from = x;
    while (from < end) {
        const Colour before = row[from];
        const int to = from + count_leading(row + from, end - from, before);
        if (before != colour) {
            remember(from, y, to - from, before);
        }
        from = to;
    }
    std::fill(row + x, row + end, colour);
}

int Step::set_stretch(Canvas& canvas, int x, int y, Colour colour) {
    if (!canvas.contains(x, y)) {
        return 0;
    }
    Colour* const pixels = canvas.row(y) + x;
    const Colour before = pixels[0];
    const int length = count_leading(pixels, canvas.width() - x, before);
    if (before != colour) {
        remember(x, y, length, before);
        std::fill(pixels, pixels + length, colour);
    }
    return length;
}

// Keeps the colour that `length` pixels of row y, from column x rightwards,
// all have, just before they are changed.
void Step::remember(int x, int y, int length, Colour before) {
    if (length >= kShortestSolidRun) {
        runs_.push_back({static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y),
                         static_cast<std::uint16_t>(length), 1});
        other_.push_back(before);
        return;
    }
    if (!runs_.empty() && runs_.back().solid == 0 && runs_.back().y == y &&
        runs_.back().x + runs_.back().length == x) {
        runs_.back().length = static_cast<std::uint16_t>(runs_.back().length + length);
    } else {
        runs_.push_back({static_cast<std::uint16_t>(x), static_cast<std::uint16_t>(y),
                         static_cast<std::uint16_t>(length), 0});
    }
    for (int i = 0; i < length; ++i) {
        other_.push_back(before);
    }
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

// Trades the colours held for one run with those on the canvas. A solid
// run's pixels all have one colour whenever it is traded: undo and redo take
// the runs in an order that leaves them as the run itself last left them.
void Step::swap_run(Canvas& canvas, const Run& run, std::size_t first) {
    if (run.y >= canvas.height() || run.x + run.length > canvas.width()) {
        return;
    }
    Colour* const pixels = canvas.row(run.y) + run.x;
    if (run.solid != 0) {
        const Colour shown = pixels[0];
        std::fill(pixels, pixels + run.length, other_[first]);
        other_[first] = shown;
    } else {
        std::swap_ranges(pixels, pixels + run.length, other_.begin() + static_cast<std::ptrdiff_t>(first));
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
        first -= run->held();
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
        first += run.held();
    }
}

void History::add(Entry entry) {
    entry.bytes = sizeof(Entry) + entry.steps.capacity() * sizeof(Step);
    for (Step& step : entry.steps) {
        step.shrink();
        entry.bytes += step.bytes();
    }
    if (entry.deleted) {
        entry.bytes += static_cast<std::size_t>(entry.deleted->canvas.width()) *
                       static_cast<std::size_t>(entry.deleted->canvas.height()) * sizeof(Colour);
    }
    held_ += entry.bytes;
    steps_.push_back(std::move(entry));
    undone_.clear();
    // The oldest steps go until the rest fit. The new one always stays.
    while (held_ > limit_ && steps_.size() > 1) {
        held_ -= steps_.front().bytes;
        steps_.pop_front();
    }
}

bool History::add(int layer, Step step) {
    if (step.empty()) {
        return false;
    }
    Entry entry{Entry::Kind::Pixels, layer, {}};
    entry.steps.push_back(std::move(step));
    add(std::move(entry));
    return true;
}

void History::resize(Layers& layers, int width, int height, Colour fill) {
    Entry entry{Entry::Kind::Size, 0, {}};
    entry.steps.resize(static_cast<std::size_t>(layers.count()));
    for (int index = 0; index < layers.count(); ++index) {
        entry.steps[static_cast<std::size_t>(index)].resize(layers.layer(index), width, height,
                                                            index == 0 ? fill : kTransparent);
    }
    if (!entry.steps.front().empty()) {
        add(std::move(entry));
    }
}

void History::add_layer(Layers& layers) {
    const int active_before = layers.active_index();
    layers.add();
    add(Entry{Entry::Kind::NewLayer, active_before, {}});
}

bool History::delete_layer(Layers& layers) {
    if (layers.count() < 2) {
        return false;
    }
    Entry entry{Entry::Kind::DeletedLayer, layers.active_index(), {}};
    entry.deleted = layers.remove(entry.layer);
    entry.active_after = layers.active_index();
    add(std::move(entry));
    return true;
}

bool History::move_layer(Layers& layers, int direction) {
    const int from = layers.active_index();
    const int to = from + direction;
    if ((direction != 1 && direction != -1) || to < 0 || to >= layers.count()) {
        return false;
    }
    const int lower = std::min(from, to);
    layers.swap_with_above(lower);
    add(Entry{Entry::Kind::MovedLayer, lower, {}});
    return true;
}

bool History::undo(Layers& layers) {
    if (steps_.empty()) {
        return false;
    }
    Entry& entry = steps_.back();
    switch (entry.kind) {
    case Entry::Kind::Pixels:
        entry.steps.front().undo(layers.layer(entry.layer));
        break;
    case Entry::Kind::Size:
        for (int index = 0; index < layers.count(); ++index) {
            entry.steps[static_cast<std::size_t>(index)].undo(layers.layer(index));
        }
        break;
    case Entry::Kind::NewLayer: {
        // Everything drawn on it came later and has been undone already, so
        // the layer is as empty as when it was added.
        const bool was_active = layers.active_index() == layers.count() - 1;
        layers.remove_top();
        if (was_active) {
            layers.set_active(entry.layer);
        }
        break;
    }
    case Entry::Kind::DeletedLayer: {
        const bool still_active = layers.active_index() == entry.active_after;
        layers.insert(entry.layer, std::move(*entry.deleted));
        entry.deleted.reset();
        if (still_active) {
            layers.set_active(entry.layer);
        }
        break;
    }
    case Entry::Kind::MovedLayer:
        // Changing the two places again puts both layers back.
        layers.swap_with_above(entry.layer);
        break;
    }
    held_ -= entry.bytes;
    undone_.push_back(std::move(entry));
    steps_.pop_back();
    return true;
}

bool History::redo(Layers& layers) {
    if (undone_.empty()) {
        return false;
    }
    Entry& entry = undone_.back();
    switch (entry.kind) {
    case Entry::Kind::Pixels:
        entry.steps.front().redo(layers.layer(entry.layer));
        break;
    case Entry::Kind::Size:
        for (int index = 0; index < layers.count(); ++index) {
            entry.steps[static_cast<std::size_t>(index)].redo(layers.layer(index));
        }
        break;
    case Entry::Kind::NewLayer:
        layers.add();
        break;
    case Entry::Kind::DeletedLayer:
        entry.deleted = layers.remove(entry.layer);
        entry.active_after = layers.active_index();
        break;
    case Entry::Kind::MovedLayer:
        layers.swap_with_above(entry.layer);
        break;
    }
    held_ += entry.bytes;
    steps_.push_back(std::move(entry));
    undone_.pop_back();
    return true;
}

}  // namespace minipaint
