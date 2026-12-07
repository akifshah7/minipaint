#include "ui/pixels.h"

#include <algorithm>

namespace minipaint {

namespace {

std::uint32_t blend_channel(std::uint32_t over, std::uint32_t under, std::uint32_t alpha) {
    return (over * alpha + under * (255 - alpha) + 127) / 255;
}

std::uint32_t* row_of(PixelBuffer& out, int y) {
    return out.pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(out.width);
}

}  // namespace

std::uint32_t shown_pixel(Colour colour, int x, int y) {
    const bool light = ((x / kCheckerCell + y / kCheckerCell) % 2) == 0;
    const std::uint32_t under = light ? kCheckerLight : kCheckerDark;
    const std::uint32_t r = blend_channel(colour.r, under, colour.a);
    const std::uint32_t g = blend_channel(colour.g, under, colour.a);
    const std::uint32_t b = blend_channel(colour.b, under, colour.a);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

void fill_rect(PixelBuffer& out, int left, int top, int width, int height, std::uint32_t pixel) {
    const int x0 = std::max(left, 0);
    const int y0 = std::max(top, 0);
    const int x1 = std::min(left + width, out.width);
    const int y1 = std::min(top + height, out.height);
    for (int y = y0; y < y1; ++y) {
        std::uint32_t* row = row_of(out, y);
        for (int x = x0; x < x1; ++x) {
            row[x] = pixel;
        }
    }
}

void fill_rect_shown(PixelBuffer& out, int left, int top, int width, int height, Colour colour) {
    const int x0 = std::max(left, 0);
    const int y0 = std::max(top, 0);
    const int x1 = std::min(left + width, out.width);
    const int y1 = std::min(top + height, out.height);
    for (int y = y0; y < y1; ++y) {
        std::uint32_t* row = row_of(out, y);
        for (int x = x0; x < x1; ++x) {
            row[x] = shown_pixel(colour, x - left, y - top);
        }
    }
}

}  // namespace minipaint
