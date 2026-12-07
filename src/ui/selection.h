#pragma once

#include <cstdint>

#include "ui/pixels.h"

namespace minipaint {

// The dashed outline that marks the selection. It is painted on the outermost
// pixels of the selected box, over the picture. The dashes do not crawl along it.
struct SelectionOutline {
    static constexpr int kDashLength = 4;

    // The outline's colour at a window position: black and white dashes in
    // turn, so it shows on any background. The dashes are twice as long as the
    // dots of the outline shown while the canvas is resized.
    static constexpr std::uint32_t outline_pixel(int x, int y) {
        return (((x + y) / kDashLength) & 1) != 0 ? 0xFFFFFFFF : 0xFF000000;
    }

    // Paints the outline of a box given in window pixels: the part of it in
    // columns clip_left..clip_right-1 and rows clip_top..clip_bottom-1.
    static void paint(PixelBuffer& out, int left, int top, int width, int height, int clip_left, int clip_top,
                      int clip_right, int clip_bottom) {
        outline_rect(out, left, top, width, height, clip_left, clip_top, clip_right, clip_bottom, outline_pixel);
    }
};

}  // namespace minipaint
