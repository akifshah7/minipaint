#include "core/canvas.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace minipaint {

Canvas::Canvas(int width, int height, Colour fill)
    : width_(std::clamp(width, 1, kMaxSize)),
      height_(std::clamp(height, 1, kMaxSize)),
      pixels_(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), fill) {}

Colour Canvas::get(int x, int y) const {
    if (!contains(x, y)) {
        return kTransparent;
    }
    return pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)];
}

void Canvas::set(int x, int y, Colour colour) {
    if (!contains(x, y)) {
        return;
    }
    pixels_[static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x)] = colour;
}

void Canvas::resize(int width, int height, Colour fill) {
    width = std::clamp(width, 1, kMaxSize);
    height = std::clamp(height, 1, kMaxSize);
    if (width == width_ && height == height_) {
        return;
    }
    std::vector<Colour> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), fill);
    const int kept_width = std::min(width, width_);
    const int kept_height = std::min(height, height_);
    for (int y = 0; y < kept_height; ++y) {
        const auto from = pixels_.begin() + static_cast<std::ptrdiff_t>(y) * width_;
        std::copy(from, from + kept_width, pixels.begin() + static_cast<std::ptrdiff_t>(y) * width);
    }
    pixels_ = std::move(pixels);
    width_ = width;
    height_ = height;
}

}  // namespace minipaint
