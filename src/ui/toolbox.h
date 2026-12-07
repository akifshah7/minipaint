#pragma once

#include <cstdint>

#include "core/tools.h"
#include "ui/pixels.h"

namespace minipaint {

// The column of tool buttons down the left edge of the window. Each button
// shows an icon only; the current tool's button has a white face.
struct Toolbox {
    static constexpr int kWidth = 36;
    static constexpr int kToolCount = 2;

    // Buttons are squares, a one-pixel frame included, stacked from the top.
    static constexpr int kButtonSize = 28;
    static constexpr int kButtonLeft = 4;
    static constexpr int kFirstButtonTop = 4;
    static constexpr int kButtonPitch = 32;

    // Icons are squares, centred on their button.
    static constexpr int kIconSize = 16;

    static constexpr std::uint32_t kBackgroundPixel = 0xFFC0C0C0;
    static constexpr std::uint32_t kFramePixel = 0xFF404040;
    static constexpr std::uint32_t kFacePixel = 0xFFC0C0C0;
    static constexpr std::uint32_t kSelectedFacePixel = 0xFFFFFFFF;
    static constexpr std::uint32_t kIconPixel = 0xFF000000;

    // The tool on button 0..kToolCount-1.
    static constexpr Tool tool(int index) { return static_cast<Tool>(index); }

    static constexpr int button_top(Tool tool) {
        return kFirstButtonTop + static_cast<int>(tool) * kButtonPitch;
    }

    // The button under a window position, or -1 when there is none. `height` is
    // how far down the column reaches; buttons that do not fit are not there.
    static int button_at(int x, int y, int height);

    // True where the tool's icon has ink; x and y are 0..kIconSize-1.
    static bool icon_has_ink(Tool tool, int x, int y);

    // Paints the column from the top of the window down to row `height`.
    static void paint(PixelBuffer& out, int height, Tool selected);
};

}  // namespace minipaint
