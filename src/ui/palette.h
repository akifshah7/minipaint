#pragma once

#include <cstdint>

#include "core/colour.h"
#include "ui/pixels.h"

namespace minipaint {

// The strip of colour swatches. It is as wide as the window; positions here
// are measured from the strip's own top-left corner.
//
// From the left: two overlapping boxes showing the current colours, the primary
// in front of the secondary, then one row of swatches.
struct Palette {
    static constexpr int kHeight = 40;
    static constexpr int kSwatchCount = 17;

    // All boxes are squares, a one-pixel frame included.
    static constexpr int kCurrentSize = 20;
    static constexpr int kPrimaryLeft = 6;
    static constexpr int kPrimaryTop = 5;
    static constexpr int kSecondaryLeft = 18;
    static constexpr int kSecondaryTop = 15;

    static constexpr int kSwatchSize = 24;
    static constexpr int kSwatchTop = 8;
    static constexpr int kFirstSwatchLeft = 48;
    static constexpr int kSwatchPitch = 28;

    static constexpr std::uint32_t kBackgroundPixel = 0xFFC0C0C0;
    static constexpr std::uint32_t kFramePixel = 0xFF404040;

    // The colour of swatch 0..kSwatchCount-1. The last one is transparent.
    static Colour colour(int index);

    static constexpr int swatch_left(int index) { return kFirstSwatchLeft + index * kSwatchPitch; }

    // The swatch under a point, or -1 when there is none.
    static int swatch_at(int x, int y);

    // Paints the strip with its top edge at window row `top`.
    static void paint(PixelBuffer& out, int top, Colour primary, Colour secondary);
};

}  // namespace minipaint
