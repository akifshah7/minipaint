#pragma once

#include <cstddef>
#include <vector>

#include "core/colour.h"

namespace minipaint {

class Canvas {
public:
    static constexpr int kDefaultWidth = 640;
    static constexpr int kDefaultHeight = 480;
    static constexpr int kMaxSize = 8192;

    // Sizes outside 1..kMaxSize are clamped. Every pixel starts as `fill`:
    // opaque white unless another colour is given.
    explicit Canvas(int width = kDefaultWidth, int height = kDefaultHeight, Colour fill = kWhite);

    int width() const { return width_; }
    int height() const { return height_; }

    bool contains(int x, int y) const {
        return x >= 0 && y >= 0 && x < width_ && y < height_;
    }

    // Outside the canvas, get returns kTransparent and set does nothing.
    Colour get(int x, int y) const;
    void set(int x, int y, Colour colour);

    // The pixels of row y, left to right, width() of them, for work on many
    // pixels at once. Nothing is checked: y must be a row of the canvas. The
    // pointer is good until the canvas is resized.
    Colour* row(int y) { return pixels_.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width_); }
    const Colour* row(int y) const {
        return pixels_.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width_);
    }

    // Changes the size, keeping the top-left corner in place. Pixels that still
    // fit are kept, the rest are cropped off, and new area gets `fill`.
    // Sizes outside 1..kMaxSize are clamped.
    void resize(int width, int height, Colour fill);

private:
    int width_;
    int height_;
    std::vector<Colour> pixels_;
};

}  // namespace minipaint
