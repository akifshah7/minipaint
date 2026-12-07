#pragma once

#include <vector>

#include "core/colour.h"

namespace minipaint {

class Canvas {
public:
    static constexpr int kDefaultWidth = 640;
    static constexpr int kDefaultHeight = 480;
    static constexpr int kMaxSize = 8192;

    // Sizes outside 1..kMaxSize are clamped. Every pixel starts opaque white.
    explicit Canvas(int width = kDefaultWidth, int height = kDefaultHeight);

    int width() const { return width_; }
    int height() const { return height_; }

    bool contains(int x, int y) const {
        return x >= 0 && y >= 0 && x < width_ && y < height_;
    }

    // Outside the canvas, get returns kTransparent and set does nothing.
    Colour get(int x, int y) const;
    void set(int x, int y, Colour colour);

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
