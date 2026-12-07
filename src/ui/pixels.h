#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/colour.h"

namespace minipaint {

// A finished image of the whole window. Each pixel is 0xFFRRGGBB, rows top to bottom.
struct PixelBuffer {
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;

    std::uint32_t at(int x, int y) const {
        return pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
    }
};

constexpr int kCheckerCell = 8;
constexpr std::uint8_t kCheckerLight = 0xFF;
constexpr std::uint8_t kCheckerDark = 0xC0;

// How a colour looks on screen: blended by its alpha over a checkerboard.
// x and y are measured from the top-left of the thing being shown, so the
// checkerboard stays fixed to it.
std::uint32_t shown_pixel(Colour colour, int x, int y);

// Fills a rectangle; parts outside the buffer are skipped.
void fill_rect(PixelBuffer& out, int left, int top, int width, int height, std::uint32_t pixel);

// Fills a rectangle with a colour as shown_pixel shows it; parts outside the buffer are skipped.
void fill_rect_shown(PixelBuffer& out, int left, int top, int width, int height, Colour colour);

// Sets the outermost pixels of a rectangle, the one at x, y to pixel_at(x, y).
// Only what lies in columns clip_left..clip_right-1 and rows
// clip_top..clip_bottom-1 is set, and nothing outside the buffer. Only that
// part is walked, so the rectangle can be far larger than the window.
template <typename PixelAt>
void outline_rect(PixelBuffer& out, int left, int top, int width, int height, int clip_left, int clip_top,
                  int clip_right, int clip_bottom, PixelAt pixel_at) {
    const int right = left + width - 1;
    const int bottom = top + height - 1;
    const auto put = [&](int x, int y) {
        out.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(out.width) + static_cast<std::size_t>(x)] =
            pixel_at(x, y);
    };
    const int x_first = std::max(clip_left, 0);
    const int x_last = std::min(clip_right, out.width) - 1;
    const int y_first = std::max(clip_top, 0);
    const int y_last = std::min(clip_bottom, out.height) - 1;
    const int x0 = std::max(left, x_first);
    const int x1 = std::min(right, x_last);
    const int y0 = std::max(top, y_first);
    const int y1 = std::min(bottom, y_last);
    for (int x = x0; x <= x1; ++x) {
        if (top >= y_first && top <= y_last) {
            put(x, top);
        }
        if (bottom >= y_first && bottom <= y_last) {
            put(x, bottom);
        }
    }
    for (int y = y0; y <= y1; ++y) {
        if (left >= x_first && left <= x_last) {
            put(left, y);
        }
        if (right >= x_first && right <= x_last) {
            put(right, y);
        }
    }
}

}  // namespace minipaint
