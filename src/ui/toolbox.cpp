#include "ui/toolbox.h"

namespace minipaint {

namespace {

using Icon = char[Toolbox::kIconSize][Toolbox::kIconSize + 1];

constexpr Icon kPencilIcon = {
    ".............##.",
    "............####",
    "...........####.",
    "..........####..",
    ".........####...",
    "........####....",
    ".......####.....",
    "......####......",
    ".....####.......",
    "....####........",
    "...####.........",
    "..####..........",
    ".#.##...........",
    ".#..#...........",
    ".###............",
    "#...............",
};

constexpr Icon kEyedropperIcon = {
    "...........####.",
    "..........######",
    "..........######",
    "........########",
    ".........######.",
    "........#.####..",
    ".......#...##...",
    "......#...#.....",
    ".....#...#......",
    "....#...#.......",
    "...#...#........",
    "..#...#.........",
    ".#...#..........",
    ".#..#...........",
    "#.##............",
    "##..............",
};

constexpr Icon kLineIcon = {
    "................",
    ".##.............",
    ".###............",
    "..###...........",
    "...###..........",
    "....###.........",
    ".....###........",
    "......###.......",
    ".......###......",
    "........###.....",
    ".........###....",
    "..........###...",
    "...........###..",
    "............###.",
    ".............##.",
    "................",
};

constexpr Icon kRectangleIcon = {
    "................",
    "................",
    "................",
    ".##############.",
    ".##############.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##############.",
    ".##############.",
    "................",
    "................",
    "................",
};

constexpr Icon kEllipseIcon = {
    "................",
    "................",
    "................",
    "....########....",
    "..############..",
    ".####......####.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".####......####.",
    "..############..",
    "....########....",
    "................",
    "................",
    "................",
};

constexpr Icon kSelectIcon = {
    "................",
    ".###..####..###.",
    ".###..####..###.",
    ".##..........##.",
    "................",
    "................",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    ".##..........##.",
    "................",
    "................",
    ".##..........##.",
    ".###..####..###.",
    ".###..####..###.",
    "................",
};

// A tipped bucket with paint running out of it.
constexpr Icon kFillIcon = {
    "................",
    "......##........",
    ".....#.##.......",
    "....#...##......",
    "...#.....##.....",
    "..#.......##....",
    ".#.........##...",
    "#############...",
    ".###########.##.",
    "..#########..##.",
    "...#######...##.",
    "....#####....##.",
    ".....###.....##.",
    "......#......##.",
    "..............#.",
    "................",
};

constexpr Icon kFilledRectangleIcon = {
    "................",
    "................",
    "................",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    ".##############.",
    "................",
    "................",
    "................",
};

const Icon& icon_of(Tool tool) {
    switch (tool) {
    case Tool::Pencil:
        return kPencilIcon;
    case Tool::Eyedropper:
        return kEyedropperIcon;
    case Tool::Line:
        return kLineIcon;
    case Tool::Rectangle:
        return kRectangleIcon;
    case Tool::Ellipse:
        return kEllipseIcon;
    case Tool::Select:
        return kSelectIcon;
    case Tool::Fill:
        return kFillIcon;
    }
    return kPencilIcon;
}

const Icon& icon_of(ShapeStyle style) {
    return style == ShapeStyle::Filled ? kFilledRectangleIcon : kRectangleIcon;
}

// The button under a window position in a stack of `count` buttons whose first
// one has its top at `first_top`, or -1. A button that would reach below row
// `height` is not there.
int stacked_button_at(int x, int y, int first_top, int count, int height) {
    if (x < Toolbox::kButtonLeft || x >= Toolbox::kButtonLeft + Toolbox::kButtonSize || y < first_top) {
        return -1;
    }
    const int index = (y - first_top) / Toolbox::kButtonPitch;
    const bool in_gap = (y - first_top) % Toolbox::kButtonPitch >= Toolbox::kButtonSize;
    if (index >= count || in_gap || first_top + index * Toolbox::kButtonPitch + Toolbox::kButtonSize > height) {
        return -1;
    }
    return index;
}

// Paints one button with its top at `top`. A button that would reach below
// row `height` is left out rather than cut off; false is returned for it.
bool paint_button(PixelBuffer& out, int top, int height, bool selected, const Icon& icon) {
    if (top + Toolbox::kButtonSize > height) {
        return false;
    }
    const int left = Toolbox::kButtonLeft;
    const int size = Toolbox::kButtonSize;
    const int icon_inset = (size - Toolbox::kIconSize) / 2;
    fill_rect(out, left, top, size, size, Toolbox::kFramePixel);
    fill_rect(out, left + 1, top + 1, size - 2, size - 2,
              selected ? Toolbox::kSelectedFacePixel : Toolbox::kFacePixel);
    for (int y = 0; y < Toolbox::kIconSize; ++y) {
        for (int x = 0; x < Toolbox::kIconSize; ++x) {
            if (icon[y][x] == '#') {
                fill_rect(out, left + icon_inset + x, top + icon_inset + y, 1, 1, Toolbox::kIconPixel);
            }
        }
    }
    return true;
}

}  // namespace

int Toolbox::button_at(int x, int y, int height) {
    return stacked_button_at(x, y, kFirstButtonTop, kToolCount, height);
}

int Toolbox::style_at(int x, int y, int height) {
    return stacked_button_at(x, y, kFirstStyleTop, kStyleCount, height);
}

bool Toolbox::icon_has_ink(Tool tool, int x, int y) {
    if (x < 0 || y < 0 || x >= kIconSize || y >= kIconSize) {
        return false;
    }
    return icon_of(tool)[y][x] == '#';
}

bool Toolbox::style_icon_has_ink(ShapeStyle style, int x, int y) {
    if (x < 0 || y < 0 || x >= kIconSize || y >= kIconSize) {
        return false;
    }
    return icon_of(style)[y][x] == '#';
}

void Toolbox::paint(PixelBuffer& out, int height, Tool selected, ShapeStyle style) {
    fill_rect(out, 0, 0, kWidth, height, kBackgroundPixel);
    for (int index = 0; index < kToolCount; ++index) {
        const Tool button_tool = tool(index);
        if (!paint_button(out, button_top(button_tool), height, button_tool == selected, icon_of(button_tool))) {
            return;
        }
    }
    // The dividing line is there only when at least the first style button is.
    if (!has_styles(selected) || kFirstStyleTop + kButtonSize > height) {
        return;
    }
    fill_rect(out, kButtonLeft, kDividerTop, kButtonSize, 1, kFramePixel);
    for (int index = 0; index < kStyleCount; ++index) {
        const ShapeStyle button_style = Toolbox::style(index);
        if (!paint_button(out, style_top(button_style), height, button_style == style, icon_of(button_style))) {
            return;
        }
    }
}

}  // namespace minipaint
