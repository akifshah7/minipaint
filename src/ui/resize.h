#pragma once

#include <cstdint>

#include "ui/pixels.h"

namespace minipaint {

// The small square just outside the canvas's bottom-right corner that is
// dragged to resize the canvas, and the dotted outline shown during the drag.
//
// The "corner" is the window position one past the canvas's last pixel in
// both directions; the handle's top-left pixel sits there.
struct ResizeHandle {
    static constexpr int kSize = 8;

    static constexpr std::uint32_t kFramePixel = 0xFF000000;
    static constexpr std::uint32_t kFacePixel = 0xFFFFFFFF;

    static constexpr bool contains(int corner_x, int corner_y, int x, int y) {
        return x >= corner_x && x < corner_x + kSize && y >= corner_y && y < corner_y + kSize;
    }

    static void paint(PixelBuffer& out, int corner_x, int corner_y);

    // The outline's colour at a window position: black and white dots in turn,
    // so it shows on any background.
    static constexpr std::uint32_t outline_pixel(int x, int y) {
        return (((x + y) >> 1) & 1) != 0 ? 0xFFFFFFFF : 0xFF000000;
    }

    // Paints the dotted outline of a rectangle, on its outermost pixels.
    static void paint_outline(PixelBuffer& out, int left, int top, int width, int height);
};

}  // namespace minipaint
