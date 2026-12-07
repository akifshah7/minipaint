#pragma once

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

}  // namespace minipaint
