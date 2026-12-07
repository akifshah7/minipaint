#include "ui/resize.h"

#include <algorithm>

namespace minipaint {

namespace {

void put(PixelBuffer& out, int x, int y, std::uint32_t pixel) {
    out.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(out.width) + static_cast<std::size_t>(x)] = pixel;
}

}  // namespace

void ResizeHandle::paint(PixelBuffer& out, int corner_x, int corner_y) {
    fill_rect(out, corner_x, corner_y, kSize, kSize, kFramePixel);
    fill_rect(out, corner_x + 1, corner_y + 1, kSize - 2, kSize - 2, kFacePixel);
}

void ResizeHandle::paint_outline(PixelBuffer& out, int left, int top, int width, int height) {
    const int right = left + width - 1;
    const int bottom = top + height - 1;
    // Only the part inside the buffer is walked: the rectangle can be far larger than the window.
    const int x0 = std::max(left, 0);
    const int x1 = std::min(right, out.width - 1);
    const int y0 = std::max(top, 0);
    const int y1 = std::min(bottom, out.height - 1);
    for (int x = x0; x <= x1; ++x) {
        if (top >= 0 && top < out.height) {
            put(out, x, top, outline_pixel(x, top));
        }
        if (bottom >= 0 && bottom < out.height) {
            put(out, x, bottom, outline_pixel(x, bottom));
        }
    }
    for (int y = y0; y <= y1; ++y) {
        if (left >= 0 && left < out.width) {
            put(out, left, y, outline_pixel(left, y));
        }
        if (right >= 0 && right < out.width) {
            put(out, right, y, outline_pixel(right, y));
        }
    }
}

}  // namespace minipaint
