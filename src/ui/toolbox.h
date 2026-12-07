#pragma once

#include <cstdint>

#include "core/tools.h"
#include "ui/pixels.h"

namespace minipaint {

// The column of tool buttons down the left edge of the window. Each button
// shows an icon only; the current tool's button has a white face.
//
// Below the tool buttons, under a dividing line, come the style buttons: the
// ways the current tool can draw, with the one in use on a white face. They
// are there only while the current tool has styles: the rectangle and the
// ellipse, each outline or filled.
struct Toolbox {
    static constexpr int kWidth = 36;
    static constexpr int kToolCount = 5;

    // Buttons are squares, a one-pixel frame included, stacked from the top.
    static constexpr int kButtonSize = 28;
    static constexpr int kButtonLeft = 4;
    static constexpr int kFirstButtonTop = 4;
    static constexpr int kButtonPitch = 32;

    // Style buttons look like tool buttons and are stacked the same way. The
    // one-pixel dividing line has five clear rows above and below it.
    static constexpr int kStyleCount = 2;
    static constexpr int kDividerTop = kFirstButtonTop + (kToolCount - 1) * kButtonPitch + kButtonSize + 5;
    static constexpr int kFirstStyleTop = kDividerTop + 6;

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

    static constexpr bool has_styles(Tool tool) { return tool == Tool::Rectangle || tool == Tool::Ellipse; }

    // The style on style button 0..kStyleCount-1.
    static constexpr ShapeStyle style(int index) { return static_cast<ShapeStyle>(index); }

    static constexpr int style_top(ShapeStyle style) {
        return kFirstStyleTop + static_cast<int>(style) * kButtonPitch;
    }

    // The style button under a window position, or -1 when there is none,
    // under the same rules as button_at. This is where the buttons are when
    // they are shown; whether they are is up to has_styles.
    static int style_at(int x, int y, int height);

    static bool style_icon_has_ink(ShapeStyle style, int x, int y);

    // Paints the column from the top of the window down to row `height`.
    // `style` is the style in use, shown when the selected tool has styles.
    static void paint(PixelBuffer& out, int height, Tool selected, ShapeStyle style);
};

}  // namespace minipaint
