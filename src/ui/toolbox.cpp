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

const Icon& icon_of(Tool tool) {
    return tool == Tool::Pencil ? kPencilIcon : kEyedropperIcon;
}

}  // namespace

int Toolbox::button_at(int x, int y, int height) {
    if (x < kButtonLeft || x >= kButtonLeft + kButtonSize || y < kFirstButtonTop) {
        return -1;
    }
    const int index = (y - kFirstButtonTop) / kButtonPitch;
    const bool in_gap = (y - kFirstButtonTop) % kButtonPitch >= kButtonSize;
    if (index >= kToolCount || in_gap || button_top(tool(index)) + kButtonSize > height) {
        return -1;
    }
    return index;
}

bool Toolbox::icon_has_ink(Tool tool, int x, int y) {
    if (x < 0 || y < 0 || x >= kIconSize || y >= kIconSize) {
        return false;
    }
    return icon_of(tool)[y][x] == '#';
}

void Toolbox::paint(PixelBuffer& out, int height, Tool selected) {
    fill_rect(out, 0, 0, kWidth, height, kBackgroundPixel);
    const int icon_inset = (kButtonSize - kIconSize) / 2;
    for (int index = 0; index < kToolCount; ++index) {
        const Tool button_tool = tool(index);
        const int top = button_top(button_tool);
        // A button that would reach below the column is left out rather than cut off.
        if (top + kButtonSize > height) {
            break;
        }
        fill_rect(out, kButtonLeft, top, kButtonSize, kButtonSize, kFramePixel);
        fill_rect(out, kButtonLeft + 1, top + 1, kButtonSize - 2, kButtonSize - 2,
                  button_tool == selected ? kSelectedFacePixel : kFacePixel);
        for (int y = 0; y < kIconSize; ++y) {
            for (int x = 0; x < kIconSize; ++x) {
                if (icon_has_ink(button_tool, x, y)) {
                    fill_rect(out, kButtonLeft + icon_inset + x, top + icon_inset + y, 1, 1, kIconPixel);
                }
            }
        }
    }
}

}  // namespace minipaint
